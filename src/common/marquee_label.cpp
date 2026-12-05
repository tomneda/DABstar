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

#include "marquee_label.h"
#include <QEvent>
#include <QFontMetrics>
#include <QPainter>
#include <algorithm>
#include <cmath>

MarqueeLabel::MarqueeLabel(QWidget* const ipParent)
  : QWidget(ipParent)
{
  setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed); // a long text must never widen the layout
  mTimer.setInterval(cTimerIntervalMs);
  connect(&mTimer, &QTimer::timeout, this, [this]() { step(cTimerIntervalMs); });
}

void MarqueeLabel::set_text(const QString& iText)
{
  if (iText == mText)
  {
    return; // do not restart the animation if the same text is set again
  }
  mText = iText;
  setAccessibleName(mText);
  _restart();
}

void MarqueeLabel::set_placeholder_text(const QString& iPlaceholderText)
{
  mPlaceholderText = iPlaceholderText;
  update();
}

void MarqueeLabel::set_alignment(const Qt::Alignment iAlignment)
{
  mAlignment = iAlignment & Qt::AlignHorizontal_Mask;
  update();
}

void MarqueeLabel::step(const i32 iMs)
{
  switch (mState)
  {
  case EState::PauseStart:
  case EState::PauseEnd:
    mPauseLeftMs -= iMs;
    if (mPauseLeftMs <= 0)
    {
      mState = (mState == EState::PauseStart ? EState::ScrollForward : EState::ScrollBack);
    }
    break;

  case EState::ScrollForward:
    mOffset += cForwardSpeedPxPerS * (f32)iMs / 1000.0f;
    if (mOffset >= (f32)mMaxOffset)
    {
      mOffset = (f32)mMaxOffset;
      mState = EState::PauseEnd;
      mPauseLeftMs = cPauseMs;
    }
    update();
    break;

  case EState::ScrollBack:
    mOffset -= cBackSpeedPxPerS * (f32)iMs / 1000.0f;
    if (mOffset <= 0.0f)
    {
      mOffset = 0.0f;
      mState = EState::PauseStart;
      mPauseLeftMs = cPauseMs;
    }
    update();
    break;
  }
}

QSize MarqueeLabel::sizeHint() const
{
  const QMargins margins = contentsMargins();
  const QFontMetrics fm = fontMetrics();
  return { fm.horizontalAdvance(mText) + margins.left() + margins.right(), fm.height() + margins.top() + margins.bottom() };
}

QSize MarqueeLabel::minimumSizeHint() const
{
  const QMargins margins = contentsMargins();
  return { 0, fontMetrics().height() + margins.top() + margins.bottom() };
}

void MarqueeLabel::paintEvent(QPaintEvent* const /*ipEvent*/)
{
  QPainter painter(this);
  const QRect rect = contentsRect();
  painter.setClipRect(rect);
  QColor textColor = palette().color(foregroundRole());

  if (mText.isEmpty())
  {
    textColor.setAlphaF(0.35f); // dimmed
    painter.setPen(textColor);
    painter.drawText(rect, (i32)(mAlignment | Qt::AlignVCenter | Qt::TextSingleLine), mPlaceholderText);
    return;
  }

  painter.setPen(textColor);

  if (mMaxOffset <= 0)
  {
    painter.drawText(rect, (i32)(mAlignment | Qt::AlignVCenter | Qt::TextSingleLine), mText); // text fits
    return;
  }

  const i32 x = rect.left() - (i32)std::lround(mOffset);
  painter.drawText(QRect(x, rect.top(), rect.width() + mMaxOffset, rect.height()), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, mText);
}

void MarqueeLabel::resizeEvent(QResizeEvent* const ipEvent)
{
  QWidget::resizeEvent(ipEvent);
  _restart();
}

void MarqueeLabel::changeEvent(QEvent* const ipEvent)
{
  QWidget::changeEvent(ipEvent);
  if (ipEvent->type() == QEvent::FontChange || ipEvent->type() == QEvent::StyleChange)
  {
    updateGeometry();
    _restart();
  }
}

void MarqueeLabel::showEvent(QShowEvent* const ipEvent)
{
  QWidget::showEvent(ipEvent);
  _restart();
}

void MarqueeLabel::hideEvent(QHideEvent* const ipEvent)
{
  QWidget::hideEvent(ipEvent);
  mTimer.stop();
}

void MarqueeLabel::_restart()
{
  mMaxOffset = fontMetrics().horizontalAdvance(mText) - contentsRect().width();
  mOffset = 0.0f;
  mState = EState::PauseStart;
  mPauseLeftMs = cPauseMs;

  if (mMaxOffset > 0 && isVisible())
  {
    mTimer.start();
  }
  else
  {
    mTimer.stop();
  }
  update();
}
