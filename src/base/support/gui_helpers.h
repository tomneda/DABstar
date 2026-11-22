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
#include <QColor>
#include <QFont>
#include <QRect>

class QPainter;

QString get_bg_style_sheet(const QColor& iBgBaseColor, const QColor& iFgBaseColor = Qt::black, f32 iRefLuminance = 0.55f);
QString get_active_dump_style_sheet();
QString get_combo_style_sheet(const QColor& iBgBaseColor, const QColor& iFgBaseColor = Qt::white, f32 iRefLuminance = 0.55f);
void open_folder_and_select_file(const QString& iFilePath, const QString& iFallbackDir);

// Returns up to two (uppercase) initials of a service label: the first character of the first word and of the second word.
// Words are separated by any non-letter/non-digit character (e.g. "Bayern 3" -> "B3", "BR-KLASSIK" -> "BK", "SWR3" -> "S").
QString get_logo_initials(const QString& iServiceLabel);
// Draws a rounded placeholder logo (the color is derived from the label, so it is stable) with the initials of the label.
// The font size is reduced if the initials would not fit into the rectangle.
void draw_logo_placeholder(QPainter& ioPainter, const QRect& iRect, const QString& iServiceLabel, const QFont& iFont, f32 iCornerRadius);
