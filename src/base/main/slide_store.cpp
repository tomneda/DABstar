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
#include <QDirIterator>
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
// returns true if the link or copy exists afterwards
bool create_link_or_copy(const QString& iTargetPath, const QString& iLinkPath)
{
  if (QFile::exists(iLinkPath))
  {
    return true;
  }

  if (!create_parent_dir(iLinkPath))
  {
    qCWarning(sLogSlideStore) << "Cannot create directory for" << iLinkPath;
    return false;
  }

  std::error_code ec;
  std::filesystem::create_hard_link(QFileInfo(iTargetPath).filesystemAbsoluteFilePath(), QFileInfo(iLinkPath).filesystemAbsoluteFilePath(), ec);

  if (!ec)
  {
    return true;
  }

  qCDebug(sLogSlideStore) << "Cannot create hard link" << iLinkPath << "(" << ec.message().c_str() << "), copy file instead";

  if (!QFile::copy(iTargetPath, iLinkPath))
  {
    qCWarning(sLogSlideStore) << "Cannot copy" << iTargetPath << "to" << iLinkPath;
    return false;
  }
  return true;
}

QString get_flat_path(const QString& iSlsPath, const QString& iFileName)
{
  return iSlsPath + "flat_hardlinked/" + iFileName;
}
}

SPaths get_paths(const QString& iSlsPath, const QString& iEnsembleDir, const QString& iServiceDir, const QString& iFileName)
{
  SPaths paths;
  paths.byEnsembleService = iSlsPath + "by_ensemble_service/" + iEnsembleDir + "/" + iServiceDir + "/" + iFileName;
  paths.flatHardlinked = get_flat_path(iSlsPath, iFileName);
  return paths;
}

EResult store(const SPaths& iPaths, const QByteArray& iData, const bool iCreateFlatLink)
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

  if (iCreateFlatLink)
  {
    create_link_or_copy(iPaths.byEnsembleService, iPaths.flatHardlinked);
  }

  return result;
}

std::vector<SPaths> find_missing_flat_links(const QString& iSlsPath)
{
  std::vector<SPaths> missing;
  QDirIterator it(iSlsPath + "by_ensemble_service", QDir::Files, QDirIterator::Subdirectories);

  while (it.hasNext())
  {
    const QFileInfo fileInfo = it.nextFileInfo();
    const QString flatPath = get_flat_path(iSlsPath, fileInfo.fileName());

    if (!QFile::exists(flatPath))
    {
      missing.push_back({ fileInfo.filePath(), flatPath });
    }
  }
  return missing;
}

i32 create_flat_links(const std::vector<SPaths>& iPathsList)
{
  i32 created = 0;

  for (const SPaths& paths : iPathsList)
  {
    if (!QFile::exists(paths.flatHardlinked) && create_link_or_copy(paths.byEnsembleService, paths.flatHardlinked))
    {
      ++created;
    }
  }
  return created;
}

} // namespace SlideStore
