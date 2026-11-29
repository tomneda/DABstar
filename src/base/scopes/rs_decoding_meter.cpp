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

#include "rs_decoding_meter.h"
#include "qt_compat.h"
#include <QPainter>
#include <QPaintEvent>
#include <QFontMetrics>
#include <algorithm>
#include <cmath>

namespace
{
constexpr u32 cColorNoData = 0x707070;
constexpr u32 cColorLabel  = 0x909090;
constexpr u32 cColorOk     = 0x00A840;
constexpr u32 cColorWarn   = 0xDDCC00;
constexpr u32 cColorError  = 0xC03020;
}

RsDecodingMeter::RsDecodingMeter(QWidget* const ipParent)
  : QWidget(ipParent)
{
  setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
  mNoDataTimer.setSingleShot(true);
  mNoDataTimer.setInterval(cNoDataTimeoutMs);
  connect(&mNoDataTimer, &QTimer::timeout, this, &RsDecodingMeter::reset);
}

void RsDecodingMeter::set_values(const i32 iNumCodewords, const i32 iUncorrBefore, const i32 iUncorrAfter,
                                 const i32 iNumSuperFrames, const i32 iSfWithErrors, const i32 iSfRepaired)
{
  if (mBaseToolTip.isEmpty())
  {
    mBaseToolTip = toolTip(); // the static part of the tooltip given in the designer
  }

  mValid = (iNumCodewords > 0);
  if (mValid)
  {
    mRateBeforePercent = 100.0f * (f32)iUncorrBefore / (f32)iNumCodewords;
    mRateAfterPercent  = 100.0f * (f32)iUncorrAfter  / (f32)iNumCodewords;
  }

  setToolTip(mBaseToolTip + QSL("<p>Last %1 superframes (%2 RS codewords):<br/>"
                                "- uncorrectable codewords after first pass: %3<br/>"
                                "- uncorrectable codewords after iterative decoding: %4<br/>"
                                "- superframes with errors after first pass: %5<br/>"
                                "- of these completely repaired: %6</p>")
             .arg(iNumSuperFrames).arg(iNumCodewords).arg(iUncorrBefore).arg(iUncorrAfter).arg(iSfWithErrors).arg(iSfRepaired));

  mNoDataTimer.start();
  update();
}

void RsDecodingMeter::reset()
{
  mNoDataTimer.stop();
  mValid = false;
  if (!mBaseToolTip.isEmpty())
  {
    setToolTip(mBaseToolTip);
  }
  update();
}

QSize RsDecodingMeter::sizeHint() const
{
  const QFontMetrics fm(font());
  return { fm.horizontalAdvance(QSL("IT 100 %")) + 8, 2 * fm.height() + 2 };
}

QSize RsDecodingMeter::minimumSizeHint() const
{
  return sizeHint();
}

QString RsDecodingMeter::_format_rate(const f32 iRatePercent)
{
  if (iRatePercent <= 0.0f)
  {
    return QSL("0 %");
  }
  // show only full percent, but never show "0 %" if there are errors
  const i32 ratePercent = std::max(1, (i32)std::lround(iRatePercent));
  return QString::number(ratePercent) + QSL(" %");
}

void RsDecodingMeter::_draw_line(QPainter& ioPainter, const QRect& iRect, const QString& iLabel, const QString& iValue, const QColor& iValueColor) const
{
  constexpr i32 cMargin = 3;
  const QRect r = iRect.adjusted(cMargin, 0, -cMargin, 0);
  ioPainter.setPen(QColor(cColorLabel));
  ioPainter.drawText(r, Qt::AlignLeft | Qt::AlignVCenter, iLabel);
  ioPainter.setPen(iValueColor);
  ioPainter.drawText(r, Qt::AlignRight | Qt::AlignVCenter, iValue);
}

void RsDecodingMeter::paintEvent(QPaintEvent* const /*ipEvent*/)
{
  QPainter painter(this);
  const QRect r = rect();
  painter.fillRect(r, Qt::black);
  painter.setFont(font());

  const i32 halfH = r.height() / 2;
  const QRect topRect(r.left(), r.top(), r.width(), halfH);
  const QRect bottomRect(r.left(), r.top() + halfH, r.width(), r.height() - halfH);

  if (!mValid)
  {
    _draw_line(painter, topRect, QSL("RS"), QSL("-"), QColor(cColorNoData));
    _draw_line(painter, bottomRect, QSL("IT"), QSL("-"), QColor(cColorNoData));
    return;
  }

  const QColor colorBefore(mRateBeforePercent > 0.0f ? cColorWarn : cColorOk);
  const QColor colorAfter(mRateAfterPercent > 0.0f ? cColorError : cColorOk);
  _draw_line(painter, topRect, QSL("RS"), _format_rate(mRateBeforePercent), colorBefore);
  _draw_line(painter, bottomRect, QSL("IT"), _format_rate(mRateAfterPercent), colorAfter);
}
