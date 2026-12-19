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
#include <QLabel>
#include <QString>

// ElidedLabel is a single-line QLabel which shortens a too long text with "…" at the end instead of cutting it off.
// The full text is kept and elided again on each resize.
// In the path mode, whole folder names in the middle of a file path are replaced with "…" instead (see elide_path()).
class ElidedLabel : public QLabel
{
  Q_OBJECT

public:
  explicit ElidedLabel(QWidget* ipParent = nullptr);
  ~ElidedLabel() override = default;

  enum class EElideMode
  {
    Right, // "…" at the end of the text
    Path   // "…" for folder names in the middle of a path, keeps the root and the file name
  };

  void set_elide_mode(EElideMode iElideMode);
  void set_full_text(const QString& iText);
  [[nodiscard]] const QString& get_full_text() const { return mFullText; }
  // width needed to show the full text without eliding (including the margins)
  [[nodiscard]] i32 get_full_text_width() const;

  // the minimum width is set so that iRefText (measured with the current font/style) fits completely
  void set_min_width_for_text(const QString& iRefText);

  // In the path mode the size hints do not depend on the currently shown (elided) text: the label can shrink to a
  // few characters, and its preferred width is the full path but limited to a reasonable width.
  [[nodiscard]] QSize sizeHint() const override;
  [[nodiscard]] QSize minimumSizeHint() const override;

protected:
  void resizeEvent(QResizeEvent* ipEvent) override;
  void changeEvent(QEvent* ipEvent) override;

private:
  QString mFullText;
  EElideMode mElideMode = EElideMode::Right;

  [[nodiscard]] i32 _get_horizontal_margins() const;
  void _update_elided_text();
};
