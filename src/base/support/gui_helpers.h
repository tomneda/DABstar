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
#include <vector>

class QPainter;

QString get_bg_style_sheet(const QColor& iBgBaseColor, const QColor& iFgBaseColor = Qt::black, f32 iRefLuminance = 0.55f);
// Like get_bg_style_sheet() but the background is filled horizontally like a progress bar (iProgress: 0.0 .. 1.0).
QString get_progress_bg_style_sheet(const QColor& iBgBaseColor, f32 iProgress, const QColor& iFgBaseColor = Qt::white, f32 iRefLuminance = 0.55f);
QString get_active_dump_style_sheet();
QString get_filter_chip_style_sheet(); // checkable rounded QPushButton, like the filter chips above the service list
QString get_combo_style_sheet(const QColor& iBgBaseColor, const QColor& iFgBaseColor = Qt::white, f32 iRefLuminance = 0.55f);
void open_folder_and_select_file(const QString& iFilePath, const QString& iFallbackDir);

// Returns the FM frequencies like "89.3 · 102.1 MHz", or an empty string without frequencies.
// With iNumPerLine > 0 a line break is inserted after this number of frequencies.
QString get_fm_frequencies_str(const std::vector<i32>& iFrequencies_kHz, i32 iNumPerLine = 0);

// Returns up to two (uppercase) initials of a service label, words are separated by any non-letter/non-digit character.
// With two or more words the first characters of the first two words are used (e.g. "Bayern 3" -> "B3", "BR-KLASSIK" -> "BK"),
// with a single word the first character and the first following digit, if any (e.g. "SWR3" -> "S3", "Antenne" -> "A").
QString get_logo_initials(const QString& iServiceLabel);
// Returns the key the placeholder color is derived from: the first word in lower case, so related services
// (e.g. "Bayern 1" and "BAYERN 3") share the same color.
QString get_logo_color_key(const QString& iServiceLabel);
// Draws a rounded placeholder logo (the color is derived from the first word of the label, so it is stable) with the initials of the label.
// The font size is reduced if the initials would not fit into the rectangle.
void draw_logo_placeholder(QPainter& ioPainter, const QRect& iRect, const QString& iServiceLabel, const QFont& iFont, f32 iCornerRadius);

// Returns the first whitespace separated word of iText which looks like a web address (e.g. "www.radio.de"), or an
// empty string. E-mail addresses and null characters (e.g. from fixed-width DAB fields) are ignored.
QString find_first_link_word(const QString& iText);
// Returns the link target for such a word: "mailto:" is put in front of an e-mail address, "https://" in front of a
// web address without scheme.
QString make_link_target(const QString& iWord);
