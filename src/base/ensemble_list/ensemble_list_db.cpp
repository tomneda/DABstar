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

#include "ensemble_list_db.h"
#include "dab_database.h"
#include "glob_enums.h"
#include "qt_compat.h"
#include <QTableView>
#include <QtSql/QSql>
#include <QtSql/QSqlQuery>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQueryModel>
#include <QVariant>
#include <QtDebug>
#include <QDir>

static const QString& sTabEnsList = DbNames::cTabEnsemble;
static const QString& sTeMode     = DbNames::cColMode;

static const QString sTeFIdOrCh             = QSL("FIdOrCh");
static const QString sTeFilePath            = QSL("FilePath");
static const QString sTeFileName            = QSL("FileName");
static const QString sTeScanLevel           = QSL("ScanLevel");
static const QString sTeEnsembleName        = QSL("EnsembleName");
static const QString& sTeEnsembleId         = DbNames::cColEnsId;
static const QString sTeItuCode             = QSL("ItuCode");
static const QString sTeNumDabDabPlus       = QSL("NumDabDabPlus");
static const QString sTeDscTyAppTy          = QSL("DscTyAppTy");
static const QString sTeAudioDataRates      = QSL("AudioDataRates");
static const QString sTeErrorProtection     = QSL("ErrorProtection");
static const QString sTeFileLengthMB        = QSL("FileLengthMB");
static const QString sTeSNR                 = QSL("SNR");
static const QString sTeMER                 = QSL("MER");
static const QString sTeBasebandOffset      = QSL("BaseBandOffset");
static const QString sTeNomFreq             = QSL("NomFreq");
static const QString sTeDateUtc             = QSL("Date");
static const QString sTeLastPlayedSId       = QSL("LastPlayedSId");

static const QString& sTabUserData = DbNames::cTabEnsUserData;
static const QString& sTuIsFav     = DbNames::cColIsFav;
static const QString& sTuNote      = DbNames::cColNote;
static const QString& sTuEnsId     = DbNames::cColEnsId;

static const QString sModeDevice = QString::number((i32)DabDatabase::EMode::Device);

// selects the given column of the user data of the current ensemble entry (used as correlated subquery),
// in device mode an entry without EId (not scanned yet) has no user data, in file mode the EId of the user data is empty
static QString sel_user_data_col(const QString& iCol)
{
  return "(SELECT u." + iCol + " FROM " + sTabUserData + " u WHERE u." + sTeMode + " = " + sTabEnsList + "." + sTeMode +
         " AND u." + sTeFIdOrCh + " = " + sTabEnsList + "." + sTeFIdOrCh +
         " AND u." + sTuEnsId + " = (CASE WHEN " + sTabEnsList + "." + sTeMode + " = " + sModeDevice +
         " THEN NULLIF(" + sTabEnsList + "." + sTeEnsembleId + ", '') ELSE '' END))";
}

// the user data columns are NOT NULL, a null QString would be bound as NULL
static QString not_null(const QString& iStr)
{
  return (iStr.isNull() ? QString("") : iStr);
}

EnsembleListDB::EnsembleListDB(const DabDatabase& iDabDatabase) :
  mDB(iDabDatabase.get_db())
{
}

void EnsembleListDB::delete_table()
{
  // the services of these entries are deleted automatically (ON DELETE CASCADE)
  QSqlQuery queryDel(mDB);
  queryDel.prepare("DELETE FROM " + sTabEnsList + " WHERE " + sTeMode + " = :mode");
  queryDel.bindValue(":mode", _cur_mode());
  (void)_exec(queryDel, "delete entries");
}

bool EnsembleListDB::is_table_existing(const EDataMode iDataMode) const
{
  assert(iDataMode != EDataMode::Invalid);
  (void)iDataMode; // the table is common for all data modes
  return mDB.tables().contains(sTabEnsList);
}

