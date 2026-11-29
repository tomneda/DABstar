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
#include <QByteArray>
#include <vector>
#include "glob_data_types.h"

// Slides (SLS) are stored below the SLS folder:
//   by_ensemble_service/<ensemble>/<service>/<file>  (the file itself)
//   flat_hardlinked/<file>                           (optional hard link, or copy if no hard link is possible)
namespace SlideStore
{

struct SPaths
{
  QString byEnsembleService;
  QString flatHardlinked;
};

enum class EResult
{
  Written,       // the slide file was newly written
  AlreadyStored, // the slide file already existed (a missing link is created anyway)
  Failed         // the slide file could not be written
};

// iSlsPath must end with '/', iEnsembleDir and iServiceDir must be valid path elements
[[nodiscard]] SPaths get_paths(const QString& iSlsPath, const QString& iEnsembleDir, const QString& iServiceDir, const QString& iFileName);

// writes the slide to iPaths.byEnsembleService (if not existing) and, if iCreateFlatLink is set, creates the link in iPaths.flatHardlinked (if not existing)
[[nodiscard]] EResult store(const SPaths& iPaths, const QByteArray& iData, bool iCreateFlatLink);

// returns the paths of all slides in iSlsPath/by_ensemble_service/ which have no entry in iSlsPath/flat_hardlinked/, iSlsPath must end with '/'
[[nodiscard]] std::vector<SPaths> find_missing_flat_links(const QString& iSlsPath);

// creates the missing entries in flat_hardlinked/ (hard link, or copy if no hard link is possible), returns the number of entries
// existing afterwards (also entries which were created meanwhile by someone else)
[[nodiscard]] i32 create_flat_links(const std::vector<SPaths>& iPathsList);

} // namespace SlideStore
