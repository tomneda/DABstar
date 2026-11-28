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
#include <QByteArray>
#include <QString>

// Returns the file extension (without dot) for the data of a MOT object, or an empty string if the type is unknown.
// Some services send pictures with a wrong content type (e.g. as text or MOT transport object), so the data are checked
// for a known picture format first, then the content type is used.
[[nodiscard]] QString get_mot_file_extension(const QByteArray& iData, i32 iContentType);
