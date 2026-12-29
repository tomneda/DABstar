//
// Created by tomneda on 2026-04-04.
//
#include "dabradio.h"
#include "band_handler.h"
#include "device_notifier_if.h"
#include "spectrum_viewer.h"
#include "cir_viewer.h"
#include "service_list_handler.h"
#include "map_viewer.h"
#include "epg_manager.h"
#include "epg_cache.h"
#include "epg_viewer.h"
#include "setting_helper.h"
#include "techdata.h"
#include "ui_dabradio.h"
#include "configuration.h"
#include "audio_manager.h"
#include "mot_slide_progress.h"
#include "deep_scan_collector.h"
#include "window_visibility_watcher.h"


void DabRadio::_create_and_init_dab_processor()
{
  assert(mpDabProcessor == nullptr);
  mpDabProcessor.reset(new DabProcessor(this, mpInputDevice.get(), &mProcessParams));
  assert(mpDabProcessor != nullptr);

  _connect_dab_processor_signals();
  mpTiiManager->set_dab_processor(mpDabProcessor.get());

  mpDabProcessor->set_scan_mode(mIsScanning && !mIsDeepScan);
  mpDabProcessor->set_sync_on_strongest_peak(Settings::Config::cbUseStrongestPeak.read().toBool());
  mpDabProcessor->set_dc_avoidance_algorithm(!mIsFileMode && Settings::Config::cbUseDcAvoidance.read().toBool());
  mpDabProcessor->set_dc_and_iq_correction(Settings::Config::cbDoDcCorrOnly.read().toBool() || Settings::Config::cbDoDcAndIqCorr.read().toBool(),
                                           Settings::Config::cbDoDcAndIqCorr.read().toBool());
  mpDabProcessor->set_tii_collisions(Settings::Config::cbTiiCollisions.read().toBool());
  mpDabProcessor->set_tii_processing(true);
  mpDabProcessor->set_tii_threshold(Settings::Config::sbTiiThreshold.read().toInt());
  mpDabProcessor->set_tii_sub_id(Settings::Config::sbTiiSubId.read().toInt());
  mpDabProcessor->slot_soft_bit_gen_type(_get_soft_bit_type());
}

void DabRadio::_delete_dab_processor()
{
  // Be aware: DabProcessor (if existing) holds the pointer to the inputDevice, so it must be valid also while destruction of the DabProcessor
  assert(mpDabProcessor == nullptr || mpInputDevice != nullptr);
  _disconnect_dab_processor_signals();
  mpTiiManager->set_dab_processor(nullptr);
  mpDabProcessor.reset(); // deletes the DAB processor
}

