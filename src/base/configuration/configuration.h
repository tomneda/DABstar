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
#include <optional>
#include <vector>

class DabRadio;

// allow direct access to components -> makes a live simpler but more dangerous!
class Configuration : public QWidget, public Ui_configWidget
{
  Q_OBJECT

public:
  Configuration(DabRadio* ipRI);
  ~Configuration() override = default;

  void save_position_and_config();

  // audio effects presets (built-in and user presets), used e.g. for the preset menu of the main window
  [[nodiscard]] i32 get_audio_effects_preset_count() const;
  [[nodiscard]] QString get_audio_effects_preset_name(i32 iIdx) const;
  [[nodiscard]] bool is_audio_effects_preset_available(i32 iIdx) const; // false for an empty user preset
  [[nodiscard]] bool is_audio_effects_user_preset(i32 iIdx) const;
  [[nodiscard]] bool is_audio_effects_preset_active(i32 iIdx) const;    // the current settings match the preset
  void apply_audio_effects_preset(i32 iIdx);

private:
  struct SAudioEffectsValues
  {
    QString dynamics; // text of the cmbAudioEffectsDynamics entry
    i32 thresholdDb = 0;
    i32 attackMs = 0;
    i32 releaseMs = 0;
    i32 bassDb = 0;
    i32 trebleDb = 0;
    i32 widthPercent = 0;
    i32 reverbPercent = 0;

    bool operator==(const SAudioEffectsValues&) const = default;
  };

  struct SAudioEffectsPreset
  {
    QPushButton* pButton;
    QString name;
    std::optional<SAudioEffectsValues> values; // no value for an empty user preset
    i32 userSlot;                              // 1..n for user presets, 0 for built-in presets
  };

  DabRadio* const mpRadioInterface;
  std::vector<SAudioEffectsPreset> mAudioEffectsPresets;

  void _setup_audio_effects_presets();
  [[nodiscard]] SAudioEffectsValues _get_current_audio_effects_values() const;
  void _apply_audio_effects_values(const SAudioEffectsValues& iValues);
  void _update_audio_effects_preset_indication();
  void _show_audio_effects_user_preset_menu(SAudioEffectsPreset& ioPreset, const QPoint& iPos);
  static QString _get_user_preset_settings_group(i32 iUserSlot);
  static std::optional<SAudioEffectsValues> _load_user_preset(i32 iUserSlot);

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


