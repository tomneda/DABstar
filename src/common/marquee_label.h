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
#include <QString>
#include <QTimer>
#include <QWidget>

// MarqueeLabel is a single-line text display. A text which does not fit into the widget scrolls slowly to the left
// until its end is visible, pauses, scrolls back to the start, pauses, and so on ("ping-pong" running text).
// A text which fits is shown static with the set horizontal alignment (default: left).
class MarqueeLabel : public QWidget
{
  Q_OBJECT

public:
  explicit MarqueeLabel(QWidget* ipParent = nullptr);
  ~MarqueeLabel() override = default;

  void set_text(const QString& iText);
  [[nodiscard]] const QString& get_text() const { return mText; }

  // text shown dimmed if no text is set (e.g. "–" to show that the field is not used currently)
  void set_placeholder_text(const QString& iPlaceholderText);

  // horizontal alignment of a text which fits into the widget, a scrolling text always starts left aligned
  void set_alignment(Qt::Alignment iAlignment);

  [[nodiscard]] bool is_scrolling() const { return mTimer.isActive(); }
  [[nodiscard]] f32 get_offset() const { return mOffset; }

  // advances the animation by iMs milliseconds (called by the timer, public for testing)
  void step(i32 iMs);

  [[nodiscard]] QSize sizeHint() const override;
  [[nodiscard]] QSize minimumSizeHint() const override;

protected:
  void paintEvent(QPaintEvent* ipEvent) override;
  void resizeEvent(QResizeEvent* ipEvent) override;
  void changeEvent(QEvent* ipEvent) override;
  void showEvent(QShowEvent* ipEvent) override;
  void hideEvent(QHideEvent* ipEvent) override;

private:
  enum class EState
  {
    PauseStart,
    ScrollForward,
    PauseEnd,
    ScrollBack
  };

  static constexpr i32 cTimerIntervalMs = 30;
  static constexpr i32 cPauseMs = 2500;
  static constexpr f32 cForwardSpeedPxPerS = 35.0f;
  static constexpr f32 cBackSpeedPxPerS = 200.0f;

  QString mText;
  QString mPlaceholderText;
  Qt::Alignment mAlignment = Qt::AlignLeft;
  QTimer mTimer;
  EState mState = EState::PauseStart;
  i32 mPauseLeftMs = cPauseMs;
  f32 mOffset = 0.0f;
  i32 mMaxOffset = 0; // text width minus available width, <= 0 if the text fits

  void _restart();
};