bool EnsembleListDB::insert_or_update_entry(const SDbEntryData& iEntryData, const EDbDataType iDataType) const
{
  // add new entry (UNIQUE constraint on FId will cause REPLACE if it already exists due to CREATE TABLE definition)
  QSqlQuery queryAdd(mDB);

  switch (iDataType)
  {
  case EDbDataType::InsertKeyAndS0WsData:
    // an existing entry is reset to the given data (like a REPLACE), but keeps its Id so that its services are kept
    queryAdd.prepare("INSERT INTO " + sTabEnsList + " (" +
                     sTeMode + "," +
                     sTeFIdOrCh + "," +
                     sTeFilePath + "," +
                     sTeFileName + "," +
                     sTeScanLevel + "," +
                     sTeFileLengthMB +
                     ") VALUES ("
                     ":mode, "
                     ":fidorch, "
                     ":filepath, "
                     ":filename, "
                     ":scanlevel, "
                     ":len"
                     ") ON CONFLICT(" + sTeMode + "," + sTeFIdOrCh + ") DO UPDATE SET " +
                     sTeFilePath         + " = excluded." + sTeFilePath + ", " +
                     sTeFileName         + " = excluded." + sTeFileName + ", " +
                     sTeScanLevel        + " = excluded." + sTeScanLevel + ", " +
                     sTeFileLengthMB     + " = excluded." + sTeFileLengthMB + ", " +
                     sTeEnsembleName     + " = NULL, " +
                     sTeEnsembleId       + " = NULL, " +
                     sTeItuCode          + " = NULL, " +
                     sTeDateUtc          + " = NULL, " +
                     sTeLastPlayedSId    + " = NULL, " +
                     sTeDscTyAppTy       + " = NULL, " +
                     sTeAudioDataRates   + " = NULL, " +
                     sTeNumDabDabPlus    + " = NULL, " +
                     sTeErrorProtection  + " = NULL, " +
                     sTeNomFreq          + " = 0, " +
                     sTeSNR              + " = 0, " +
                     sTeMER              + " = 0, " +
                     sTeBasebandOffset   + " = 0");
    
    queryAdd.bindValue(":fidorch", iEntryData.key.fIdOrCh);
    queryAdd.bindValue(":filepath", iEntryData.S0Ws.filePath);
    queryAdd.bindValue(":filename", iEntryData.S0Ws.fileName);
    queryAdd.bindValue(":scanlevel", (int)EScanLevel::SL0_Init);
    queryAdd.bindValue(":len", iEntryData.S0Ws.fileLengthMB);

    break;

  case EDbDataType::UpdateSL1Failed:
    queryAdd.prepare("UPDATE " + sTabEnsList + " SET " +
                     sTeScanLevel + " = :scanlevel " +
                     "WHERE " + sTeMode + " = :mode AND " + sTeFIdOrCh + " = :fidorch");
  
    queryAdd.bindValue(":fidorch", iEntryData.key.fIdOrCh);
    queryAdd.bindValue(":scanlevel", (int)EScanLevel::SL1_ScanFailed);
    break;

  case EDbDataType::UpdateSL2FibData:
    queryAdd.prepare("UPDATE " + sTabEnsList + " SET " +
                     sTeErrorProtection  + " = :errprot, " +
                     sTeNumDabDabPlus    + " = :dabdabplus, " +
                     sTeDscTyAppTy       + " = :dscTyAppTy, " +
                     sTeAudioDataRates   + " = :datarates, " +
                     sTeScanLevel        + " = :scanlevel, " +
                     sTeLastPlayedSId    + " = :lastplayedsid " +
                     "WHERE " + sTeMode + " = :mode AND " + sTeFIdOrCh + " = :fidorch");

    queryAdd.bindValue(":fidorch", iEntryData.key.fIdOrCh);
    queryAdd.bindValue(":errprot", iEntryData.S1Fib.errorProtection);
    queryAdd.bindValue(":dabdabplus", iEntryData.S1Fib.numDabDabPlus);
    queryAdd.bindValue(":dscTyAppTy", iEntryData.S1Fib.dscTyAppTy);
    queryAdd.bindValue(":datarates", iEntryData.S1Fib.audioDataRates);
    queryAdd.bindValue(":scanlevel", (int)EScanLevel::SL2_FibData);
    queryAdd.bindValue(":lastplayedsid", iEntryData.S0Ws.sIdPlayed);
    break;

  case EDbDataType::UpdateSL3MedRunData:
    queryAdd.prepare("UPDATE " + sTabEnsList + " SET " +
                      sTeEnsembleName   + " = :ensname, " +
                      sTeEnsembleId     + " = :ensid, " +
                      sTeItuCode        + " = :itucode, " +
                      sTeDateUtc        + " = :dateutc, " +
                      sTeSNR            + " = :snr, " +
                      sTeMER            + " = :mer, " +
                      sTeBasebandOffset + " = :offset, " +
                      sTeNomFreq        + " = :freq, " +
                      sTeScanLevel      + " = :scanlevel " +
                      "WHERE " + sTeMode + " = :mode AND " + sTeFIdOrCh + " = :fidorch");

    queryAdd.bindValue(":fidorch", iEntryData.key.fIdOrCh);
    queryAdd.bindValue(":scanlevel", (int)EScanLevel::SL3_MedRun);
    queryAdd.bindValue(":ensname", iEntryData.S2MedRun.ensembleName);
    queryAdd.bindValue(":ensid", iEntryData.S2MedRun.ensembleId);
    queryAdd.bindValue(":itucode", iEntryData.S2MedRun.ituCountry);
    queryAdd.bindValue(":dateutc", iEntryData.S2MedRun.dateUtc);
    queryAdd.bindValue(":snr", iEntryData.S2MedRun.snr);
    queryAdd.bindValue(":mer", iEntryData.S2MedRun.mer);
    queryAdd.bindValue(":offset", iEntryData.S2MedRun.basebandOffset);
    queryAdd.bindValue(":freq", iEntryData.S2MedRun.nomFreqkHz);
    break;

  case EDbDataType::UpdateLastPlayedSId:
    queryAdd.prepare("UPDATE " + sTabEnsList + " SET " +
                     sTeLastPlayedSId + " = :lastplayedsid " +
                     "WHERE " + sTeMode + " = :mode AND " + sTeFIdOrCh + " = :fidorch");
  
    queryAdd.bindValue(":fidorch", iEntryData.key.fIdOrCh);
    queryAdd.bindValue(":lastplayedsid", iEntryData.S0Ws.sIdPlayed);
    break;
  }

  queryAdd.bindValue(":mode", _cur_mode());

  if (!_exec(queryAdd, "insert/update entry"))
  {
    return false;
  }

  if (iDataType == EDbDataType::UpdateSL3MedRunData && mDataMode == EDataMode::Device)
  {
    return _take_over_user_data_without_eid(iEntryData.key.fIdOrCh, iEntryData.S2MedRun.ensembleId);
  }

  return true;
}

