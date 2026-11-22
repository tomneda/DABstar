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

#include "signal_bars.h"
#include "qt_compat.h"
#include <QPainter>
#include <cmath>

namespace
{
constexpr i32 cBarWidth = 4;
constexpr i32 cBarGap = 2;
constexpr i32 cMinBarHeight = 6;
constexpr i32 cMaxBarHeight = 22;

QColor color_for_bars(const i32 iNumBars)
{
  switch (iNumBars)
  {
  case 1:  return { 0xE0, 0x40, 0x30 }; // red
  case 2:  return { 0xE0, 0x90, 0x20 }; // orange
  case 3:  return { 0xD8, 0xC0, 0x40 }; // yellow
  default: return { 0x4C, 0xAF, 0x50 }; // green
  }
}
}

SignalBars::SignalBars(QWidget* const ipParent)
  : QWidget(ipParent)
{
  setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
  _update_tool_tip();
}

void SignalBars::set_snr(const f32 iSnr_dB)
{
  const i32 numBars = calc_num_bars(iSnr_dB, mNumBars);
  const i32 shownSnr_dB = (i32)std::lround(iSnr_dB);
  mHasValue = true;

  if (shownSnr_dB != mShownSnr_dB)
  {
    mShownSnr_dB = shownSnr_dB;
    _update_tool_tip();
  }

  if (numBars != mNumBars)
  {
    mNumBars = numBars;
    update();
  }
}

void SignalBars::reset()
{
  mNumBars = 0;
  mShownSnr_dB = -1000;
  mHasValue = false;
  _update_tool_tip();
  update();
}

QSize SignalBars::sizeHint() const
{
  return { cNumBars * cBarWidth + (cNumBars - 1) * cBarGap, cMaxBarHeight };
}

QSize SignalBars::minimumSizeHint() const
{
  return sizeHint();
}

void SignalBars::paintEvent(QPaintEvent* /*ipEvent*/)
{
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setPen(Qt::NoPen);

  const QColor colorOn = color_for_bars(mNumBars);
  const QColor colorOff(0x3A, 0x3F, 0x48);
  const i32 bottom = (height() + cMaxBarHeight) / 2; // vertically centered

  for (i32 barIdx = 0; barIdx < cNumBars; ++barIdx)
  {
    const i32 barHeight = cMinBarHeight + barIdx * (cMaxBarHeight - cMinBarHeight) / (cNumBars - 1);
    const QRectF rect(barIdx * (cBarWidth + cBarGap), bottom - barHeight, cBarWidth, barHeight);
    painter.setBrush(barIdx < mNumBars ? colorOn : colorOff);
    painter.drawRoundedRect(rect, 1.0, 1.0);
  }
}

void SignalBars::_update_tool_tip()
{
  if (!mHasValue)
  {
    setToolTip(QSL("<b>Reception quality</b><br>no signal"));
    return;
  }

  setToolTip(QSL("<b>Reception quality</b><br>SNR: %1 dB").arg(mShownSnr_dB));
}
