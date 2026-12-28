/*
 * Copyright (c) 2026 by Thomas Neder (https://github.com/tomneda)
 *
 * DABstar is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2 of the License, or any later version.
 *
 * DABstar is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along with DABstar. If not, write to the Free Software
 * Foundation, Inc. 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */
#include "audio_manager.h"
#include "audiooutputqt.h"
#include "configuration.h"
#include "techdata.h"
#include "setting_helper.h"
#include "glob_defs.h"
#include "qt_compat.h"
#include <QSlider>
#include <QThread>
#include <cassert>
#include "level_meter.h"
#include "loudness_meter.h"
#include "gui_helpers.h"
#include "indicator_button.h"

AudioManager::AudioManager(const SResourceConfig& cfg, QObject* parent)
  : QObject(parent)
  , mpAudioBufferFromDecoder(cfg.pAudioBufferFromDecoder)
  , mpAudioBufferToOutput(cfg.pAudioBufferToOutput)
  , mpFrameBuffer(cfg.pFrameBuffer)
  , mpConfig(cfg.pConfig)
  , mpTechDataWidget(cfg.pTechDataWidget)
  , mpLevelMeterLeft(cfg.pLevelMeterLeft)
  , mpLevelMeterRight(cfg.pLevelMeterRight)
  , mpLoudnessMeter(cfg.pLoudnessMeter)
  , mpSliderVolume(cfg.pSliderVolume)
  , mpOpenFileDialog(cfg.pOpenFileDialog)
  , mpFrameDumpButton(cfg.pFrameDumpButton)
  , mpAudioDumpButton(cfg.pAudioDumpButton)
{
  mAudioOutputThread = new QThread(this);
  mAudioOutputThread->setObjectName("audioOutThr");

  mpAudioPipeline = new AudioPipeline(mpAudioBufferFromDecoder, mpAudioBufferToOutput, mpFrameBuffer);
  mpAudioPipeline->moveToThread(mAudioOutputThread);

  connect(mpAudioPipeline, &AudioPipeline::signal_audio_devices_list, this, &AudioManager::slot_load_audio_device_list);
  connect(mpAudioPipeline, &AudioPipeline::signal_show_audio_peak_level, this, &AudioManager::slot_show_audio_peak_level);
  connect(mpAudioPipeline, &AudioPipeline::signal_show_audio_loudness, this, &AudioManager::slot_show_audio_loudness);
  connect(mpAudioPipeline, &AudioPipeline::signal_audio_data_available, mpTechDataWidget, &TechData::slot_audio_data_available, Qt::QueuedConnection);
  connect(mpAudioPipeline, &AudioPipeline::signal_output_sample_rate, this, &AudioManager::signal_output_sample_rate);
  connect(mpAudioPipeline, &AudioPipeline::signal_audio_buffer_filled_state, this, &AudioManager::signal_audio_buffer_filled_state);
  connect(mpAudioPipeline, &AudioPipeline::signal_sample_rate_and_audio_flags, this, &AudioManager::slot_show_sample_rate_and_audio_flags);
  connect(mpAudioPipeline, &AudioPipeline::signal_audio_dump_state_changed, this, &AudioManager::slot_audio_dump_state_changed);
  connect(mpAudioPipeline, &AudioPipeline::signal_frame_dump_state_changed, this, &AudioManager::slot_frame_dump_state_changed);

  connect(mpSliderVolume, &QSlider::valueChanged, this, &AudioManager::slot_handle_volume_slider);
  connect(mpFrameDumpButton, &QPushButton::clicked, this, &AudioManager::slot_handle_frame_dump_button);
  connect(mpAudioDumpButton, &QPushButton::clicked, this, &AudioManager::slot_handle_audio_dump_button);

  _set_dump_button_emphasized(mpFrameDumpButton, false, cFrameDumpColor);
  _set_dump_button_emphasized(mpAudioDumpButton, false, cAudioDumpColor);
  set_audio_frame_type(EAudioFrameType::None); // sets the button texts and disables them
  connect(mAudioOutputThread, &QThread::finished, mpAudioPipeline, &QObject::deleteLater);

  mAudioOutputThread->start(QThread::HighPriority);

  slot_update_peak_level_delay(); // write startup value
  slot_update_audio_leveler_params(); // write startup values
  slot_update_audio_effects_params(); // write startup values

  slot_load_audio_device_list(mpAudioPipeline->get_audio_output()->get_audio_device_list());
  mpConfig->cmbSoundOutput->show();

  if (const i32 k = Settings::Config::cmbSoundOutput.get_combobox_index(); k != -1)
  {
    mpConfig->cmbSoundOutput->setCurrentIndex(k);
    slot_set_audio_device(mpConfig->cmbSoundOutput->itemData(k).toByteArray());
  }
  else
  {
    slot_set_audio_device(QByteArray()); // activates the default audio device
  }

  // connect after first slot_update_peak_level_delay() call to inhibit redundant call
  connect(mpConfig->sbPeakLevelDelay, &QSpinBox::valueChanged, this, &AudioManager::slot_update_peak_level_delay);
  connect(mpConfig->cbAudioLeveling, &QCheckBox::toggled, this, &AudioManager::slot_update_audio_leveler_params);
  connect(mpConfig->sbLevelingTarget, &QSpinBox::valueChanged, this, &AudioManager::slot_update_audio_leveler_params);
  connect(mpConfig->sbLevelingMaxBoost, &QSpinBox::valueChanged, this, &AudioManager::slot_update_audio_leveler_params);
  connect(mpConfig->sbLevelingMaxCut, &QSpinBox::valueChanged, this, &AudioManager::slot_update_audio_leveler_params);
  connect(mpConfig->sbLevelingAdaptTime, &QSpinBox::valueChanged, this, &AudioManager::slot_update_audio_leveler_params);
  connect(mpConfig->cbAudioEffects, &QCheckBox::toggled, this, &AudioManager::slot_update_audio_effects_params);
  connect(mpConfig->cmbAudioEffectsDynamics, &QComboBox::currentIndexChanged, this, &AudioManager::slot_update_audio_effects_params);
  connect(mpConfig->sbAudioEffectsThreshold, &QSpinBox::valueChanged, this, &AudioManager::slot_update_audio_effects_params);
  connect(mpConfig->sbAudioEffectsAttack, &QSpinBox::valueChanged, this, &AudioManager::slot_update_audio_effects_params);
  connect(mpConfig->sbAudioEffectsRelease, &QSpinBox::valueChanged, this, &AudioManager::slot_update_audio_effects_params);
  connect(mpConfig->sbAudioEffectsBass, &QSpinBox::valueChanged, this, &AudioManager::slot_update_audio_effects_params);
  connect(mpConfig->sbAudioEffectsTreble, &QSpinBox::valueChanged, this, &AudioManager::slot_update_audio_effects_params);
  connect(mpConfig->sbAudioEffectsWidth, &QSpinBox::valueChanged, this, &AudioManager::slot_update_audio_effects_params);
  connect(mpConfig->sbAudioEffectsReverb, &QSpinBox::valueChanged, this, &AudioManager::slot_update_audio_effects_params);

  Settings::Main::sliderVolume.register_widget_and_update_ui_from_setting(mpSliderVolume, 100);
}

