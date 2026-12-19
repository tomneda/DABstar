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

#include "elided_label.h"
#include "path_elider.h"
#include <QEvent>
#include <QFontMetrics>
#include <QResizeEvent>
#include <algorithm>

ElidedLabel::ElidedLabel(QWidget* const ipParent)
  : QLabel(ipParent)
{
}

void ElidedLabel::set_elide_mode(const EElideMode iElideMode)
{
  mElideMode = iElideMode;
  updateGeometry(); // the size hints depend on the mode
  _update_elided_text();
}

void ElidedLabel::set_full_text(const QString& iText)
{
  mFullText = iText;
  if (mElideMode == EElideMode::Path)
  {
    updateGeometry(); // the preferred width depends on the full text
  }
  _update_elided_text();
}

void ElidedLabel::set_min_width_for_text(const QString& iRefText)
{
  ensurePolished(); // the style sheet (e.g. bold font) has to be applied before measuring
  const i32 textWidth = fontMetrics().horizontalAdvance(iRefText);
  setMinimumWidth(std::max(minimumWidth(), textWidth + _get_horizontal_margins()));
}

QSize ElidedLabel::sizeHint() const
{
  QSize size = QLabel::sizeHint();
  if (mElideMode == EElideMode::Path)
  {
    constexpr i32 cMaxPreferredChars = 60;
    const QFontMetrics fm = fontMetrics();
    const i32 textWidth = std::min(fm.horizontalAdvance(mFullText), cMaxPreferredChars * fm.averageCharWidth());
    size.setWidth(textWidth + _get_horizontal_margins());
  }
  return size;
}

QSize ElidedLabel::minimumSizeHint() const
{
  QSize size = QLabel::minimumSizeHint();
  if (mElideMode == EElideMode::Path)
  {
    constexpr i32 cMinChars = 8;
    size.setWidth(cMinChars * fontMetrics().averageCharWidth() + _get_horizontal_margins());
  }
  return size;
}

i32 ElidedLabel::get_full_text_width() const
{
  return fontMetrics().horizontalAdvance(mFullText) + _get_horizontal_margins();
}

i32 ElidedLabel::_get_horizontal_margins() const
{
  return contentsMargins().left() + contentsMargins().right() + 2 * margin() + 4;
}

void ElidedLabel::resizeEvent(QResizeEvent* const ipEvent)
{
  QLabel::resizeEvent(ipEvent);
  _update_elided_text();
}

void ElidedLabel::changeEvent(QEvent* const ipEvent)
{
  QLabel::changeEvent(ipEvent);
  if (ipEvent->type() == QEvent::FontChange || ipEvent->type() == QEvent::StyleChange)
  {
    _update_elided_text();
  }
}

void ElidedLabel::_update_elided_text()
{
  const i32 availWidth = contentsRect().width() - 2 * margin();
  const QString elided = (mElideMode == EElideMode::Path ? elide_path(mFullText, fontMetrics(), availWidth)
                                                         : fontMetrics().elidedText(mFullText, Qt::ElideRight, std::max(availWidth, 0)));
  if (elided != text())
  {
    QLabel::setText(elided);
  }
}
