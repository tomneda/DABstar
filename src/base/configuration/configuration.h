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

#pragma once

#include "glob_data_types.h"
#include "ui_configuration.h"
#include <QWidget>

class DabRadio;

// allow direct access to components -> makes a live simpler but more dangerous!
class Configuration : public QWidget, public Ui_configWidget
{
  Q_OBJECT

public:
  Configuration(DabRadio* ipRI);
  ~Configuration() override = default;

  void save_position_and_config();

private:
  struct SAudioEffectsPreset
  {
    QPushButton* pButton;
    const char* pDynamics; // text of the cmbAudioEffectsDynamics entry
    i32 thresholdDb;
    i32 attackMs;
    i32 releaseMs;
    i32 bassDb;
    i32 trebleDb;
    i32 widthPercent;
    i32 reverbPercent;
  };

  DabRadio* const mpRadioInterface;

  void _setup_audio_effects_presets();
  void _apply_audio_effects_preset(const SAudioEffectsPreset& iPreset);

private slots:
  void _slot_handle_dc_corr(bool iChecked);
  void _slot_update_audio_leveling_enabled(bool iEnabled);
  void _slot_update_audio_effects_enabled(bool iEnabled);
  void _slot_handle_dc_and_iq_corr(bool iChecked);
  void _slot_coordinate_edited();
  void _slot_select_base_path();

signals:
  void signal_handle_dc_and_iq_corr(bool oDcCorr, bool oIqCorr);
  void signal_coordinates_changed();
  void signal_data_base_path_changed();
};