AudioManager::~AudioManager()
{
  if (mAudioOutputThread != nullptr)
  {
    mAudioOutputThread->quit();
    mAudioOutputThread->wait();
    delete mAudioOutputThread;
  }
}

void AudioManager::set_channel_running(const bool isRunning)
{
  mIsChannelRunning = isRunning;
  invoke_method(mpAudioPipeline, &AudioPipeline::slot_set_channel_running, Qt::QueuedConnection, isRunning);
}

void AudioManager::set_scanning(const bool isScanning)
{
  mIsScanning = isScanning;
  invoke_method(mpAudioPipeline, &AudioPipeline::slot_set_scanning, Qt::QueuedConnection, isScanning);
}

void AudioManager::set_service_label(const QString& label)
{
  mServiceLabel = label;
  invoke_method(mpAudioPipeline, &AudioPipeline::slot_set_service_label, Qt::QueuedConnection, label);
}

void AudioManager::set_audio_frame_type(const EAudioFrameType type)
{
  mAudioFrameType = type;
  _enable_dump_buttons();
  if (!mFrameDumpRunning)
  {
    _set_frame_dump_button_idle();
  }
  invoke_method(mpAudioPipeline, &AudioPipeline::slot_set_audio_frame_type, Qt::QueuedConnection, type);
}

