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

#pragma once

#include "glob_data_types.h"
#include "audio_leveler.h"
#include <QWidget>

// Compact display showing the short-term loudness in LUFS (top) and a stereo correlation bar from -1 to +1 (bottom).
// With active automatic volume leveling the top shows the applied leveling gain in LU instead of the loudness.
//
// Usage in Qt Designer: promoted widget, base class QWidget, header "loudness_meter.h"

class LoudnessMeter : public QWidget
{
  Q_OBJECT

public:
  explicit LoudnessMeter(QWidget* ipParent = nullptr);

  // Values outside the valid range (e.g. LoudnessAnalyzer::cLoudnessInvalid / cCorrelationInvalid) show "no value".
  // iLevelingGainDb == AudioLeveler::cGainInvalid shows the loudness, otherwise the leveling gain.
  void set_values(f32 iLoudnessLufs, f32 iCorrelation, f32 iLevelingGainDb = AudioLeveler::cGainInvalid);
  void reset();

  [[nodiscard]] QSize sizeHint() const override;
  [[nodiscard]] QSize minimumSizeHint() const override;

protected:
  void paintEvent(QPaintEvent* ipEvent) override;

private:
  static constexpr f32 cMinLoudnessLufs = -70.0f;
  static constexpr i32 cBarHeight = 8;

  f32 mLoudnessLufs = -100.0f;
  f32 mCorrelation = -10.0f;
  f32 mLevelingGainDb = AudioLeveler::cGainInvalid;
  QString mLoudnessText;

  [[nodiscard]] bool _is_loudness_valid() const { return mLoudnessLufs >= cMinLoudnessLufs; }
  [[nodiscard]] bool _is_leveling_active() const { return mLevelingGainDb > AudioLeveler::cGainInvalid + 1.0f; }
  [[nodiscard]] bool _is_correlation_valid() const { return mCorrelation >= -1.0f && mCorrelation <= 1.0f; }
  [[nodiscard]] QFont _get_scale_font() const;
  [[nodiscard]] QFont _get_value_font() const;
};