EnsembleListDB::SDbEntryData EnsembleListDB::get_entry(const QString& iFIdOrCh) const
{
  QSqlQuery query(mDB);
  query.prepare("SELECT " +
                sTeFIdOrCh          + "," +
                sTeFilePath         + "," +
                sTeFileName         + "," +
                sTeEnsembleName     + "," +
                sTeDscTyAppTy       + "," +
                sTeLastPlayedSId    +
                " FROM " + sTabEnsList + " WHERE " + sTeMode + " = :mode AND " + sTeFIdOrCh + " = :fidorch");
  query.bindValue(":mode", _cur_mode());
  query.bindValue(":fidorch", iFIdOrCh);

  SDbEntryData entryData{};

  if (query.exec() && query.next())
  {
    entryData.key.fIdOrCh    = query.value(sTeFIdOrCh).toString();
    entryData.S0Ws.filePath  = query.value(sTeFilePath).toString();
    entryData.S0Ws.fileName  = query.value(sTeFileName).toString();
    entryData.S0Ws.sIdPlayed = query.value(sTeLastPlayedSId).toString();
    entryData.S2MedRun.ensembleName = query.value(sTeEnsembleName).toString();
    entryData.S1Fib.dscTyAppTy = query.value(sTeDscTyAppTy).toString();
  }

  return entryData;
}

bool EnsembleListDB::is_entry_existing(const QString& iFIdOrCh) const
{
  QSqlQuery query(mDB);
  query.prepare("SELECT " + sTeFIdOrCh + " FROM " + sTabEnsList + " WHERE " + sTeMode + " = :mode AND " + sTeFIdOrCh + " = :fidorch");
  query.bindValue(":mode", _cur_mode());
  query.bindValue(":fidorch", iFIdOrCh);

  return query.exec() && query.next();
}