void AudioManager::set_level_meters_enabled(const bool isEnabled)
{
  mLevelMetersEnabled = isEnabled;
}

void AudioManager::set_fast_playback(const bool iFastPlayback)
{
  if (mFastPlayback == iFastPlayback)
  {
    return;
  }

  mFastPlayback = iFastPlayback;
  mpAudioPipeline->set_discard_audio(iFastPlayback);

  if (mFastPlayback)
  {
    stop_all_dumping(); // the dumps would get gaps
    stop_audio_output();
  }
  // else: the audio output is restarted with the next audio data

  _enable_dump_buttons();
}

void AudioManager::_enable_dump_buttons() const
{
  const bool isEnabled = mAudioFrameType != EAudioFrameType::None && !mFastPlayback;
  mpFrameDumpButton->setEnabled(isEnabled);
  mpAudioDumpButton->setEnabled(isEnabled);
}

void AudioManager::reset_audio_fifo()
{
  QMetaObject::invokeMethod(mpAudioPipeline, &AudioPipeline::slot_reset_audio_fifo, Qt::QueuedConnection);
}

void AudioManager::stop_audio_output()
{
  QMetaObject::invokeMethod(mpAudioPipeline, &AudioPipeline::slot_stop_audio, Qt::QueuedConnection);
}

void AudioManager::stop_all_dumping()
{
  mAudioDumpRunning = false;
  mFrameDumpRunning = false;
  QMetaObject::invokeMethod(mpAudioPipeline, &AudioPipeline::slot_stop_all_dumping, Qt::QueuedConnection);
  _set_dump_button_emphasized(mpAudioDumpButton, false, cAudioDumpColor);
  _set_dump_button_emphasized(mpFrameDumpButton, false, cFrameDumpColor);
  _set_audio_dump_button_idle();
  _set_frame_dump_button_idle();
}

void AudioManager::slot_show_sample_rate_and_audio_flags(const i32 iSampleRate, const bool iSbrUsed, const bool iPsUsed, const bool iDrcPresent)
{
  emit signal_audio_flags_used(iSbrUsed, iPsUsed, iDrcPresent);

  if (!mpTechDataWidget->isHidden())
  {
    mpTechDataWidget->slot_show_sample_rate_and_audio_flags(iSampleRate, iSbrUsed, iPsUsed);
  }
}

QString AudioManager::_seconds_to_timestring(const u32 iTimer) const
{
  // compact format to fit into the small dump buttons: "mm:ss", or "1h05" from one hour on
  if (iTimer < 3600)
  {
    return QString::asprintf("%02d:%02d", iTimer / 60, iTimer % 60);
  }
  return QString::asprintf("%dh%02d", iTimer / 3600, (iTimer / 60) % 60);
}

void AudioManager::_set_frame_dump_button_idle() const
{
  mpFrameDumpButton->setText(mAudioFrameType == EAudioFrameType::MP2 ? "MP2" : "AAC");
  mpFrameDumpButton->set_sub_text({});
}

void AudioManager::_set_audio_dump_button_idle() const
{
  mpAudioDumpButton->setText("WAV");
  mpAudioDumpButton->set_sub_text({});
}

void AudioManager::_set_dump_button_emphasized(IndicatorButton* const ipButton, const bool iEmphasized, const u32 iBaseColor) const
{
  ipButton->setStyleSheet(iEmphasized ? get_active_dump_style_sheet() : get_bg_style_sheet(iBaseColor));
  ipButton->setFixedSize(QSize(32, 32));
}

void AudioManager::update_dump_timers() const
{
  if (mFrameDumpRunning)
  {
    mpFrameDumpButton->set_sub_text(_seconds_to_timestring(mFrameDumpTimer++));
  }
  if (mAudioDumpRunning)
  {
    mpAudioDumpButton->set_sub_text(_seconds_to_timestring(mAudioDumpTimer++));
  }
}

