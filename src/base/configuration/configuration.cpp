/*
 * Copyright (c) 2024 by Thomas Neder (https://github.com/tomneda)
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

#include "configuration.h"
#include "setting_helper.h"
#include "ui_configuration.h"
#include "dabradio.h"
#include "gui_helpers.h"
#include "qt_compat.h"
#include "audio_effects.h"
#include <array>
#include <cassert>
#include <QDir>
#include <QDoubleValidator>
#include <QFileDialog>
#include <QLocale>
#include <QRegularExpression>
#include <QSettings>

class CoordDoubleValidator : public QDoubleValidator
{
  using QDoubleValidator::QDoubleValidator;

  QValidator::State validate(QString& input, i32&) const override
  {
    const QRegularExpression regExpAllowed("^-?\\d*(\\.\\d*)?$");
    if (const QRegularExpressionMatch match = regExpAllowed.match(input); !match.hasMatch())
    {
      return Invalid;
    }
    const QLocale englishLocale(QLocale::English, QLocale::UnitedStates);
    const QLocale previousLocale = QLocale::system();
    QLocale::setDefault(englishLocale);
    const f64 val = input.toDouble();
    QLocale::setDefault(previousLocale);
    if (val < bottom() || val > top())
    {
      return Invalid;
    }
    return Acceptable;
  }
};

namespace
{
// takes over the state of the former slide saving combobox (DABstar < v7), the old entry is kept for older DABstar versions
void migrate_slide_saving_setting()
{
  QSettings& settings = Settings::Storage::instance();
  const QString oldSlideSavingKey = "Configuration/cmbMotObjectSaving5";
  const QString& newSlideSavingKey = Settings::Config::cbSaveSlides.get_key();

  if (settings.contains(oldSlideSavingKey) && !settings.contains(newSlideSavingKey))
  {
    const QString oldSelection = settings.value(oldSlideSavingKey).toString();
    const bool saveSlides = !oldSelection.isEmpty() && oldSelection != "Do not save slides";
    settings.setValue(newSlideSavingKey, saveSlides ? Qt::Checked : Qt::Unchecked);
  }
}
}

Configuration::Configuration(DabRadio* ipRI) :
  Ui_configWidget(),
  mpRadioInterface(ipRI)
{
  setupUi(this);
  setWindowFlag(Qt::Tool, true); // does not generate a task bar icon

  // the (initially hidden) update status label uses the free space below the "Updates" group, so no extra height is reserved
  Settings::Config::posAndSize.read_widget_geometry(this, false, true);

  migrate_slide_saving_setting();

  // register UI elements to setting manager and provide default setting
  Settings::Config::sbTiiThreshold.register_widget_and_update_ui_from_setting(sbTiiThreshold, 8);
  Settings::Config::sbTiiSubId.register_widget_and_update_ui_from_setting(sbTiiSubId, 2);
  Settings::Config::cbCloseDirect.register_widget_and_update_ui_from_setting(cbCloseDirect, 2);
  Settings::Config::cbUseStrongestPeak.register_widget_and_update_ui_from_setting(cbUseStrongestPeak, 0);
  Settings::Config::cbUseNativeFileDialog.register_widget_and_update_ui_from_setting(cbUseNativeFileDialog, 0);
  Settings::Config::cbUseNativeIqFormat.register_widget_and_update_ui_from_setting(cbUseNativeIqFormat, 2);
  Settings::Config::cbUseUtcTime.register_widget_and_update_ui_from_setting(cbUseUtcTime, 0);
  Settings::Config::cbAlwaysOnTop.register_widget_and_update_ui_from_setting(cbAlwaysOnTop, 0);
  Settings::Config::cbSaveSlides.register_widget_and_update_ui_from_setting(cbSaveSlides, 0);
  Settings::Config::cbSaveSlidesFlatLink.register_widget_and_update_ui_from_setting(cbSaveSlidesFlatLink, 0);
  Settings::Config::cbSaveMotObjects.register_widget_and_update_ui_from_setting(cbSaveMotObjects, 0);
  Settings::Config::cbSaveEpgXmltv.register_widget_and_update_ui_from_setting(cbSaveEpgXmltv, 0);
  Settings::Config::cbCoherentDemod.register_widget_and_update_ui_from_setting(cbCoherentDemod, 2);
  Settings::Config::cbUseDcAvoidance.register_widget_and_update_ui_from_setting(cbUseDcAvoidance, 0);
  Settings::Config::cbDoDcCorrOnly.register_widget_and_update_ui_from_setting(cbDoDcCorrOnly, 0);
  Settings::Config::cbDoDcAndIqCorr.register_widget_and_update_ui_from_setting(cbDoDcAndIqCorr, 0);
  Settings::Config::cbTiiCollisions.register_widget_and_update_ui_from_setting(cbTiiCollisions, 0);
  Settings::Config::cbUrlClickable.register_widget_and_update_ui_from_setting(cbUrlClickable, 2);
  Settings::Config::cbAutoIterTiiEntries.register_widget_and_update_ui_from_setting(cbAutoIterTiiEntries, 2);
  Settings::Config::cmbSoundOutput.register_widget_and_update_ui_from_setting(cmbSoundOutput, "default");
  Settings::Config::cbAudioConcealment.register_widget_and_update_ui_from_setting(cbAudioConcealment, 2);
  Settings::Config::cbCheckForUpdates.register_widget_and_update_ui_from_setting(cbCheckForUpdates, 2);
  Settings::Config::sbUpdateCheckDays.register_widget_and_update_ui_from_setting(sbUpdateCheckDays, 1);
  Settings::Config::sbPeakLevelDelay.register_widget_and_update_ui_from_setting(sbPeakLevelDelay, 4);
  Settings::Config::cbAudioLeveling.register_widget_and_update_ui_from_setting(cbAudioLeveling, 0);
  Settings::Config::sbLevelingTarget.register_widget_and_update_ui_from_setting(sbLevelingTarget, -14);
  Settings::Config::sbLevelingMaxBoost.register_widget_and_update_ui_from_setting(sbLevelingMaxBoost, 10);
  Settings::Config::sbLevelingMaxCut.register_widget_and_update_ui_from_setting(sbLevelingMaxCut, 15);
  Settings::Config::sbLevelingAdaptTime.register_widget_and_update_ui_from_setting(sbLevelingAdaptTime, 5);
  Settings::Config::cbAudioEffects.register_widget_and_update_ui_from_setting(cbAudioEffects, 0);
  Settings::Config::cmbAudioEffectsDynamics.register_widget_and_update_ui_from_setting(cmbAudioEffectsDynamics, "Off");
  Settings::Config::sbAudioEffectsThreshold.register_widget_and_update_ui_from_setting(sbAudioEffectsThreshold, -30);
  Settings::Config::sbAudioEffectsAttack.register_widget_and_update_ui_from_setting(sbAudioEffectsAttack, 5);
  Settings::Config::sbAudioEffectsRelease.register_widget_and_update_ui_from_setting(sbAudioEffectsRelease, 250);
  Settings::Config::sbAudioEffectsBass.register_widget_and_update_ui_from_setting(sbAudioEffectsBass, 0);
  Settings::Config::sbAudioEffectsTreble.register_widget_and_update_ui_from_setting(sbAudioEffectsTreble, 0);
  Settings::Config::sbAudioEffectsWidth.register_widget_and_update_ui_from_setting(sbAudioEffectsWidth, 100);
  Settings::Config::sbAudioEffectsReverb.register_widget_and_update_ui_from_setting(sbAudioEffectsReverb, 0);

  const QString defaultBasePath = QDir(QDir::homePath()).filePath(PRJ_NAME"7") + "/";  // as the file structure with v7 has changed, add a "7" to the default path
  Settings::Config::varDataBasePath7.define_default_value(defaultBasePath);
  lblDataBasePath->setText(Settings::Config::varDataBasePath7.read().toString());

  Settings::Config::varSkipFile.define_default_value("");

  connect(btnSelectBasePath, &QPushButton::clicked, this, &Configuration::_slot_select_base_path);
  cbSaveSlidesFlatLink->setEnabled(cbSaveSlides->isChecked());
  connect(cbSaveSlides, &QCheckBox::toggled, cbSaveSlidesFlatLink, &QCheckBox::setEnabled);
  _slot_update_audio_leveling_enabled(cbAudioLeveling->isChecked());
  connect(cbAudioLeveling, &QCheckBox::toggled, this, &Configuration::_slot_update_audio_leveling_enabled);
  _slot_update_audio_effects_enabled(cbAudioEffects->isChecked());
  connect(cbAudioEffects, &QCheckBox::toggled, this, &Configuration::_slot_update_audio_effects_enabled);
  connect(cmbAudioEffectsDynamics, &QComboBox::currentIndexChanged, this, [this]() { _slot_update_audio_effects_enabled(cbAudioEffects->isChecked()); });
  _setup_audio_effects_presets();
  connect(cbDoDcCorrOnly, &QCheckBox::clicked, this, &Configuration::_slot_handle_dc_corr);
  connect(cbDoDcAndIqCorr, &QCheckBox::clicked, this, &Configuration::_slot_handle_dc_and_iq_corr);
  connect(ledLatitudeVal, &QLineEdit::editingFinished, this, &Configuration::_slot_coordinate_edited);
  connect(ledLongitudeVal, &QLineEdit::editingFinished, this, &Configuration::_slot_coordinate_edited);

  ledLatitudeVal->setValidator(new CoordDoubleValidator(-90.0, 90.0, 5, ledLatitudeVal));
  ledLatitudeVal->setText(Settings::Config::varLatitude.read().toString());

  ledLongitudeVal->setValidator(new CoordDoubleValidator(-180.0, 180.0, 5, ledLongitudeVal));
  ledLongitudeVal->setText(Settings::Config::varLongitude.read().toString());

  btnCheckForUpdate->setStyleSheet(get_bg_style_sheet(0x2878C0, Qt::white));
  btnLoadTiiTable->setStyleSheet(get_bg_style_sheet(0x607898, Qt::white));
  btnResetSync->setStyleSheet(get_bg_style_sheet(0x9E6A28, Qt::white));
  btnSetToDefaults->setStyleSheet(get_bg_style_sheet(0x9E3A3A, Qt::white));

  cmbSoundOutput->setStyleSheet(get_combo_style_sheet(0xB87828));        // amber  — audio output
}

void Configuration::save_position_and_config()
{
  Settings::Config::posAndSize.write_widget_geometry(this);
}

void Configuration::_slot_update_audio_leveling_enabled(const bool iEnabled)
{
  for (QWidget* const pW : std::initializer_list<QWidget*>{ lblLevelingTarget, sbLevelingTarget, lblLevelingMaxBoost, sbLevelingMaxBoost,
                                                           lblLevelingMaxCut, sbLevelingMaxCut, lblLevelingAdaptTime, sbLevelingAdaptTime })
  {
    pW->setEnabled(iEnabled);
  }
}

void Configuration::_setup_audio_effects_presets()
{
  static const QString sChipStyle = QSL("QPushButton { border: 1px solid #505050; border-radius: 7px; padding: 1px 6px; }");

  // the dynamics text must match an entry of cmbAudioEffectsDynamics
  const std::array<SAudioEffectsPreset, 6> presets
  {{
    // button,               dynamics, threshold, attack, release, bass, treble, width, reverb
    { btnAudioEffectsReset,   "Off",      -30,  5,  250,    0,   0,   100,   0 },
    { btnAudioEffectsNight,   "3:1",      -30,  5,  250,   -7,  -5,    70,  30 },
    { btnAudioEffectsMono,    "Off",      -30,  5,  250,    0,   0,     0,   0 },
    { btnAudioEffectsSpeech,  "5:1",      -36,  5,  250,   -8,   2,   100,   0 },
    { btnAudioEffectsDistant, "Off",      -30,  5,  250,  -10,  -8,    70,  75 },
    { btnAudioEffectsPunch,   "1:1.25",    -6,  5,  250,    2,   2,   100,   0 },
  }};

  for (const SAudioEffectsPreset& preset : presets)
  {
    assert(cmbAudioEffectsDynamics->findText(preset.pDynamics) >= 0);
    preset.pButton->setStyleSheet(get_bg_style_sheet(preset.pButton == btnAudioEffectsReset ? 0x606060 : 0x8060C0, Qt::white) + sChipStyle); // violet like the main window button
    connect(preset.pButton, &QPushButton::clicked, this, [this, preset]() { _apply_audio_effects_preset(preset); });
  }
}

void Configuration::_apply_audio_effects_preset(const SAudioEffectsPreset& iPreset)
{
  // each widget change stores its setting and updates the audio effects
  cmbAudioEffectsDynamics->setCurrentIndex(cmbAudioEffectsDynamics->findText(iPreset.pDynamics));
  sbAudioEffectsThreshold->setValue(iPreset.thresholdDb);
  sbAudioEffectsAttack->setValue(iPreset.attackMs);
  sbAudioEffectsRelease->setValue(iPreset.releaseMs);
  sbAudioEffectsBass->setValue(iPreset.bassDb);
  sbAudioEffectsTreble->setValue(iPreset.trebleDb);
  sbAudioEffectsWidth->setValue(iPreset.widthPercent);
  sbAudioEffectsReverb->setValue(iPreset.reverbPercent);
}

void Configuration::_slot_update_audio_effects_enabled(const bool iEnabled)
{
  for (QWidget* const pW : std::initializer_list<QWidget*>{ lblAudioEffectsDynamics, cmbAudioEffectsDynamics, lblAudioEffectsBass, sbAudioEffectsBass,
                                                           lblAudioEffectsTreble, sbAudioEffectsTreble, lblAudioEffectsWidth, sbAudioEffectsWidth,
                                                           lblAudioEffectsReverb, sbAudioEffectsReverb, btnAudioEffectsReset, btnAudioEffectsNight,
                                                           btnAudioEffectsMono, btnAudioEffectsSpeech, btnAudioEffectsDistant, btnAudioEffectsPunch })
  {
    pW->setEnabled(iEnabled);
  }

  // threshold, attack and release work only with dynamic processing
  const bool dynamicsEnabled = iEnabled && cmbAudioEffectsDynamics->currentIndex() != (i32)EAudioEffectsDynamics::Off;

  for (QWidget* const pW : std::initializer_list<QWidget*>{ lblAudioEffectsThreshold, sbAudioEffectsThreshold, lblAudioEffectsAttack, sbAudioEffectsAttack,
                                                           lblAudioEffectsRelease, sbAudioEffectsRelease })
  {
    pW->setEnabled(dynamicsEnabled);
  }
}

void Configuration::_slot_handle_dc_corr(const bool iChecked)
{
  if (iChecked)
  {
    cbDoDcAndIqCorr->setChecked(false); // fields are mutual excluded to be active
  }
  emit signal_handle_dc_and_iq_corr(iChecked, false);
}

void Configuration::_slot_coordinate_edited()
{
  Settings::Config::varLatitude.write(ledLatitudeVal->text());
  Settings::Config::varLongitude.write(ledLongitudeVal->text());
  emit signal_coordinates_changed();
}

void Configuration::_slot_handle_dc_and_iq_corr(const bool iChecked)
{
  if (iChecked)
  {
    cbDoDcCorrOnly->setChecked(false); // fields are mutual excluded to be active
  }
  emit signal_handle_dc_and_iq_corr(iChecked, iChecked);
}

void Configuration::_slot_select_base_path()
{
  const QString current = Settings::Config::varDataBasePath7.read().toString();
  const bool useNativeFileDialog = Settings::Config::cbUseNativeFileDialog.read().toBool();

  QString dir = QFileDialog::getExistingDirectory(this, "Select Data Base Path", current, QFileDialog::ShowDirsOnly | (useNativeFileDialog ? QFileDialog::Options() : QFileDialog::DontUseNativeDialog));

  if (dir.isEmpty())
  {
    return;
  }
  if (!dir.endsWith('/'))
  {
    dir += '/';
  }
  Settings::Config::varDataBasePath7.write(dir);
  lblDataBasePath->setText(dir);
  emit signal_data_base_path_changed();
}
