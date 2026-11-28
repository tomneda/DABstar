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
#include "epg_cache.h"
#include "mot_content_types.h"
#include "qt_compat.h"
#include <QCryptographicHash>
#include <QDataStream>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QSaveFile>
#include <algorithm>

Q_LOGGING_CATEGORY(sLogEpgCache, "EpgCache", QtWarningMsg)

namespace
{
constexpr u32 cMagic = 0x44535049; // "DSPI"
constexpr u16 cFormatVersion = 1;
const QString cFileSuffix = QSL(".spi");
const QString cLiveDir = QSL("live");
const QString cFilesDir = QSL("files");
}

EpgCache::EpgCache(const QString& iDirPath)
  : mDirPath(iDirPath)
{
  if (!mDirPath.isEmpty() && !QDir().mkpath(mDirPath))
  {
    qCWarning(sLogEpgCache) << "Could not create the EPG cache directory" << mDirPath;
  }

  remove_expired();
}

std::vector<SMotSpiObject> EpgCache::open_ensemble(const QString& iKey, const QDateTime& iNowUtc)
{
  close_ensemble();

  std::vector<SMotSpiObject> objects;

  if (mDirPath.isEmpty() || iKey.isEmpty())
  {
    return objects;
  }

  mKey = iKey;
  mEnsembleDirPath = QDir(mDirPath).filePath(iKey);

  const QDir dir(mEnsembleDirPath);
  const QFileInfoList files = dir.entryInfoList({ QSL("*") + cFileSuffix }, QDir::Files, QDir::Name);

  for (const QFileInfo& fi : files)
  {
    const QDateTime fileTimeUtc = fi.lastModified().toUTC();

    if (_is_expired(fileTimeUtc, iNowUtc))
    {
      qCDebug(sLogEpgCache) << "Delete expired object" << fi.filePath();
      QFile::remove(fi.filePath());
      continue;
    }

    QFile file(fi.filePath());
    if (!file.open(QIODevice::ReadOnly))
    {
      qCWarning(sLogEpgCache) << "Could not read" << fi.filePath();
      continue;
    }

    const QByteArray data = file.readAll();
    file.close();
    std::optional<SMotSpiObject> object = deserialize(data);

    if (!object.has_value() || object_file_name(*object) != fi.fileName())
    {
      qCWarning(sLogEpgCache) << "Delete invalid object" << fi.filePath();
      QFile::remove(fi.filePath());
      continue;
    }

    mEntries.insert(fi.fileName(), { _hash(data), fileTimeUtc });
    objects.emplace_back(std::move(*object));
  }

  qCDebug(sLogEpgCache) << "Opened" << mEnsembleDirPath << "with" << objects.size() << "objects";
  return objects;
}

void EpgCache::close_ensemble()
{
  mKey.clear();
  mEnsembleDirPath.clear();
  mEntries.clear();
}

bool EpgCache::store(const SMotSpiObject& iObject, const QDateTime& iNowUtc)
{
  if (!is_open() || !is_cacheable(iObject))
  {
    return false;
  }

  const QString fileName = object_file_name(iObject);
  const QString path = QDir(mEnsembleDirPath).filePath(fileName);
  const QByteArray data = serialize(iObject);
  const QByteArray hash = _hash(data);

  if (const auto it = mEntries.find(fileName); it != mEntries.end() && it->hash == hash && QFile::exists(path))
  {
    // unchanged, only keep it from expiring
    if (it->lastTimeUtc.secsTo(iNowUtc) >= cRefreshTimeSec)
    {
      _set_file_time(path, iNowUtc);
      it->lastTimeUtc = iNowUtc;
    }
    return false;
  }

  if (!QDir().mkpath(mEnsembleDirPath))
  {
    qCWarning(sLogEpgCache) << "Could not create the directory" << mEnsembleDirPath;
    return false;
  }

  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
  {
    qCWarning(sLogEpgCache) << "Could not write" << path;
    return false;
  }

  _set_file_time(path, iNowUtc);
  mEntries.insert(fileName, { hash, iNowUtc });
  qCDebug(sLogEpgCache) << "Stored object" << iObject.contentName << "as" << path;
  return true;
}