void AudioManager::_update_level_meter(LevelMeter* const ipMeter, const f32 iPeak, const f32 iRms) const
{
  const f32 minValue = ipMeter->get_lower_bound();
  const f32 maxValue = ipMeter->get_upper_bound();
  const f32 range = maxValue - minValue;
  if (range <= 0) return;

  f32 relPosRms  = (iRms  - minValue) / range;
  f32 relPosPeak = (iPeak - minValue) / range;

  const f32 relPos0dB = (0.0f - minValue) / range;

  relPosRms  = std::clamp<f32>(relPosRms,  0.0f, relPos0dB);
  relPosPeak = std::clamp<f32>(relPosPeak, 0.0f, relPos0dB);
  relPosRms  = std::min(relPosRms, relPosPeak);

  constexpr f32 eps = 1.0f / 255.0f;
  const f32 rmsNext  = std::min(relPosRms,  relPosPeak - eps);
  const f32 peakNext = std::min(relPosPeak, 1.0f - eps);

  // Each segment: dark start → bright end (gradient within segment).
  // Boundary is visible as a hard bright→dark jump between segments.
  ipMeter->set_color_stops({
    { 0.0f,       0x993300 },  // dark rust            (RMS start)
    { relPosRms,  0xDD7700 },  // bright orange        (RMS end)
    { rmsNext,    0xBB8800 },  // dark amber           (Peak start — boundary)
    { relPosPeak, 0xDDCC00 },  // bright yellow        (Peak end)
    { peakNext,   0x781414 },  // dark red              (Overflow start — boundary)
    { 1.0f,       0xFF2828 },  // bright red            (Overflow end)
  });

  ipMeter->set_value(iPeak);
}

void AudioManager::slot_show_audio_peak_level(const f32 iPeakLeftDb, const f32 iPeakRightDb, const f32 iRmsLeftDb, const f32 iRmsRightDb)
{
  if (!mLevelMetersEnabled)
    return;

  // each 50ms...
  _update_level_meter(mpLevelMeterLeft, iPeakLeftDb, iRmsLeftDb);
  _update_level_meter(mpLevelMeterRight, iPeakRightDb, iRmsRightDb);
}

void AudioManager::slot_show_audio_loudness(const f32 iLoudnessLufs, const f32 iCorrelation, const f32 iLevelingGainDb) const
{
  // shown independently of the level meter mode (audio level or SNR/MER)
  mpLoudnessMeter->set_values(iLoudnessLufs, iCorrelation, iLevelingGainDb);
}

void AudioManager::slot_load_audio_device_list(const QList<QAudioDevice>& iDeviceList) const
{
  const QSignalBlocker blocker(mpConfig->cmbSoundOutput);
  mpConfig->cmbSoundOutput->clear();

  for (const QAudioDevice& device : iDeviceList)
  {
    mpConfig->cmbSoundOutput->addItem(device.description(), QVariant::fromValue(device.id()));
  }
}

void AudioManager::slot_handle_volume_slider(const i32 iSliderValue)
{
  if (mMutingActive)
  {
    emit signal_unmute_requested();
  }

  invoke_method(mpAudioPipeline, &AudioPipeline::slot_set_volume, Qt::QueuedConnection, iSliderValue);
}

void AudioManager::slot_set_mute(const bool iMuted)
{
  mMutingActive = iMuted;
  invoke_method(mpAudioPipeline, &AudioPipeline::slot_set_mute, Qt::QueuedConnection, iMuted);
}

void AudioManager::slot_set_test_tone(const bool iActive)
{
  invoke_method(mpAudioPipeline, &AudioPipeline::slot_set_test_tone, Qt::QueuedConnection, iActive);
}

void AudioManager::slot_set_audio_device(const QByteArray& iDeviceId)
{
  invoke_method(mpAudioPipeline, &AudioPipeline::slot_set_audio_device, Qt::QueuedConnection, iDeviceId);
}

void AudioManager::slot_update_peak_level_delay(i32 /*iDelaySteps = -1*/)
{
  const i32 val = mpConfig->sbPeakLevelDelay->value();
  invoke_method(mpAudioPipeline, &AudioPipeline::slot_set_peak_level_delay, Qt::QueuedConnection, val);
}

