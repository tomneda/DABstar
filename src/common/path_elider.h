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

class QFontMetrics;

// Replaces the leading home path iHomePath of iPath with "~" (only whole path components are matched).
// Both paths are expected with "/" as separator.
[[nodiscard]] QString shorten_home_path(const QString& iPath, const QString& iHomePath);

// Converts a path into the form shown to the user: native separators and (not on Windows) the home folder as "~".
[[nodiscard]] QString to_display_path(const QString& iPath);

// Shortens iPath to fit into iMaxWidth pixels by replacing whole folder names in the middle with "…".
// The root (e.g. "/", "~", "C:" or "\\server\share") and as many trailing components as possible are kept,
// e.g. "C:\Users\me\Music\DAB\2025\Munich\file.raw" -> "C:\…\2025\Munich\file.raw".
// The separator is detected from the path ("\" if contained, else "/"), so Windows and Unix paths work on all platforms.
// If even the root, "…" and the last component do not fit, the text is elided in the middle.
[[nodiscard]] QString elide_path(const QString& iPath, const QFontMetrics& iFm, i32 iMaxWidth);