bool EnsembleListDB::delete_entry(const QString& iFIdOrCh) const
{
  QSqlQuery queryDel(mDB);
  queryDel.prepare("DELETE FROM " + sTabEnsList + " WHERE " + sTeMode + " = :mode AND " + sTeFIdOrCh + " = :fidorch");
  queryDel.bindValue(":mode", _cur_mode());
  queryDel.bindValue(":fidorch", iFIdOrCh);

  return _exec(queryDel, "delete entry");
}

bool EnsembleListDB::delete_invalid_entries() const
{
  QSqlQuery queryDel(mDB);
  queryDel.prepare("DELETE FROM " + sTabEnsList + " WHERE " + sTeMode + " = :mode AND " + sTeScanLevel + " = " + QString::number((int)EScanLevel::SL1_ScanFailed));
  queryDel.bindValue(":mode", _cur_mode());

  return _exec(queryDel, "delete invalid entries");
}

i32 EnsembleListDB::get_nr_unscanned_entries() const
{
  QSqlQuery query(mDB);
  query.prepare("SELECT COUNT(*) FROM " + sTabEnsList + " WHERE " + sTeMode + " = :mode AND (" + sTeEnsembleId + " IS NULL OR " + sTeEnsembleId + " = '')");
  query.bindValue(":mode", _cur_mode());
  return (query.exec() && query.next() ? query.value(0).toInt() : -1);
}

EnsembleListDB::SEntryCounts EnsembleListDB::get_entry_counts() const
{
  QSqlQuery query(mDB);
  query.prepare("SELECT COUNT(*), " +
                QSL("COALESCE(SUM(%1 = %2), 0), ").arg(sTeScanLevel).arg((int)EScanLevel::SL0_Init) +
                QSL("COALESCE(SUM(%1 = %2), 0), ").arg(sTeScanLevel).arg((int)EScanLevel::SL1_ScanFailed) +
                QSL("COALESCE(SUM(%1 >= %2), 0)").arg(sTeScanLevel).arg((int)EScanLevel::SL2_FibData) +
                " FROM " + sTabEnsList + " WHERE " + sTeMode + " = :mode");
  query.bindValue(":mode", _cur_mode());

  SEntryCounts counts;

  if (_exec(query, "count entries") && query.next())
  {
    counts.total      = query.value(0).toInt();
    counts.notScanned = query.value(1).toInt();
    counts.noSignal   = query.value(2).toInt();
    counts.valid      = query.value(3).toInt();
  }

  return counts;
}

QAbstractItemModel* EnsembleListDB::create_model()
{
  auto* const model = new QSqlQueryModel(this);

  QStringList cols;
  cols << "COALESCE(" + sel_user_data_col(sTuIsFav) + ", 0) AS 'Fav'"; // see CI_Fav
  if (mDataMode == EDataMode::Files)
  {
    cols << sTeFileName        + " AS 'FileName'";
    cols << sTeFIdOrCh         + " AS 'FId'";  // see CI_FId
    cols << sTeFileLengthMB    + " AS 'Size\n(MB)'";
  }
  else
  {
    cols << sTeFIdOrCh         + " AS 'Ch'"; // see CI_CH
  }
  cols << sTeScanLevel         + " AS 'SL'"; // see CI_CSL and CI_FSL
  cols << sTeEnsembleName      + " AS 'Ensemble\nName'";
  cols << "COALESCE(" + sel_user_data_col(sTuNote) + ", '') AS 'Note'"; // see CI_CNote and CI_FNote
  cols << sTeEnsembleId        + " AS 'EId'";
  cols << sTeItuCode           + " AS 'ITU\nCode'"; // see CI_CItu and CI_FItu
  cols << sTeLastPlayedSId     + " AS 'Played\nSId'";
  cols << sTeNumDabDabPlus     + " AS 'Audio\nDAB|DAB+'";
  cols << sTeAudioDataRates    + " AS 'Data Rates\n[kbps]'";
  cols << sTeErrorProtection   + " AS 'Protection\nLevels'";
  cols << sTeDscTyAppTy        + " AS 'DSCTy[AppTy]'";
  cols << sTeSNR               + " AS 'SNR\n(dB)'";
  cols << sTeMER               + " AS 'MER\n(dB)'";
  cols << sTeBasebandOffset    + " AS 'Offset\n(Hz)'";
  if (mDataMode == EDataMode::Files)
  {
    cols << sTeNomFreq         + " AS 'Ch'"; // see CI_FFreq, the channel is shown instead of the frequency
  }
  else
  {
    cols << sTeNomFreq         + " AS 'Freq\n(kHz)'";
  }
  if (mDataMode == EDataMode::Files)
  {
    cols << sTeDateUtc         + " AS 'Date\n(UTC)'";
    cols << sTeFilePath        + " AS 'FilePath'"; // see CI_FPath
  }

  QStringList scanLevelConditions;
  if (mDataFilter.showNotScannedEntries)
  {
    scanLevelConditions << sTeScanLevel + " = " + QString::number((int)EScanLevel::SL0_Init);
  }
  if (mDataFilter.showNoSignalEntries)
  {
    scanLevelConditions << sTeScanLevel + " = " + QString::number((int)EScanLevel::SL1_ScanFailed);
  }
  if (mDataFilter.showScannedEntries)
  {
    scanLevelConditions << sTeScanLevel + " >= " + QString::number((int)EScanLevel::SL2_FibData);
  }

  const QString scanLevelFilter = scanLevelConditions.isEmpty() ? "1=0" : "(" + scanLevelConditions.join(" OR ") + ")";

  QSqlQuery query(mDB);
  const QString queryStr = "SELECT " + cols.join(",") + " FROM " + sTabEnsList + " WHERE " + sTeMode + " = :mode AND " + scanLevelFilter;
  query.prepare(queryStr);
  query.bindValue(":mode", _cur_mode());

  if (_exec(query, "SELECT query"))
  {
    model->setQuery(std::move(query));

    // Force fetching of all rows to ensure rowCount() returns the correct value. This is necessary because QSqlQueryModel
    // (and its SQLITE driver) usually fetches rows incrementally (e.g. only 256 rows at a time).
    while (model->canFetchMore())
    {
      model->fetchMore();
    }
  }

  return model;
}