void DabRadio::_clean_up_dab_processor_and_input_device()
{
  if (mIsChannelRunning)
  {
    _stop_channel(); // stops also the DAB processor (but not deleted it), mIsChannelRunning -> false
    mChannelDesc.clean_channel();
  }

  assert(!mIsChannelRunning);

  if (mpDabProcessor != nullptr)
  {
    _delete_dab_processor();
  }

  if (mpInputDevice != nullptr)
  {
    if (mpDeviceWindowWatcher != nullptr)
    {
      mpDeviceWindowWatcher->attach(nullptr);
    }

    mpInputDevice.reset();
    mpEnsembleList->set_device_available(false);

    if (!mIsFileMode)
    {
      // In file mode, the bar is kept visible as usually a new file reader follows directly (avoids a flicker and window height jumps)
      _show_file_player_bar(false);
      // Give the library time to unload (a fast reload can fail afterwards)
      usleep(250'000);
    }
  }
}

// This is called either direct after device selection or via ensemble list in file mode
void DabRadio::_create_new_input_device_and_dab_processor(const QString& iDeviceNameOrFileName)
{
  _clean_up_dab_processor_and_input_device();

  // Here, a new device handler will created, a maybe former existing will be destroyed
  // If it is a file and the file is invalid, then it returns nullptr else well
  mpInputDevice = mpDeviceSelector->create_device(iDeviceNameOrFileName, mIsFileMode, mIsScanning);
  _adapt_gui_for_eti_mode(mpInputDevice != nullptr && mpInputDevice->get_eti_source() != nullptr);
  mpEnsembleList->set_device_available(mpInputDevice != nullptr);

  if (mpInputDevice == nullptr) // something went wrong with the device creation
  {
    _show_file_player_bar(false);
    if (!mIsScanning)
    {
      _write_warning_message(mpDeviceSelector->get_message());
    }
    return; // nothing will happen
  }

  // Only the device handlers with asynchronous events derive from IDeviceNotifier, the others simply never emit
  if (const auto* const pDeviceNotifier = dynamic_cast<IDeviceNotifier*>(mpInputDevice.get()))
  {
    if (mIsFileMode)
    {
      connect(pDeviceNotifier, &IDeviceNotifier::signal_file_looped, this, &DabRadio::_slot_handle_file_looped);
      connect(pDeviceNotifier, &IDeviceNotifier::signal_file_progress, this, &DabRadio::_slot_file_progress);
    }
    else
    {
      // Network devices (rtl_tcp) are created while their server connection is not yet established. Only after
      // the connection is announced here the channel is able to deliver samples.
      connect(pDeviceNotifier, &IDeviceNotifier::signal_device_connected, this, &DabRadio::_slot_device_connected, Qt::QueuedConnection);
    }
  }

  mIsFileAtBegin = mIsFileMode;

  if (mIsFileMode)
  {
    _setup_file_player_bar(iDeviceNameOrFileName);
  }

  _create_and_init_dab_processor();
  assert(mpDabProcessor != nullptr);

  if (mpDeviceWindowWatcher != nullptr)
  {
    mpDeviceWindowWatcher->attach(mpInputDevice ? mpInputDevice->get_widget() : nullptr);
  }

  emit signal_dab_processor_started(); // triggers the DAB processor rereading (new) settings

  if (!mIsEtiMode && Settings::CirViewer::varUiVisible.read().toBool())
  {
    mpDabProcessor->activate_cir_viewer(true);
    mpCirViewer->show();
  }
}

void DabRadio::_stop_services(const bool iStopAlsoGlobServices)
{
  mEnsListRetriggerTimer.stop();
  mScanSecurityTimer.stop();
  mDeepScanStartTimer.stop();
  mDeepScanEndTimer.stop();

  if (mpDabProcessor == nullptr)
  {
    return;
  }

  mpAudioManager->stop_all_dumping();

  mpTechDataWidget->cleanUp(); // clean up the technical widget
  _cleanup_ui(); // clean up this main widget

  mpAudioManager->stop_audio_output();

  // keep the global services (like SPI/EPG) running if only the selected service changes
  mpDabProcessor->stop_all_services(!iStopAlsoGlobServices);
  mpDeepScanCollector.reset(); // not before the services using its sinks are stopped

  if (iStopAlsoGlobServices)
  {
    mCurGlobalServiceVec.clear();
  }

  mCurPrimaryAudioService = {};
  mCurPrimaryPacketService = {};
  mCurSecondaryServiceVec.clear();

  mpAudioManager->set_audio_frame_type(AudioManager::EAudioFrameType::None);
  mpEpgMotHandler->on_stop_services();
  mpMotSlideProgress->reset();

  mpEpgMotHandler->show_pause_slide();
  _clean_screen(mStatusInfo);
  _update_epg_button(); // the EPG data of the ensemble are still valid
}

void DabRadio::_start_channel(const QString& iFIdOrCh, const u32 iSId)
{
  assert(mpInputDevice != nullptr);
  const i32 tunedFrequencyHz = (mIsFileMode ? mpInputDevice->getVFOFrequency() : mpEnsembleList->get_band_handler().get_frequency_Hz(iFIdOrCh));
  mChannelDesc.deferredData.nomFreqHz = tunedFrequencyHz;
  if (mIsEtiMode)
  {
    // these values are evaluated from the samples, which ETI input does not provide, so do not wait for them
    mChannelDesc.deferredData.snr = 0.0f;
    mChannelDesc.deferredData.mer = 0.0f;
    mChannelDesc.deferredData.bbOffset = 0;
  }
  mpSpectrumViewer->show_nominal_frequency_MHz((f32)tunedFrequencyHz / 1'000'000.0f);
  // in file mode the channel is looked up from the frequency of the file (if it contains one)
  const QString channel = (mIsFileMode ? BandHandler::get_channel_name(tunedFrequencyHz / 1000) : iFIdOrCh);
  mEnsChannelInfo = (channel.isEmpty() ? QSL("File") : channel); // "File" only if the channel is not known (no space for both)
  mEnsChannelToolTip = (tunedFrequencyHz > 0 ? QSL("%1%2: %3 MHz").arg(mIsFileMode ? tr("File, ") : QString(),
                                                                       channel.isEmpty() ? tr("Frequency") : tr("Channel %1").arg(channel))
                                                                 .arg((f64)tunedFrequencyHz / 1'000'000.0, 0, 'f', 3)
                                             : QString());
  _show_ensemble_details();
  _update_service_filter_chips(); // the channel chip shows the channel
  ui->signalBars->reset();
  ui->signalBars->setVisible(!mIsEtiMode); // an ETI file provides no SNR
  mDipSyncState = EDipSyncState::NotSetYet;
  mFileServicesStarted = false;
  _update_file_fast_mode();
  mpInputDevice->resetBuffer();
  mpDabProcessor->reset_fib_counts();
  mRecordStartUtc = {};
  mpInputDevice->restartReader(tunedFrequencyHz);

  mIsPlayTimeValid = mIsFileMode && (mIsFileAtBegin || mIsScanning);
  mIsFileAtBegin = false;

  if (mIsFileMode && mIsScanning) // the reader could already exist and be paused somewhere within the file
  {
    mpInputDevice->jump_to_file_pos_per_mill(0);
    _set_file_paused(false);
  }

  mServiceList.clear();

  mpServiceListHandler->set_selector(iFIdOrCh, iSId); // this highlights the suitable row in the service list

  // Deletes the transmitter entries in the map
  if (mpMapViewer != nullptr)
  {
    mpMapViewer->reset();
  }

  // No waiting for the tuner to swing-in here: blocking the GUI thread stops the sample delivery of devices which
  // read their samples in this thread (rtl_tcp) and their stale samples would be decoded afterwards. The settle
  // time is skipped sample-wise in DabProcessor::run() instead.

  // the queued signals are processed in their order, so all results before this call belong to the former channel or file
  ++mNumPendingStarts;
  QMetaObject::invokeMethod(this, [this]() { --mNumPendingStarts; }, Qt::QueuedConnection);

  mpDabProcessor->start(); // resets also the FIB decoder

  if (iSId > 0)
  {
    mpDabProcessor->get_fib_decoder()->set_SId_for_fast_audio_selection(iSId);
  }

  if (!mIsScanning)
  {
    _write_fid_or_Ch_to_settings(iFIdOrCh);
  }

  mIsChannelRunning.store(true);
  mpAudioManager->set_channel_running(true);
  mpEpgMotHandler->set_channel_running(true);
  mpTiiManager->set_channel_running(true);

  _enable_ui_elements_for_safety(!mIsScanning);
}

// Apart from stopping the reader, a lot of administration is to be done.
void DabRadio::_stop_channel()
{
  if (mpInputDevice == nullptr) // should not happen
  {
    return;
  }

  _stop_eti_handler(mDumpStatus);
  _stop_services(true);
  _stop_source_dumping(mDumpStatus);

  _close_fib_content_table();

  if (mpFicDumpPointer != nullptr)
  {
    mpDabProcessor->stop_fic_dump();
    mpFicDumpPointer = nullptr;
  }

  mpEpgManager->clear(); // the EPG data belong to the ensemble
  mpEpgCache->close_ensemble();
  _update_other_ensembles_epg_state();
  _freeze_epg_viewer(); // until the new ensemble is loaded, then the left ensemble is shown as other ensemble
  mpInputDevice->stopReader();
  mpDabProcessor->stop();
  usleep(1000); // minimum task-switch time on Windows; lets the processor threads wind down
  mpTechDataWidget->cleanUp();
  mEnsListRetriggerTimer.stop();
  mScanSecurityTimer.stop();

  if (mpMapViewer != nullptr)
  {
    mpMapViewer->reset();
  }

  _display_ensemble_name("", std::nullopt);
  mEnsChannelInfo.clear();
  mEnsChannelToolTip.clear();
  mEnsCountryName.clear();
  mEnsFlagFileName.clear();
  _show_ensemble_details();
  ui->signalBars->reset();
  _cleanup_ui();

  mServiceList.clear();
  _clean_screen(mStatusInfo);
  _set_status_info_status(mStatusInfo.EWS, false);
  _reset_spi_status_info();
  mpTiiManager->clear_tii_list_and_label();

  mIsChannelRunning.store(false);
  mpAudioManager->set_channel_running(false);
  mpEpgMotHandler->set_channel_running(false);
  mpTiiManager->set_channel_running(false);

  _enable_ui_elements_for_safety(false);  // disable some buttons
  qDebug() << "Channel stopped";
}

// A network device (rtl_tcp) can get connected long after it was created, so a former _start_channel() found a
// dead device and could neither tune it nor read samples from it. Retrigger it here to start decoding at once.
void DabRadio::_slot_device_connected()
{
  if (mpInputDevice == nullptr || mpDabProcessor == nullptr || mIsFileMode || mIsScanning)
  {
    return;
  }

  if (mIsChannelRunning)
  {
    // Do a full restart (as the reset button does) to get the tune command sent and the FIB decoder reset.
    _stop_channel();
    mChannelDesc.clean_channel();
    _start_channel(mChannelDesc.get_fId_or_ch(), mChannelDesc.get_sId_next());
  }
  else if (const QString ch = Settings::Main::varPresetCh.read().toString();
           !ch.isEmpty() && ch != "0") // is empty at first start
  {
    // No channel was running so far, take the stored preset as the user would have selected it.
    emit signal_fid_or_ch_selected(ch, Settings::Main::varPresetCSId.read().toUInt());
  }
}

// This is called after selecting the device or new file
void DabRadio::_start_playing(const QString& iFIdOrCh, const u32 iSId, const bool iSameFIdOrCh)
{
  if (mpInputDevice == nullptr)
  {
    qCritical() << "Input device is not running";
    return;
  }

  if (mpDabProcessor == nullptr)  // should not happen
  {
    qCritical() << "mpDabProcessor is not running";
    return;
  }

  if (!mIsChannelRunning)
  {
    // qDebug() << "Sample reader is not running";
    mChannelDesc.clean_channel();
    _start_channel(iFIdOrCh, iSId);
    assert(mIsChannelRunning);
  }

  if (!mIsScanning)
  {
    if (iSameFIdOrCh)  // Is it only a service change within the same channel/file?
    {
      if (iSId > 0)
      {
        qDebug() << "Service change within the same channel/file";
        // Stop running audio services but maintain global services (like EPG)
        _stop_services(false);

        if (_start_primary_and_secondary_service(iSId, false))
        {
          mpServiceListHandler->set_selector(iFIdOrCh, iSId);
          _inform_ensemble_list(mChannelDesc.get_ident_info(), EInfoReason::NewSId); // only the SId has changed, store it in the Ensemble List
          mFileServicesStarted = true;
          _update_file_fast_mode();
        }
      }
    }
    else  // channel (and service) has changed
    {
      if (iSId == 0)
      {
        _write_warning_message("Choose a service from the service list");
      }
    }
  }
}

