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

// Slides (SLS) are stored in three views below the SLS folder, each file with the same name:
//   by_ensemble_service/<ensemble>/<service>/<file>  (the file itself)
//   by_ensemble/<ensemble>/<file>                    (hard link, or copy if no hard link is possible)
//   flat/<file>                                      (hard link, or copy if no hard link is possible)
namespace SlideStore
{

struct SPaths
{
  QString byEnsembleService;
  QString byEnsemble;
  QString flat;
};

enum class EResult
{
  Written,       // the slide file was newly written
  AlreadyStored, // the slide file already existed (missing links are created anyway)
  Failed         // the slide file could not be written
};

// iSlsPath must end with '/', iEnsembleDir and iServiceDir must be valid path elements
[[nodiscard]] SPaths get_paths(const QString& iSlsPath, const QString& iEnsembleDir, const QString& iServiceDir, const QString& iFileName);

// writes the slide to iPaths.byEnsembleService (if not existing) and creates the other two views, if not existing
[[nodiscard]] EResult store(const SPaths& iPaths, const QByteArray& iData);

} // namespace SlideStore