QString EnsembleListDB::get_full_path(const QString& iFId) const
{
  assert(mDataMode == EDataMode::Files);
  QSqlQuery query(mDB);
  query.prepare("SELECT " + sTeFilePath + ", " + sTeFileName + " FROM " + sTabEnsList + " WHERE " + sTeMode + " = :mode AND " + sTeFIdOrCh + " = :fidorch");
  query.bindValue(":mode", _cur_mode());
  query.bindValue(":fidorch", iFId);

  if (query.exec() && query.next())
  {
    const QString path = query.value(0).toString();
    QString name = query.value(1).toString(); // no const to get moved below

    if (path.isEmpty())
    {
      return name;
    }

    return QDir(path).filePath(name);
  }

  return {};
}

EnsembleListDB::SUserDataKey EnsembleListDB::get_user_data_key(const QString& iFIdOrCh) const
{
  if (iFIdOrCh.isEmpty())
  {
    return {};
  }

  if (mDataMode != EDataMode::Device)
  {
    return { iFIdOrCh, QString("") }; // the FId is unique, no EId needed
  }

  QSqlQuery query(mDB);
  query.prepare("SELECT " + sTeEnsembleId + " FROM " + sTabEnsList + " WHERE " + sTeMode + " = :mode AND " + sTeFIdOrCh + " = :fidorch");
  query.bindValue(":mode", _cur_mode());
  query.bindValue(":fidorch", iFIdOrCh);

  if (query.exec() && query.next())
  {
    if (const QString eId = query.value(0).toString();
        !eId.isEmpty())
    {
      return { iFIdOrCh, eId };
    }
  }

  return {}; // no ensemble received on this channel yet, so the user data cannot be assigned
}

EnsembleListDB::SUserData EnsembleListDB::get_user_data(const SUserDataKey& iKey) const
{
  SUserData userData;

  if (!iKey.is_valid())
  {
    return userData;
  }

  QSqlQuery query(mDB);
  query.prepare("SELECT " + sTuIsFav + ", " + sTuNote + " FROM " + sTabUserData +
                " WHERE " + sTeMode + " = :mode AND " + sTeFIdOrCh + " = :fidorch AND " + sTuEnsId + " = :ensid");
  query.bindValue(":mode", _cur_mode());
  query.bindValue(":fidorch", iKey.fIdOrCh);
  query.bindValue(":ensid", not_null(iKey.eId));

  if (query.exec() && query.next())
  {
    userData.isFav = query.value(0).toBool();
    userData.note = query.value(1).toString();
  }

  return userData;
}

