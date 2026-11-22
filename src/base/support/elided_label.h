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
class ElidedLabel : public QLabel
{
  Q_OBJECT

public:
  explicit ElidedLabel(QWidget* ipParent = nullptr);
  ~ElidedLabel() override = default;

  void set_full_text(const QString& iText);
  [[nodiscard]] const QString& get_full_text() const { return mFullText; }

  // the minimum width is set so that iRefText (measured with the current font/style) fits completely
  void set_min_width_for_text(const QString& iRefText);

protected:
  void resizeEvent(QResizeEvent* ipEvent) override;
  void changeEvent(QEvent* ipEvent) override;

private:
  QString mFullText;

  void _update_elided_text();
};
