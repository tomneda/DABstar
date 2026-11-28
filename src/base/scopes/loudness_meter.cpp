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

void LoudnessMeter::set_values(const f32 iLoudnessLufs, const f32 iCorrelation)
{
  mLoudnessLufs = iLoudnessLufs;
  mCorrelation = iCorrelation;

  mLoudnessText = _is_loudness_valid() ? QString::number(mLoudnessLufs, 'f', 1) + QStringLiteral(" LUFS")
                                       : QStringLiteral("- LUFS");
  update();
}

void LoudnessMeter::reset()
{
  set_values(-100.0f, -10.0f);
}

QFont LoudnessMeter::_get_scale_font() const
{
  QFont f = font();
  f.setPointSizeF(std::max<qreal>(5.0, f.pointSizeF() - 1.0));
  return f;
}

QSize LoudnessMeter::sizeHint() const
{
  const QFontMetrics fm(font());
  const QFontMetrics fmScale(_get_scale_font());
  const i32 width = fm.horizontalAdvance(QStringLiteral("-88.8 LUFS")) + 6;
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
  const i32 margin = (fmScale.horizontalAdvance(QStringLiteral("+1")) + 1) / 2;
  const QRect textRect(r.left(), r.top(), r.width(), barTop);
  const QRect barRect(r.left() + margin, r.top() + barTop, std::max(1, r.width() - 2 * margin), cBarHeight);

  // loudness text
  painter.setFont(font());
  painter.setPen(_is_loudness_valid() ? QColor(0xDDCC00) : QColor(0x707070));
  painter.drawText(textRect, Qt::AlignCenter, mLoudnessText);

  // correlation bar background with grid lines at -1, -0.5, 0, +0.5, +1
  painter.fillRect(barRect, QColor(0x202020));
  const auto toPixel = [&barRect](const f32 iVal) -> i32
  {
    return barRect.left() + (i32)std::lround((iVal + 1.0f) * 0.5f * (f32)(barRect.width() - 1));
  };

  painter.setPen(QColor(0x505050));
  for (const f32 tick : { -0.5f, 0.5f })
  {
    const i32 px = toPixel(tick);
    painter.drawLine(px, barRect.top(), px, barRect.bottom());
  }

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
  drawLabel(-1.0f, QStringLiteral("-1"));
  drawLabel(0.0f, QStringLiteral("0"));
  drawLabel(1.0f, QStringLiteral("+1"));
}