void EpgCache::remove_expired(const QDateTime& iNowUtc) const
{
  if (mDirPath.isEmpty())
  {
    return;
  }

  QDirIterator itFiles(mDirPath, { QSL("*") + cFileSuffix }, QDir::Files, QDirIterator::Subdirectories);

  while (itFiles.hasNext())
  {
    const QFileInfo fi(itFiles.next());

    if (_is_expired(fi.lastModified().toUTC(), iNowUtc))
    {
      qCDebug(sLogEpgCache) << "Delete expired object" << fi.filePath();
      QFile::remove(fi.filePath());
    }
  }

  // remove the empty directories, the deepest first (rmdir() keeps directories which are not empty)
  QStringList dirs;
  QDirIterator itDirs(mDirPath, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);

  while (itDirs.hasNext())
  {
    dirs << itDirs.next();
  }

  std::sort(dirs.begin(), dirs.end(), [](const QString& iA, const QString& iB) { return iA.size() > iB.size(); });

  for (const QString& dir : dirs)
  {
    QDir().rmdir(dir);
  }
}

// only the objects the EpgManager can use (so no encrypted ones)
bool EpgCache::is_cacheable(const SMotSpiObject& iObject)
{
  if (iObject.isEncrypted || iObject.body.isEmpty() || iObject.contentName.isEmpty())
  {
    return false;
  }

  const MOTContentBaseType baseType = getContentBaseType(static_cast<MOTContentType>(iObject.contentType));
  return baseType == MOTBaseTypeApplication || baseType == MOTBaseTypeImage;
}

QString EpgCache::live_key(const u8 iEcc, const u16 iEId)
{
  if (iEId == 0)
  {
    return {};
  }

  return cLiveDir + QSL("/%1_%2").arg(iEcc, 2, 16, QChar('0')).arg(iEId, 4, 16, QChar('0'));
}

// The FId is a hex string (a hash of the file content), so it is safe as directory name. Other strings are refused.
QString EpgCache::file_key(const QString& iFId)
{
  static const QRegularExpression regex(QSL("^[0-9A-Za-z_-]+$"));

  if (!regex.match(iFId).hasMatch())
  {
    return {};
  }

  return cFilesDir + "/" + iFId.toLower();
}

// The ContentName identifies an object within the SPI service, the ScopeID and ProfileSubset are added to separate objects
// with the same name for different scopes or profiles. The name is hashed as it can contain any characters.
QString EpgCache::object_file_name(const SMotSpiObject& iObject)
{
  QCryptographicHash hash(QCryptographicHash::Sha1);
  hash.addData(iObject.contentName.toUtf8());
  hash.addData(QByteArrayView("\0", 1));
  hash.addData(iObject.scopeId);
  hash.addData(QByteArrayView("\0", 1));
  hash.addData(iObject.profileSubset);
  return QString::fromLatin1(hash.result().toHex().left(16)) + cFileSuffix;
}

QByteArray EpgCache::serialize(const SMotSpiObject& iObject)
{
  QByteArray data;
  QDataStream ds(&data, QIODevice::WriteOnly);
  ds.setVersion(QDataStream::Qt_6_0);
  ds << cMagic << cFormatVersion
     << iObject.contentName << (qint32)iObject.contentType
     << iObject.scopeId << iObject.scopeStart << iObject.scopeEnd << iObject.profileSubset
     << iObject.isCompressed << iObject.isEncrypted
     << iObject.body;
  return data;
}

std::optional<SMotSpiObject> EpgCache::deserialize(const QByteArray& iData)
{
  QDataStream ds(iData);
  ds.setVersion(QDataStream::Qt_6_0);

  quint32 magic = 0;
  quint16 version = 0;
  ds >> magic >> version;

  if (ds.status() != QDataStream::Ok || magic != cMagic || version != cFormatVersion)
  {
    return std::nullopt;
  }

  SMotSpiObject object;
  qint32 contentType = 0;
  ds >> object.contentName >> contentType
     >> object.scopeId >> object.scopeStart >> object.scopeEnd >> object.profileSubset
     >> object.isCompressed >> object.isEncrypted
     >> object.body;
  object.contentType = contentType;

  if (ds.status() != QDataStream::Ok || !ds.atEnd())
  {
    return std::nullopt;
  }

  return object;
}

bool EpgCache::_is_expired(const QDateTime& iFileTimeUtc, const QDateTime& iNowUtc)
{
  return !iFileTimeUtc.isValid() || iFileTimeUtc.daysTo(iNowUtc) > cMaxAgeDays;
}

QByteArray EpgCache::_hash(const QByteArray& iData)
{
  return QCryptographicHash::hash(iData, QCryptographicHash::Sha1);
}

void EpgCache::_set_file_time(const QString& iPath, const QDateTime& iTimeUtc)
{
  QFile file(iPath);
  if (!file.open(QIODevice::ReadWrite) || !file.setFileTime(iTimeUtc, QFileDevice::FileModificationTime))
  {
    qCDebug(sLogEpgCache) << "Could not set the file time of" << iPath;
  }
}
