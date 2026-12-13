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
#include "mot_spi_object.h"
#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QString>
#include <optional>
#include <vector>

// Persistent cache of the SPI (EPG) objects of the ensembles, so the EPG of an ensemble is available directly after
// selecting it (also after a restart). The received MOT objects are stored unchanged together with their MOT parameters,
// one file per object in a directory per ensemble. Ensembles received live are identified by ECC and EId (ECC 0 = unknown)
// in the directory "live/", played files by their FId in the directory "files/", so the data of recordings and of the
// live reception do not mix up. When the ensemble or file is selected again, the objects are given back to the EpgManager,
// so they are decoded the same way as received objects.
// The modification time of a file is the time the object was received the last time, it is used for the expiry.
// The channel (FId for played files) and the label of an ensemble are stored in an info file in its directory, so the EPG
// of all received ensembles can be shown (see get_live_ensembles(), get_file_ensembles() and load_ensemble()).
class EpgCache
{
public:
  struct SEnsembleInfo
  {
    QString key;           // see live_key() and file_key()
    QString channel;       // the FId for played files, empty if not known (e.g. cached by an older version)
    QString ensembleLabel; // empty if not known
  };

  static constexpr i32 cMaxAgeDays = 14;        // objects not received again within this time are deleted
  static constexpr i32 cRefreshTimeSec = 3600;  // the file time of unchanged objects is updated at most in this interval

  explicit EpgCache(const QString& iDirPath);   // the directory is created if needed, expired objects are deleted
  ~EpgCache() = default;

  // Selects the ensemble (via its key, see live_key() and file_key()) the received objects are stored for and returns
  // its cached objects (expired ones are deleted). An empty key closes the cache.
  std::vector<SMotSpiObject> open_ensemble(const QString& iKey, const QDateTime& iNowUtc = QDateTime::currentDateTimeUtc());
  void close_ensemble();
  [[nodiscard]] bool is_open() const { return !mKey.isEmpty(); }
  [[nodiscard]] bool is_open_for(const QString& iKey) const { return is_open() && mKey == iKey; }
  [[nodiscard]] const QString& get_key() const { return mKey; } // of the opened ensemble, empty if no ensemble is opened

  // Sets the channel and the label of the opened ensemble, they are stored together with its objects
  void set_ensemble_info(const QString& iChannel, const QString& iEnsembleLabel);

  // the ensembles received live or of the played files which have cached objects, sorted by their key
  [[nodiscard]] std::vector<SEnsembleInfo> get_live_ensembles() const;
  [[nodiscard]] std::vector<SEnsembleInfo> get_file_ensembles() const;

  // returns the cached objects of the ensemble without opening it (expired and invalid objects are deleted)
  [[nodiscard]] std::vector<SMotSpiObject> load_ensemble(const QString& iKey, const QDateTime& iNowUtc = QDateTime::currentDateTimeUtc()) const;

  // stores the object for the opened ensemble if it is new or changed, returns true in this case
  bool store(const SMotSpiObject& iObject, const QDateTime& iNowUtc = QDateTime::currentDateTimeUtc());

  // deletes the expired objects (and empty directories) of all ensembles
  void remove_expired(const QDateTime& iNowUtc = QDateTime::currentDateTimeUtc()) const;

  [[nodiscard]] static bool is_cacheable(const SMotSpiObject& iObject);
  [[nodiscard]] static QString live_key(u8 iEcc, u16 iEId);       // empty if the EId is unknown
  [[nodiscard]] static QString file_key(const QString& iFId);      // empty if the FId is empty or not a valid directory name
  [[nodiscard]] static QString object_file_name(const SMotSpiObject& iObject);
  [[nodiscard]] static QByteArray serialize(const SMotSpiObject& iObject);
  [[nodiscard]] static std::optional<SMotSpiObject> deserialize(const QByteArray& iData);

private:
  struct SEntry
  {
    QByteArray hash;       // of the serialized object
    QDateTime lastTimeUtc; // of the file
  };

  const QString mDirPath;
  QString mKey;             // relative directory of the opened ensemble, empty if no ensemble is opened
  QString mEnsembleDirPath;
  QHash<QString, SEntry> mEntries; // file name -> entry, of the opened ensemble
  QString mChannel;                // of the opened ensemble, see set_ensemble_info()
  QString mEnsembleLabel;
  QString mStoredChannel;          // as stored in the info file of the opened ensemble
  QString mStoredEnsembleLabel;

  [[nodiscard]] static std::vector<SMotSpiObject> _read_objects(const QString& iEnsembleDirPath, const QDateTime& iNowUtc, QHash<QString, SEntry>* opEntries);
  [[nodiscard]] std::vector<SEnsembleInfo> _get_ensembles(const QString& iSubDir) const;
  [[nodiscard]] static SEnsembleInfo _read_ensemble_info(const QString& iEnsembleDirPath);
  void _store_ensemble_info();
  [[nodiscard]] static bool _is_expired(const QDateTime& iFileTimeUtc, const QDateTime& iNowUtc);
  [[nodiscard]] static QByteArray _hash(const QByteArray& iData);
  static void _set_file_time(const QString& iPath, const QDateTime& iTimeUtc);
};
