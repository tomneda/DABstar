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

#include <QDir>
#include <QStandardPaths>
#include <QString>

// Base directory of the application caches (e.g. ~/.cache/dabstar). It uses APP_NAME like the configuration directory
// (~/.config/dabstar) and not the application name (PRJ_NAME) which QStandardPaths::CacheLocation would add.
// Returns an empty string if no cache location is known.
inline QString get_app_cache_dir()
{
  const QString genericCacheDir = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation);
  return (genericCacheDir.isEmpty() ? QString() : QDir(genericCacheDir).filePath(APP_NAME));
}
