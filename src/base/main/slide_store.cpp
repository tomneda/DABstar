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
#include "slide_store.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>
#include <filesystem>
#include <system_error>

Q_LOGGING_CATEGORY(sLogSlideStore, "SlideStore", QtInfoMsg)

namespace SlideStore
{

namespace
{
bool create_parent_dir(const QString& iFilePath)
{
  return QDir().mkpath(QFileInfo(iFilePath).absolutePath());
}

bool write_file(const QString& iFilePath, const QByteArray& iData)
{
  if (!create_parent_dir(iFilePath))
  {
    return false;
  }

  QFile file(iFilePath);
  if (!file.open(QIODevice::WriteOnly))
  {
    return false;
  }
  if (file.write(iData) != iData.size())
  {
    file.remove(); // do not leave an incomplete file which would be taken as already stored the next time
    return false;
  }
  return true;
}

// creates a hard link to iTargetPath (so the data are stored only once), falls back to a copy if the
// file system does not support hard links (e.g. FAT32, exFAT, some network shares)
void create_link_or_copy(const QString& iTargetPath, const QString& iLinkPath)
{
  if (QFile::exists(iLinkPath))
  {
    return;
  }

  if (!create_parent_dir(iLinkPath))
  {
    qCWarning(sLogSlideStore) << "Cannot create directory for" << iLinkPath;
    return;
  }

  std::error_code ec;
  std::filesystem::create_hard_link(QFileInfo(iTargetPath).filesystemAbsoluteFilePath(), QFileInfo(iLinkPath).filesystemAbsoluteFilePath(), ec);

  if (!ec)
  {
    return;
  }

  qCDebug(sLogSlideStore) << "Cannot create hard link" << iLinkPath << "(" << ec.message().c_str() << "), copy file instead";

  if (!QFile::copy(iTargetPath, iLinkPath))
  {
    qCWarning(sLogSlideStore) << "Cannot copy" << iTargetPath << "to" << iLinkPath;
  }
}
}

SPaths get_paths(const QString& iSlsPath, const QString& iEnsembleDir, const QString& iServiceDir, const QString& iFileName)
{
  SPaths paths;
  paths.byEnsembleService = iSlsPath + "by_ensemble_service/" + iEnsembleDir + "/" + iServiceDir + "/" + iFileName;
  paths.byEnsemble = iSlsPath + "by_ensemble/" + iEnsembleDir + "/" + iFileName;
  paths.flat = iSlsPath + "flat/" + iFileName;
  return paths;
}

EResult store(const SPaths& iPaths, const QByteArray& iData)
{
  EResult result = EResult::AlreadyStored;

  if (!QFile::exists(iPaths.byEnsembleService))
  {
    if (!write_file(iPaths.byEnsembleService, iData))
    {
      return EResult::Failed;
    }
    result = EResult::Written;
  }

  create_link_or_copy(iPaths.byEnsembleService, iPaths.byEnsemble);
  create_link_or_copy(iPaths.byEnsembleService, iPaths.flat);

  return result;
}

} // namespace SlideStore
