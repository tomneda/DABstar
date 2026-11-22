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
#include <QWidget>
#include <array>

// SignalBars shows the reception quality (SNR) like the signal strength of a mobile phone with up to 5 bars.
// A hysteresis around the thresholds avoids a flickering of the bars with a fluctuating SNR.
class SignalBars : public QWidget
{
  Q_OBJECT

public:
  static constexpr i32 cNumBars = 5;
  static constexpr std::array<f32, cNumBars> cThresholds_dB{ 4.0f, 7.0f, 10.0f, 14.0f, 18.0f }; // SNR for 1 .. 5 bars
  static constexpr f32 cHysteresis_dB = 0.5f;

  explicit SignalBars(QWidget* ipParent = nullptr);
  ~SignalBars() override = default;

  void set_snr(f32 iSnr_dB);
  void reset(); // no bars, e.g. if the channel is stopped
  [[nodiscard]] i32 get_num_bars() const { return mNumBars; }

  // number of bars for the SNR, starting from the currently shown number of bars (with hysteresis)
  [[nodiscard]] static constexpr i32 calc_num_bars(const f32 iSnr_dB, const i32 iCurNumBars)
  {
    i32 numBars = 0;
    while (numBars < cNumBars && iSnr_dB >= cThresholds_dB[numBars])
    {
      ++numBars;
    }

    if (numBars > iCurNumBars && iSnr_dB < cThresholds_dB[numBars - 1] + cHysteresis_dB)
    {
      --numBars; // not enough above the threshold yet
    }
    else if (numBars < iCurNumBars && iSnr_dB >= cThresholds_dB[iCurNumBars - 1] - cHysteresis_dB)
    {
      numBars = iCurNumBars; // not enough below the threshold yet
    }
    return numBars;
  }

  [[nodiscard]] QSize sizeHint() const override;
  [[nodiscard]] QSize minimumSizeHint() const override;

protected:
  void paintEvent(QPaintEvent* ipEvent) override;

private:
  i32 mNumBars = 0;
  i32 mShownSnr_dB = -1000; // rounded SNR shown in the tool tip
  bool mHasValue = false;

  void _update_tool_tip();
};
