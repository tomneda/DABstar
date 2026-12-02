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

#include "loudness_meter.h"
#include "qt_compat.h"
#include <QPainter>
#include <QPaintEvent>
#include <QFontMetrics>
#include <algorithm>
#include <cmath>

LoudnessMeter::LoudnessMeter(QWidget* const ipParent)
  : QWidget(ipParent)
{
  setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
  reset();
}

namespace
{
const QString cDeltaLuUnit = QSL(" ") + QChar(0x0394) + QSL("LU");
}

void LoudnessMeter::set_values(const f32 iLoudnessLufs, const f32 iCorrelation, const f32 iLevelingGainDb /*= AudioLeveler::cGainInvalid*/)
{
  mLoudnessLufs = iLoudnessLufs;
  mCorrelation = iCorrelation;
  mLevelingGainDb = iLevelingGainDb;

  if (_is_leveling_active())
  {
    // use a real minus sign (U+2212) as the hyphen-minus is hardly distinguishable from the plus sign in small fonts
    const f32 roundedGainDb = std::round(mLevelingGainDb * 10.0f) / 10.0f;
    const QString sign = roundedGainDb > 0.0f ? QSL("+") : (roundedGainDb < 0.0f ? QString(QChar(0x2212)) : QString());
    mLoudnessText = sign + QString::number(std::abs(roundedGainDb), 'f', 1) + cDeltaLuUnit;
  }
  else
  {
    mLoudnessText = _is_loudness_valid() ? QString::number(mLoudnessLufs, 'f', 1) + QSL(" LUFS")
                                         : QSL("- LUFS");
  }
  update();
}

void LoudnessMeter::reset()
{
  set_values(-100.0f, -10.0f, AudioLeveler::cGainInvalid);
}

QFont LoudnessMeter::_get_scale_font() const
{
  QFont f = font();
  f.setPointSizeF(std::max<qreal>(5.0, f.pointSizeF() - 1.0));
  return f;
}

QFont LoudnessMeter::_get_value_font() const
{
  // a common weight for the loudness and the leveling gain, so both texts have the same size
  // (regular is too thin for the sign of the gain, bold makes the gain look larger than the loudness)
  QFont f = font();
  f.setWeight(QFont::DemiBold);
  return f;
}

QSize LoudnessMeter::sizeHint() const
{
  const QFontMetrics fm(_get_value_font());
  const QFontMetrics fmScale(_get_scale_font());
  const i32 width = std::max(fm.horizontalAdvance(QSL("-88.8 LUFS")), fm.horizontalAdvance(QString(QChar(0x2212)) + QSL("88.8") + cDeltaLuUnit)) + 6;
  return { width, fm.height() + cBarHeight + fmScale.height() + 2 };
}

QSize LoudnessMeter::minimumSizeHint() const
{
  return sizeHint();
}

void LoudnessMeter::paintEvent(QPaintEvent* const /*ipEvent*/)
{
  QPainter painter(this);
  const QRect r = rect();
  painter.fillRect(r, Qt::black);

  const QFont scaleFont = _get_scale_font();
  const QFontMetrics fmScale(scaleFont);
  const i32 scaleH = fmScale.height();
  const i32 barTop = std::max(0, r.height() - scaleH - cBarHeight);
  const i32 margin = (fmScale.horizontalAdvance(QSL("+1")) + 1) / 2;
  const QRect textRect(r.left(), r.top(), r.width(), barTop);
  const QRect barRect(r.left() + margin, r.top() + barTop, std::max(1, r.width() - 2 * margin), cBarHeight);

  // loudness text or leveling gain
  painter.setFont(_get_value_font());
  painter.setPen(_is_leveling_active() ? QColor(0x40C0E0) : (_is_loudness_valid() ? QColor(0xDDCC00) : QColor(0x707070)));
  painter.drawText(textRect, Qt::AlignCenter, mLoudnessText);

  // correlation bar background
  painter.fillRect(barRect, QColor(0x202020));
  const auto toPixel = [&barRect](const f32 iVal) -> i32
  {
    return barRect.left() + (i32)std::lround((iVal + 1.0f) * 0.5f * (f32)(barRect.width() - 1));
  };

  if (_is_correlation_valid())
  {
    const QColor barColor = mCorrelation < 0.0f ? QColor(0xC03020) : (mCorrelation < 0.3f ? QColor(0xBB8800) : QColor(0x00A840));
    const i32 px0 = toPixel(0.0f);
    const i32 pxV = toPixel(mCorrelation);
    painter.fillRect(QRect(QPoint(std::min(px0, pxV), barRect.top()), QPoint(std::max(px0, pxV), barRect.bottom())), barColor);
    painter.fillRect(QRect(pxV - 1, barRect.top(), 2, barRect.height()), Qt::white);
  }

  painter.setPen(QColor(0x909090));
  {
    const i32 px = toPixel(0.0f);
    painter.drawLine(px, barRect.top(), px, barRect.bottom());
  }

  // scale labels
  painter.setFont(scaleFont);
  painter.setPen(Qt::white);
  const i32 textY = barRect.bottom() + 1 + fmScale.ascent();
  const auto drawLabel = [&](const f32 iVal, const QString& iText)
  {
    const i32 tw = fmScale.horizontalAdvance(iText);
    painter.drawText(toPixel(iVal) - tw / 2, textY, iText);
  };
  drawLabel(-1.0f, QSL("-1"));
  drawLabel(0.0f, QSL("0"));
  drawLabel(1.0f, QSL("+1"));
}
