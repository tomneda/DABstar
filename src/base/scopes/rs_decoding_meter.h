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
#include <QTimer>

// Compact display of the DAB+ Reed-Solomon codeword error rate:
// - top line ("RS"): uncorrectable RS codewords after the first Viterbi pass
// - bottom line ("IT"): uncorrectable RS codewords remaining after the iterative Viterbi/RS decoding
//
// Usage in Qt Designer: promoted widget, base class QWidget, header "rs_decoding_meter.h"

class RsDecodingMeter : public QWidget
{
  Q_OBJECT

public:
  explicit RsDecodingMeter(QWidget* ipParent = nullptr);

  void set_values(i32 iNumCodewords, i32 iUncorrBefore, i32 iUncorrAfter, i32 iNumSuperFrames, i32 iSfWithErrors, i32 iSfRepaired);
  void reset();

  [[nodiscard]] QSize sizeHint() const override;
  [[nodiscard]] QSize minimumSizeHint() const override;

protected:
  void paintEvent(QPaintEvent* ipEvent) override;

private:
  static constexpr i32 cNoDataTimeoutMs = 5000; // values are sent about each 3 s, show "no data" if nothing comes anymore

  QString mBaseToolTip;
  QTimer mNoDataTimer;
  bool mValid = false;
  f32 mRateBeforePercent = 0.0f;
  f32 mRateAfterPercent = 0.0f;

  [[nodiscard]] static QString _format_rate(f32 iRatePercent);
  void _draw_line(QPainter& ioPainter, const QRect& iRect, const QString& iLabel, const QString& iValue, const QColor& iValueColor) const;
};
