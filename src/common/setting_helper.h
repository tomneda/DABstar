/*
 * Copyright (c) 2024 by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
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
#include <QPointer>
#include <QSettings>
#include <QWidget>
#include <vector>

class QTimer;

namespace Settings
{

class Storage
{
public:
  static QSettings& instance(QSettings* ipSettings = nullptr)
  {
    static Storage instance(ipSettings);
    return *instance.mpSettings;
  }

private:
  explicit Storage(QSettings* ipSettings)
  : mpSettings(ipSettings)
  {}

  QSettings* const mpSettings;
};


class Variant
{
public:
  explicit Variant(const QString& cat, const QString& key);
  explicit Variant(const QString& cat, const QString& key, const QVariant& iDefaultValue);
  void define_default_value(const QVariant& iDefaultValue);
  [[nodiscard]] QVariant read() const;
  void write(const QVariant& iValue) const;
  [[nodiscard]] const QString& get_key() const { return mKey; }

private:
  QString mKey;
  QVariant mDefaultValue;
};


class Widget : public QObject
{
  Q_OBJECT
public:
  explicit Widget(const QString& cat, const QString& key);
  ~Widget() override;

  void register_widget_and_update_ui_from_setting(QWidget* const ipWidget, const QVariant& iDefaultValue);
  [[nodiscard]] QVariant read() const;
  i32 get_combobox_index() const;  // only usable for ComboBoxes, returns the last selected index
  [[nodiscard]] const QString& get_key() const { return mKey; }

private:
  void _update_ui_state_from_setting();
  [[nodiscard]] QVariant _get_ui_state() const;
  void _update_ui_state_to_setting() const;
  void _update_ui_state_to_setting_deferred();
  void _write_pending_value();

  QString mKey;
  QPointer<QWidget> mpWidget; // gets null if the widget is deleted (e.g. after a device change), this instance lives longer
  QTimer* mpDeferTimer = nullptr; // we use a simple pointer here as one instance should not take too much memory
  QVariant mPendingValue; // value to be written by the defer timer if the widget was deleted meanwhile
  QVariant mDefaultValue;
};

class PosAndSize
{
public:
  explicit PosAndSize(const QString& iCat);
  PosAndSize(const QString& iCat, const QString& iName);
  void read_widget_geometry(QWidget* const iopWidget, bool iIsFixedWidth = false, bool iIsFixedHeight = false, i32 iMinDefaultWidth = 0, i32 iHeightOffs = 0) const;
  void write_widget_geometry(const QWidget* ipWidget) const;

private:
  QString mKey;
};

// removes all entries from the setting storage (so the default values are used afterwards), only the entries with the keys in iKeepKeys are retained
void reset_to_defaults(const std::vector<QString>& iKeepKeys);

// returns true if the key stores a window position, a window size or a splitter state
[[nodiscard]] bool is_window_geometry_key(const QString& iKey);

// returns all keys of the setting storage which store a window position, a window size or a splitter state
[[nodiscard]] std::vector<QString> get_window_geometry_keys();

// returns all keys of the setting storage within the given group (including subgroups)
[[nodiscard]] std::vector<QString> get_group_keys(const QString& iGroup);

// removes the given entries from the setting storage (so the default values are used afterwards)
void remove_keys(const std::vector<QString>& iKeys);

// setting group of the audio effects user presets (stored outside the widget settings)
constexpr char cAudioEffectsUserPresetsGroup[] = "AudioEffectsUserPresets";

// here all the declarations of the ini file objects are done via macro filters
#define FILTER_DECLARATIONS
#include "setting_helper.cnf.h"
#undef FILTER_DECLARATIONS
} // namespace Settings