bool EnsembleListDB::set_favorite(const SUserDataKey& iKey, const bool iIsFav) const
{
  if (!iKey.is_valid())
  {
    return false;
  }

  QSqlQuery query(mDB);
  query.prepare("INSERT INTO " + sTabUserData + " (" + sTeMode + "," + sTeFIdOrCh + "," + sTuEnsId + "," + sTuIsFav + ") VALUES (:mode, :fidorch, :ensid, :isfav) "
                "ON CONFLICT(" + sTeMode + "," + sTeFIdOrCh + "," + sTuEnsId + ") DO UPDATE SET " + sTuIsFav + " = excluded." + sTuIsFav);
  query.bindValue(":mode", _cur_mode());
  query.bindValue(":fidorch", iKey.fIdOrCh);
  query.bindValue(":ensid", not_null(iKey.eId));
  query.bindValue(":isfav", iIsFav ? 1 : 0);

  return _exec(query, "update ensemble favorite") && _delete_empty_user_data(iKey);
}

bool EnsembleListDB::set_note(const SUserDataKey& iKey, const QString& iNote) const
{
  if (!iKey.is_valid())
  {
    return false;
  }

  QSqlQuery query(mDB);
  query.prepare("INSERT INTO " + sTabUserData + " (" + sTeMode + "," + sTeFIdOrCh + "," + sTuEnsId + "," + sTuNote + ") VALUES (:mode, :fidorch, :ensid, :note) "
                "ON CONFLICT(" + sTeMode + "," + sTeFIdOrCh + "," + sTuEnsId + ") DO UPDATE SET " + sTuNote + " = excluded." + sTuNote);
  query.bindValue(":mode", _cur_mode());
  query.bindValue(":fidorch", iKey.fIdOrCh);
  query.bindValue(":ensid", not_null(iKey.eId));
  query.bindValue(":note", not_null(iNote));

  return _exec(query, "update ensemble note") && _delete_empty_user_data(iKey);
}

bool EnsembleListDB::_delete_empty_user_data(const SUserDataKey& iKey) const
{
  // do not keep entries without content
  QSqlQuery query(mDB);
  query.prepare("DELETE FROM " + sTabUserData + " WHERE " + sTeMode + " = :mode AND " + sTeFIdOrCh + " = :fidorch AND " + sTuEnsId + " = :ensid AND " +
                sTuIsFav + " = 0 AND " + sTuNote + " = ''");
  query.bindValue(":mode", _cur_mode());
  query.bindValue(":fidorch", iKey.fIdOrCh);
  query.bindValue(":ensid", not_null(iKey.eId));

  return _exec(query, "delete empty user data");
}

bool EnsembleListDB::_take_over_user_data_without_eid(const QString& iCh, const QString& iEId) const
{
  // Device mode user data migrated from a schema without EId has an empty EId if the channel was not scanned at that time.
  // It is assigned to the first ensemble received on this channel. Existing user data of this ensemble is not overwritten.
  if (iEId.isEmpty())
  {
    return true;
  }

  QSqlQuery query(mDB);
  query.prepare("UPDATE OR IGNORE " + sTabUserData + " SET " + sTuEnsId + " = :ensid WHERE " +
                sTeMode + " = :mode AND " + sTeFIdOrCh + " = :fidorch AND " + sTuEnsId + " = ''");
  query.bindValue(":mode", _cur_mode());
  query.bindValue(":fidorch", iCh);
  query.bindValue(":ensid", iEId);

  return _exec(query, "take over user data without EId");
}

void EnsembleListDB::set_data_filter(const SDataFilter& iDataFilter)
{
  mDataFilter = iDataFilter;
}

bool EnsembleListDB::_exec(QSqlQuery& ioQuery, const char* const iWhat) const
{
  if (!ioQuery.exec())
  {
    qCritical() << "Error: Unable to" << iWhat << ":" << ioQuery.lastError().text();
    return false;
  }

  return true;
}

i32 EnsembleListDB::_cur_mode() const
{
  assert(mDataMode != EDataMode::Invalid);
  return (i32)(mDataMode == EDataMode::Device ? DabDatabase::EMode::Device : DabDatabase::EMode::File);
}

void EnsembleListDB::set_data_mode(EnsembleListDB::EDataMode iDataMode)
{
  mDataMode = iDataMode;
}
