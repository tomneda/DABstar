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

#include <QString>
#include <QStringList>

// Searches the library iLibName (e.g. "librtlsdr" or "sdrplay_api") in the folders iDirs. Each folder is tried with
// iLibName and (if not yet given) the "lib" prefixed name, each combined with all suffixes iSuffixes.
// Returns the absolute path of the first existing file, otherwise iLibName unchanged.
[[nodiscard]] QString locate_library_in_dirs(const QString& iLibName, const QStringList& iDirs, const QStringList& iSuffixes);

// Returns the name or path to be given to QLibrary for loading the library iLibName.
// On macOS, dyld finds a library given only by name in /usr/local/lib and /usr/lib only, so the app bundle,
// /usr/local/lib (preferred over Homebrew), Homebrew (/opt/homebrew/lib), MacPorts (/opt/local/lib) and
// /Library/Frameworks are searched in this order.
// On other platforms iLibName is returned unchanged (QLibrary searches the system library paths itself).
[[nodiscard]] QString locate_library(const QString& iLibName);

// Same as locate_library() for the SDRplay API library.
// On Windows, the SDRplay API installer does not add its folder to the DLL search path, so the installation folder is read
// from the registry (as described in the SDRplay API specification), then the default installation folder is tried.
// The installed library is preferred over one beside the executable, as it has to match the installed API service.
[[nodiscard]] QString locate_sdrplay_library();