void AudioManager::slot_update_audio_leveler_params()
{
  SAudioLevelerParams params;
  params.enabled    = mpConfig->cbAudioLeveling->isChecked();
  params.targetLufs = (f32)mpConfig->sbLevelingTarget->value();
  params.maxBoostDb = (f32)mpConfig->sbLevelingMaxBoost->value();
  params.maxCutDb   = (f32)mpConfig->sbLevelingMaxCut->value();
  params.adaptTimeS = (f32)mpConfig->sbLevelingAdaptTime->value();
  invoke_method(mpAudioPipeline, &AudioPipeline::slot_set_audio_leveler_params, Qt::QueuedConnection, params);
}

void AudioManager::slot_update_audio_effects_params()
{
  SAudioEffectsParams params;
  params.enabled     = mpConfig->cbAudioEffects->isChecked();
  params.dynamics = static_cast<EAudioEffectsDynamics>(std::clamp(mpConfig->cmbAudioEffectsDynamics->currentIndex(), 0, (i32)EAudioEffectsDynamics::Limit));
  params.thresholdDb = (f32)mpConfig->sbAudioEffectsThreshold->value();
  params.attackMs    = (f32)mpConfig->sbAudioEffectsAttack->value();
  params.releaseMs   = (f32)mpConfig->sbAudioEffectsRelease->value();
  params.bassDb      = (f32)mpConfig->sbAudioEffectsBass->value();
  params.trebleDb    = (f32)mpConfig->sbAudioEffectsTreble->value();
  params.width       = (f32)mpConfig->sbAudioEffectsWidth->value() / 100.0f;
  params.reverbLevel = (f32)mpConfig->sbAudioEffectsReverb->value() / 100.0f;
  invoke_method(mpAudioPipeline, &AudioPipeline::slot_set_audio_effects_params, Qt::QueuedConnection, params);
}

void AudioManager::slot_handle_audio_dump_button()
{
  if (!mIsChannelRunning || mIsScanning)
  {
    return;
  }

  if (mAudioDumpRunning)
  {
    QMetaObject::invokeMethod(mpAudioPipeline, &AudioPipeline::slot_stop_audio_dump, Qt::QueuedConnection);
  }
  else
  {
    if (mAudioFrameType == EAudioFrameType::None)
    {
      return;
    }

    const QString fileName = mpOpenFileDialog->get_audio_dump_file_name(mServiceLabel);
    if (fileName.isEmpty())
    {
      return;
    }

    mAudioDumpTimer = 0;
    invoke_method(mpAudioPipeline, &AudioPipeline::slot_start_audio_dump, Qt::QueuedConnection, fileName);
  }
}

void AudioManager::slot_audio_dump_state_changed(const bool iIsDumping)
{
  mAudioDumpRunning = iIsDumping;
  _set_dump_button_emphasized(mpAudioDumpButton, iIsDumping, cAudioDumpColor);
  if (!iIsDumping)
  {
    _set_audio_dump_button_idle();
  }
}

void AudioManager::slot_handle_frame_dump_button()
{
  if (!mIsChannelRunning || mIsScanning)
  {
    return;
  }

  if (mFrameDumpRunning)
  {
    QMetaObject::invokeMethod(mpAudioPipeline, &AudioPipeline::slot_stop_frame_dump, Qt::QueuedConnection);
  }
  else
  {
    if (mAudioFrameType == EAudioFrameType::None)
    {
      return;
    }

    const QString fileName = mpOpenFileDialog->get_frame_dump_file_name(mServiceLabel, mAudioFrameType == EAudioFrameType::AAC);
    if (fileName.isEmpty())
    {
      return;
    }

    mFrameDumpTimer = 0;
    invoke_method(mpAudioPipeline, &AudioPipeline::slot_start_frame_dump, Qt::QueuedConnection, fileName);
  }
}

void AudioManager::slot_frame_dump_state_changed(const bool iIsDumping)
{
  mFrameDumpRunning = iIsDumping;
  _set_dump_button_emphasized(mpFrameDumpButton, iIsDumping, cFrameDumpColor);
  if (!iIsDumping)
  {
    _set_frame_dump_button_idle();
  }
}
