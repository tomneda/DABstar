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
const QString cInfoFileName = QSL("ensemble.info");
constexpr i64 cMaxInfoFileSize = 1024;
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

  if (mDirPath.isEmpty() || iKey.isEmpty())
  {
    return {};
  }

  mKey = iKey;
  mEnsembleDirPath = QDir(mDirPath).filePath(iKey);

  std::vector<SMotSpiObject> objects = _read_objects(mEnsembleDirPath, iNowUtc, &mEntries);

  const SEnsembleInfo info = _read_ensemble_info(mEnsembleDirPath);
  mStoredChannel = info.channel;
  mStoredEnsembleLabel = info.ensembleLabel;

  qCDebug(sLogEpgCache) << "Opened" << mEnsembleDirPath << "with" << objects.size() << "objects";
  return objects;
}

void EpgCache::close_ensemble()
{
  mKey.clear();
  mEnsembleDirPath.clear();
  mEntries.clear();
  mChannel.clear();
  mEnsembleLabel.clear();
  mStoredChannel.clear();
  mStoredEnsembleLabel.clear();
}

void EpgCache::set_ensemble_info(const QString& iChannel, const QString& iEnsembleLabel)
{
  if (!is_open())
  {
    return;
  }

  mChannel = iChannel.trimmed();
  mEnsembleLabel = iEnsembleLabel.trimmed();
  _store_ensemble_info();
}

std::vector<EpgCache::SEnsembleInfo> EpgCache::get_live_ensembles() const
{
  return _get_ensembles(cLiveDir);
}

// The FId is the directory name, so it is known also without info file (cached by an older version).
std::vector<EpgCache::SEnsembleInfo> EpgCache::get_file_ensembles() const
{
  std::vector<SEnsembleInfo> ensembles = _get_ensembles(cFilesDir);

  for (SEnsembleInfo& info : ensembles)
  {
    if (info.channel.isEmpty())
    {
      info.channel = info.key.mid(cFilesDir.size() + 1);
    }
  }

  return ensembles;
}

std::vector<EpgCache::SEnsembleInfo> EpgCache::_get_ensembles(const QString& iSubDir) const
{
  std::vector<SEnsembleInfo> ensembles;

  if (mDirPath.isEmpty())
  {
    return ensembles;
  }

  const QDir subDir(QDir(mDirPath).filePath(iSubDir));
  const QStringList dirNames = subDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);

  for (const QString& dirName : dirNames)
  {
    const QString ensembleDirPath = subDir.filePath(dirName);

    if (QDir(ensembleDirPath).entryList({ QSL("*") + cFileSuffix }, QDir::Files).isEmpty())
    {
      continue;
    }

    SEnsembleInfo info = _read_ensemble_info(ensembleDirPath);
    info.key = iSubDir + "/" + dirName;
    ensembles.emplace_back(std::move(info));
  }

  return ensembles;
}

std::vector<SMotSpiObject> EpgCache::load_ensemble(const QString& iKey, const QDateTime& iNowUtc) const
{
  if (mDirPath.isEmpty() || iKey.isEmpty())
  {
    return {};
  }

  return _read_objects(QDir(mDirPath).filePath(iKey), iNowUtc, nullptr);
}

std::vector<SMotSpiObject> EpgCache::_read_objects(const QString& iEnsembleDirPath, const QDateTime& iNowUtc, QHash<QString, SEntry>* const opEntries)
{
  std::vector<SMotSpiObject> objects;
  const QDir dir(iEnsembleDirPath);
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

    if (opEntries != nullptr)
    {
      opEntries->insert(fi.fileName(), { _hash(data), fileTimeUtc });
    }
    objects.emplace_back(std::move(*object));
  }

  return objects;
}

// The info file contains the channel in the first and the ensemble label in the second line (UTF-8).
EpgCache::SEnsembleInfo EpgCache::_read_ensemble_info(const QString& iEnsembleDirPath)
{
  SEnsembleInfo info;
  QFile file(QDir(iEnsembleDirPath).filePath(cInfoFileName));

  if (!file.open(QIODevice::ReadOnly))
  {
    return info;
  }

  const QStringList lines = QString::fromUtf8(file.read(cMaxInfoFileSize)).split('\n');
  info.channel = lines.value(0).trimmed();
  info.ensembleLabel = lines.value(1).trimmed();
  return info;
}

// The info file is only written if the ensemble has cached objects, so no directories without objects are created.
void EpgCache::_store_ensemble_info()
{
  if (!is_open() || mChannel.isEmpty() || mEntries.isEmpty()
      || (mChannel == mStoredChannel && mEnsembleLabel == mStoredEnsembleLabel))
  {
    return;
  }

  const QString path = QDir(mEnsembleDirPath).filePath(cInfoFileName);
  const QByteArray data = (mChannel + "\n" + mEnsembleLabel + "\n").toUtf8();
  QSaveFile file(path);

  if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
  {
    qCWarning(sLogEpgCache) << "Could not write" << path;
    return;
  }

  mStoredChannel = mChannel;
  mStoredEnsembleLabel = mEnsembleLabel;
  qCDebug(sLogEpgCache) << "Stored ensemble info" << mChannel << mEnsembleLabel << "as" << path;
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
  _store_ensemble_info(); // if it is the first object of the ensemble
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
    const QString dirPath = itDirs.next();
    const QDir dir(dirPath);
    dirs << dirPath;

    // the info file of an ensemble without objects is not needed anymore
    if (dir.exists(cInfoFileName) && dir.entryList({ QSL("*") + cFileSuffix }, QDir::Files).isEmpty())
    {
      QFile::remove(dir.filePath(cInfoFileName));
    }
  }

  std::ranges::sort(dirs, [](const QString& iA, const QString& iB) { return iA.size() > iB.size(); });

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
