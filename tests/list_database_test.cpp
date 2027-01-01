#include "dab_database.h"
#include "ensemble_list_db.h"
#include "service_db.h"

#include <QAbstractItemModel>
#include <QApplication>
#include <QFile>
#include <QTemporaryDir>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlQuery>
#include <cstdio>
#include <memory>
#include <utility>
#include <vector>

namespace
{
bool check(const char* const iName, const bool iCondition)
{
  if (!iCondition)
  {
    std::fprintf(stderr, "FAILED: %s\n", iName);
  }
  return iCondition;
}

i32 count_rows(const QSqlDatabase& iDb, const QString& iQuery)
{
  QSqlQuery query(iDb);
  return (query.exec(iQuery) && query.next() ? query.value(0).toInt() : -1);
}

// returns the favorite state of the given service in the service list model, -1 if the service is not in the list
i32 get_fav_state(ServiceDB& ioServiceDb, const QString& iChannel, const u32 iSId)
{
  const std::unique_ptr<QAbstractItemModel> model(ioServiceDb.create_model(QString()));

  for (i32 rowIdx = 0; rowIdx < model->rowCount(); ++rowIdx)
  {
    if (model->data(model->index(rowIdx, ServiceDB::CI_Channel)).toString() == iChannel &&
        model->data(model->index(rowIdx, ServiceDB::CI_SId)).toUInt() == iSId)
    {
      return model->data(model->index(rowIdx, ServiceDB::CI_Fav)).toInt();
    }
  }
  return -1;
}

EnsembleListDB::SDbEntryData make_entry(const QString& iFIdOrCh)
{
  EnsembleListDB::SDbEntryData ed{};
  ed.key.fIdOrCh = iFIdOrCh;
  return ed;
}

bool test_relations_and_favorites(const QString& iDbFileName)
{
  bool ok = true;
  DabDatabase dabDb(iDbFileName);
  ok &= check("open new database", dabDb.open_db() == DabDatabase::EOpenResult::Ok);

  EnsembleListDB ensDb(dabDb);
  ServiceDB srvDb(dabDb);
  const QSqlDatabase& db = dabDb.get_db();

  // device mode: two channels with services
  ensDb.set_data_mode(EnsembleListDB::EDataMode::Device);
  srvDb.set_data_mode(ServiceDB::EDataMode::DevicePlayer);
  ok &= check("insert 5C", ensDb.insert_or_update_entry(make_entry("5C"), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
  ok &= check("insert 11D", ensDb.insert_or_update_entry(make_entry("11D"), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
  ok &= check("add service 5C/1", srvDb.add_entry("5C", "Radio A", 0x1101));
  ok &= check("add service 5C/2", srvDb.add_entry("5C", "Radio B", 0x1102));
  ok &= check("add service 11D/1", srvDb.add_entry("11D", "Radio A", 0x1101)); // same service on another channel
  ok &= check("update service label", srvDb.add_entry("5C", "Radio B new", 0x1102));
  ok &= check("three services", count_rows(db, "SELECT COUNT(*) FROM Service") == 3);
  ok &= check("channel list", srvDb.get_list_of_channels().size() == 2);

  // file mode is separated
  ensDb.set_data_mode(EnsembleListDB::EDataMode::Files);
  srvDb.set_data_mode(ServiceDB::EDataMode::FilePlayer);
  ok &= check("file mode empty", !ensDb.is_entry_existing("5C"));
  EnsembleListDB::SDbEntryData fileEntry = make_entry("a1b2c3d4");
  fileEntry.S0Ws.filePath = "/tmp";
  fileEntry.S0Ws.fileName = "rec.sdr";
  ok &= check("insert file", ensDb.insert_or_update_entry(fileEntry, EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
  ok &= check("file full path", ensDb.get_full_path("a1b2c3d4") == "/tmp/rec.sdr");
  ok &= check("add file service", srvDb.add_entry("a1b2c3d4", "Radio A", 0x1101));
  ok &= check("file channel list", srvDb.get_list_of_channels() == QList<QString>{ "a1b2c3d4" });

  // favorites are related to mode, channel/FId and SId
  srvDb.set_data_mode(ServiceDB::EDataMode::DevicePlayer);
  srvDb.set_favorite("5C", 0x1101, true);
  ok &= check("fav at 5C", get_fav_state(srvDb, "5C", 0x1101) == 1);
  ok &= check("no fav at 11D with same SId", get_fav_state(srvDb, "11D", 0x1101) == 0);
  ok &= check("other service no fav", get_fav_state(srvDb, "5C", 0x1102) == 0);
  srvDb.set_favorite("11D", 0x1101, true);
  srvDb.set_favorite("5C", 0x1101, false);
  ok &= check("fav removed at 5C", get_fav_state(srvDb, "5C", 0x1101) == 0);
  ok &= check("fav kept at 11D", get_fav_state(srvDb, "11D", 0x1101) == 1);
  srvDb.set_data_mode(ServiceDB::EDataMode::FilePlayer);
  ok &= check("no fav in file mode with same SId", get_fav_state(srvDb, "a1b2c3d4", 0x1101) == 0);
  srvDb.set_data_mode(ServiceDB::EDataMode::DevicePlayer);

  // the ECC is stored in the ensemble entry
  ok &= check("set ECC 5C", srvDb.set_ecc("5C", 0xE0));
  ok &= check("set ECC 5C again no change", !srvDb.set_ecc("5C", 0xE0));
  ok &= check("ECC stored", count_rows(db, "SELECT Ecc FROM Ensemble WHERE Mode = 0 AND FIdOrCh = '5C'") == 0xE0);
  ensDb.set_data_mode(EnsembleListDB::EDataMode::Device);

  // re-init of an ensemble entry keeps its services
  ok &= check("re-init 5C", ensDb.insert_or_update_entry(make_entry("5C"), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
  ok &= check("services kept after re-init", count_rows(db, "SELECT COUNT(*) FROM Service s JOIN Ensemble e ON e.Id = s.EnsembleRef WHERE e.FIdOrCh = '5C'") == 2);

  // deleting an ensemble entry deletes its services (cascade), but keeps the favorites
  ok &= check("delete 5C", ensDb.delete_entry("5C"));
  ok &= check("services of 5C deleted", count_rows(db, "SELECT COUNT(*) FROM Service") == 2);
  ensDb.delete_table();
  ok &= check("device services deleted", count_rows(db, "SELECT COUNT(*) FROM Service") == 1);
  ok &= check("file entry kept", count_rows(db, "SELECT COUNT(*) FROM Ensemble WHERE Mode = 1") == 1);
  ok &= check("favorites kept", count_rows(db, "SELECT COUNT(*) FROM Favorite") == 1);

  return ok;
}

// returns the favorite state and note of the given entry in the ensemble list model, isFav is -1 if the entry is not in the list
std::pair<i32, QString> get_ens_user_data(EnsembleListDB& ioEnsDb, const QString& iFIdOrCh)
{
  const std::unique_ptr<QAbstractItemModel> model(ioEnsDb.create_model());
  const bool isDevice = (ioEnsDb.get_data_mode() == EnsembleListDB::EDataMode::Device);
  const i32 keyCol = (isDevice ? EnsembleListDB::CI_CH : EnsembleListDB::CI_FId);
  const i32 noteCol = (isDevice ? EnsembleListDB::CI_CNote : EnsembleListDB::CI_FNote);

  for (i32 rowIdx = 0; rowIdx < model->rowCount(); ++rowIdx)
  {
    if (model->data(model->index(rowIdx, keyCol)).toString() == iFIdOrCh)
    {
      return { model->data(model->index(rowIdx, EnsembleListDB::CI_Fav)).toInt(), model->data(model->index(rowIdx, noteCol)).toString() };
    }
  }
  return { -1, QString() };
}

// stores the given EId to the entry like a scan does (SL3), an empty EId is stored like a not decodable ensemble
bool set_eid(EnsembleListDB& ioEnsDb, const QString& iFIdOrCh, const QString& iEId)
{
  EnsembleListDB::SDbEntryData ed = make_entry(iFIdOrCh);
  ed.S2MedRun.ensembleId = iEId;
  return ioEnsDb.insert_or_update_entry(ed, EnsembleListDB::EDbDataType::UpdateSL3MedRunData);
}

bool test_ensemble_user_data(const QString& iDbFileName)
{
  bool ok = true;
  DabDatabase dabDb(iDbFileName);
  ok &= check("open user data database", dabDb.open_db() == DabDatabase::EOpenResult::Ok);

  EnsembleListDB ensDb(dabDb);
  const QSqlDatabase& db = dabDb.get_db();
  const QString note = "Good reception on the balcony";

  ensDb.set_data_mode(EnsembleListDB::EDataMode::Device);
  ok &= check("insert 5C", ensDb.insert_or_update_entry(make_entry("5C"), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
  ok &= check("insert 11D", ensDb.insert_or_update_entry(make_entry("11D"), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
  ok &= check("no user data initially", get_ens_user_data(ensDb, "5C") == std::make_pair(0, QString()));

  // without a received ensemble (EId) no user data can be assigned in device mode
  ok &= check("no key without EId", !ensDb.get_user_data_key("5C").is_valid());
  ok &= check("no key for empty channel", !ensDb.get_user_data_key("").is_valid());
  ok &= check("no key for unknown channel", !ensDb.get_user_data_key("13F").is_valid());
  ok &= check("set fav without EId fails", !ensDb.set_favorite(ensDb.get_user_data_key("5C"), true));
  ok &= check("set note without EId fails", !ensDb.set_note(ensDb.get_user_data_key("5C"), note));
  ok &= check("no user data stored without EId", count_rows(db, "SELECT COUNT(*) FROM EnsembleUserData") == 0);

  ok &= check("scan 5C", set_eid(ensDb, "5C", "10c1"));
  ok &= check("scan 11D", set_eid(ensDb, "11D", "10d2"));
  const EnsembleListDB::SUserDataKey key5C = ensDb.get_user_data_key("5C");
  ok &= check("key with EId", key5C.is_valid() && key5C.fIdOrCh == "5C" && key5C.eId == "10c1");

  ok &= check("set fav 5C", ensDb.set_favorite(key5C, true));
  ok &= check("set note 5C", ensDb.set_note(key5C, note));
  ok &= check("model shows fav and note", get_ens_user_data(ensDb, "5C") == std::make_pair(1, note));
  ok &= check("other entry without user data", get_ens_user_data(ensDb, "11D") == std::make_pair(0, QString()));
  const EnsembleListDB::SUserData ud = ensDb.get_user_data(key5C);
  ok &= check("get user data", ud.isFav && ud.note == note);
  ok &= check("user data stored with EId", count_rows(db, "SELECT COUNT(*) FROM EnsembleUserData WHERE Mode = 0 AND FIdOrCh = '5C' AND EnsembleId = '10c1'") == 1);

  // file mode is separated and needs no EId
  ensDb.set_data_mode(EnsembleListDB::EDataMode::Files);
  ok &= check("insert file 5C", ensDb.insert_or_update_entry(make_entry("5C"), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
  ok &= check("file mode without user data", get_ens_user_data(ensDb, "5C") == std::make_pair(0, QString()));
  const EnsembleListDB::SUserDataKey keyFile = ensDb.get_user_data_key("5C");
  ok &= check("file key without EId", keyFile.is_valid() && keyFile.eId.isEmpty());
  ok &= check("file mode get user data empty", !ensDb.get_user_data(keyFile).isFav);
  ok &= check("set file note", ensDb.set_note(keyFile, "file note"));
  ok &= check("file note shown", get_ens_user_data(ensDb, "5C") == std::make_pair(0, QString("file note")));
  ok &= check("file scan keeps note", set_eid(ensDb, "5C", "10c1") && ensDb.get_user_data_key("5C") == keyFile);
  ok &= check("file note shown after scan", get_ens_user_data(ensDb, "5C") == std::make_pair(0, QString("file note")));
  ok &= check("clear file note", ensDb.set_note(keyFile, QString()));
  ensDb.set_data_mode(EnsembleListDB::EDataMode::Device);
  ok &= check("device data not changed by file mode", get_ens_user_data(ensDb, "5C") == std::make_pair(1, note));

  // the user data survives re-init, deleting and resetting of the ensemble list, it is shown again with the same EId
  ok &= check("re-init 5C", ensDb.insert_or_update_entry(make_entry("5C"), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
  ok &= check("user data hidden after re-init", get_ens_user_data(ensDb, "5C") == std::make_pair(0, QString()));
  ok &= check("user data kept after re-init", count_rows(db, "SELECT COUNT(*) FROM EnsembleUserData") == 1);
  ok &= check("rescan 5C", set_eid(ensDb, "5C", "10c1"));
  ok &= check("user data shown after rescan", get_ens_user_data(ensDb, "5C") == std::make_pair(1, note));
  ensDb.delete_table();
  ok &= check("user data kept after delete", count_rows(db, "SELECT COUNT(*) FROM EnsembleUserData") == 1);
  ok &= check("re-add 5C", ensDb.insert_or_update_entry(make_entry("5C"), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
  ok &= check("re-add scan 5C", set_eid(ensDb, "5C", "10c1"));
  ok &= check("user data shown again", get_ens_user_data(ensDb, "5C") == std::make_pair(1, note));

  // another ensemble on the same channel (e.g. after moving) does not show the user data of the previous ensemble
  ok &= check("other ensemble on 5C", set_eid(ensDb, "5C", "e3a1"));
  ok &= check("other ensemble without user data", get_ens_user_data(ensDb, "5C") == std::make_pair(0, QString()));
  const EnsembleListDB::SUserDataKey key5COther = ensDb.get_user_data_key("5C");
  ok &= check("other ensemble key", key5COther.eId == "e3a1" && !(key5COther == key5C));
  ok &= check("other ensemble get user data empty", ensDb.get_user_data(key5COther).note.isEmpty());
  ok &= check("set note other ensemble", ensDb.set_note(key5COther, "other note"));
  ok &= check("other ensemble note shown", get_ens_user_data(ensDb, "5C") == std::make_pair(0, QString("other note")));
  ok &= check("both user data kept", count_rows(db, "SELECT COUNT(*) FROM EnsembleUserData") == 2);
  ok &= check("back to first ensemble", set_eid(ensDb, "5C", "10c1"));
  ok &= check("first ensemble user data shown again", get_ens_user_data(ensDb, "5C") == std::make_pair(1, note));
  ok &= check("other ensemble data still stored", ensDb.get_user_data(key5COther).note == "other note");

  // clearing fav and note removes the row
  ok &= check("clear fav 5C", ensDb.set_favorite(key5C, false));
  ok &= check("row kept with note", count_rows(db, "SELECT COUNT(*) FROM EnsembleUserData") == 2);
  ok &= check("clear note 5C", ensDb.set_note(key5C, QString()));
  ok &= check("clear note other ensemble", ensDb.set_note(key5COther, QString()));
  ok &= check("empty rows removed", count_rows(db, "SELECT COUNT(*) FROM EnsembleUserData") == 0);

  return ok;
}

bool is_counts(const EnsembleListDB::SEntryCounts& iCounts, const i32 iTotal, const i32 iNotScanned, const i32 iNoSignal, const i32 iValid)
{
  return iCounts.total == iTotal && iCounts.notScanned == iNotScanned && iCounts.noSignal == iNoSignal && iCounts.valid == iValid;
}

bool test_ensemble_entry_counts(const QString& iDbFileName)
{
  bool ok = true;
  DabDatabase dabDb(iDbFileName);
  ok &= check("open entry counts database", dabDb.open_db() == DabDatabase::EOpenResult::Ok);

  EnsembleListDB ensDb(dabDb);

  ensDb.set_data_mode(EnsembleListDB::EDataMode::Device);
  ok &= check("empty counts", is_counts(ensDb.get_entry_counts(), 0, 0, 0, 0));

  ok &= check("insert 5C", ensDb.insert_or_update_entry(make_entry("5C"), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
  ok &= check("insert 11D", ensDb.insert_or_update_entry(make_entry("11D"), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
  ok &= check("insert 12C", ensDb.insert_or_update_entry(make_entry("12C"), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
  ok &= check("5C failed", ensDb.insert_or_update_entry(make_entry("5C"), EnsembleListDB::EDbDataType::UpdateSL1Failed));
  ok &= check("11D fib data", ensDb.insert_or_update_entry(make_entry("11D"), EnsembleListDB::EDbDataType::UpdateSL2FibData));
  ok &= check("device counts", is_counts(ensDb.get_entry_counts(), 3, 1, 1, 1));

  ok &= check("11D med run data", ensDb.insert_or_update_entry(make_entry("11D"), EnsembleListDB::EDbDataType::UpdateSL3MedRunData));
  ok &= check("med run data counts as valid", is_counts(ensDb.get_entry_counts(), 3, 1, 1, 1));

  // the data filter has no influence on the counts
  EnsembleListDB::SDataFilter filter;
  filter.showNotScannedEntries = false;
  filter.showNoSignalEntries = false;
  ensDb.set_data_filter(filter);
  ok &= check("counts independent of filter", is_counts(ensDb.get_entry_counts(), 3, 1, 1, 1));
  ensDb.set_data_filter(EnsembleListDB::SDataFilter{});

  // file mode is counted separately
  ensDb.set_data_mode(EnsembleListDB::EDataMode::Files);
  ok &= check("file mode empty", is_counts(ensDb.get_entry_counts(), 0, 0, 0, 0));
  ok &= check("insert file", ensDb.insert_or_update_entry(make_entry("a1b2c3d4"), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
  ok &= check("file mode counts", is_counts(ensDb.get_entry_counts(), 1, 1, 0, 0));

  ensDb.set_data_mode(EnsembleListDB::EDataMode::Device);
  ok &= check("delete invalid", ensDb.delete_invalid_entries());
  ok &= check("counts after delete invalid", is_counts(ensDb.get_entry_counts(), 2, 1, 0, 1));
  ensDb.delete_table();
  ok &= check("counts after delete table", is_counts(ensDb.get_entry_counts(), 0, 0, 0, 0));

  return ok;
}

// executes a query via an own connection (like another program or DABstar instance), returns the first value
QVariant exec_raw(const QString& iDbFileName, const QString& iQuery)
{
  QVariant value;
  {
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", "Raw");
    db.setDatabaseName(iDbFileName);
    if (db.open())
    {
      QSqlQuery query(db);
      if (query.exec(iQuery) && query.next())
      {
        value = query.value(0);
      }
    }
    db.close();
  }
  QSqlDatabase::removeDatabase("Raw");
  return value;
}

bool test_open_handling(const QString& iDir)
{
  bool ok = true;
  const QString dbFileName = iDir + "/open.db";

  // new database gets the current schema version
  {
    DabDatabase dabDb(dbFileName);
    ok &= check("open fresh", dabDb.open_db() == DabDatabase::EOpenResult::Ok);
    ServiceDB srvDb(dabDb);
    srvDb.set_favorite("5C", 0x1101, true);
  }
  ok &= check("schema version set", exec_raw(dbFileName, "PRAGMA user_version").toInt() == DabDatabase::cSchemaVersion);

  // reopen keeps the content
  {
    DabDatabase dabDb(dbFileName);
    ok &= check("reopen", dabDb.open_db() == DabDatabase::EOpenResult::Ok);
  }
  ok &= check("favorite kept after reopen", exec_raw(dbFileName, "SELECT COUNT(*) FROM Favorite").toInt() == 1);

  // a database of a newer DABstar version must not be touched
  (void)exec_raw(dbFileName, "PRAGMA user_version = 99");
  {
    DabDatabase dabDb(dbFileName);
    ok &= check("newer version detected", dabDb.open_db() == DabDatabase::EOpenResult::NewerSchemaVersion);
  }
  ok &= check("newer version not deleted", exec_raw(dbFileName, "SELECT COUNT(*) FROM Favorite").toInt() == 1);
  ok &= check("newer version unchanged", exec_raw(dbFileName, "PRAGMA user_version").toInt() == 99);
  (void)exec_raw(dbFileName, QSL("PRAGMA user_version = %1").arg(DabDatabase::cSchemaVersion));

  // a database locked by another instance must not be deleted
  {
    QSqlDatabase lockDb = QSqlDatabase::addDatabase("QSQLITE", "Lock");
    lockDb.setDatabaseName(dbFileName);
    ok &= check("lock open", lockDb.open());
    QSqlQuery lockQuery(lockDb);
    ok &= check("lock exclusive", lockQuery.exec("BEGIN EXCLUSIVE"));
    {
      DabDatabase dabDb(dbFileName);
      ok &= check("locked database fails", dabDb.open_db() == DabDatabase::EOpenResult::Failed);
    }
    ok &= check("unlock", lockQuery.exec("ROLLBACK"));
    lockQuery.finish();
    lockDb.close();
  }
  QSqlDatabase::removeDatabase("Lock");
  ok &= check("locked database not deleted", exec_raw(dbFileName, "SELECT COUNT(*) FROM Favorite").toInt() == 1);

  // a corrupted database is created anew
  const QString corruptFileName = iDir + "/corrupt.db";
  {
    QFile file(corruptFileName);
    ok &= check("write corrupt file", file.open(QIODevice::WriteOnly) && file.write(QByteArray(8192, 'x')) == 8192);
  }
  {
    DabDatabase dabDb(corruptFileName);
    ok &= check("corrupt database recreated", dabDb.open_db() == DabDatabase::EOpenResult::Ok);
  }
  ok &= check("recreated database usable", exec_raw(corruptFileName, "SELECT COUNT(*) FROM Favorite").toInt() == 0);
  ok &= check("recreated schema version", exec_raw(corruptFileName, "PRAGMA user_version").toInt() == DabDatabase::cSchemaVersion);

  return ok;
}

// removes the tables and columns added with schema version 4
// back to schema version 4
bool join_num_dab_columns(QSqlQuery& ioQuery)
{
  return ioQuery.exec("ALTER TABLE Ensemble ADD COLUMN NumDabDabPlus TEXT") &&
         ioQuery.exec("ALTER TABLE Ensemble DROP COLUMN NumDab") &&
         ioQuery.exec("ALTER TABLE Ensemble DROP COLUMN NumDabPlus");
}

// back to schema version 3
bool remove_deep_scan_schema(QSqlQuery& ioQuery)
{
  bool ok = join_num_dab_columns(ioQuery) && ioQuery.exec("DROP TABLE ServiceDetails");
  for (const char* const pCol : { "RecStart", "RecLength", "NumSlides", "NumLogos", "NumProgrammes", "NumJournaline", "NumDlPlus", "NumDrc", "NumTransmitters",
                                  "Transmitter", "FicErrorRate", "AudioErrorRate" })
  {
    ok = ioQuery.exec(QString("ALTER TABLE Ensemble DROP COLUMN ") + pCol) && ok;
  }
  return ok;
}

bool test_migration_v1(const QString& iDbFileName)
{
  bool ok = true;

  // create a database and reduce it to schema version 1 (without the user data table)
  {
    DabDatabase dabDb(iDbFileName);
    ok &= check("open for migration", dabDb.open_db() == DabDatabase::EOpenResult::Ok);
    ServiceDB srvDb(dabDb);
    srvDb.set_favorite("5C", 0x1101, true);
    QSqlQuery query(dabDb.get_db());
    ok &= check("drop user data table", query.exec("DROP TABLE EnsembleUserData"));
    ok &= check("remove deep scan schema", remove_deep_scan_schema(query));
    ok &= check("set version 1", query.exec("PRAGMA user_version = 1"));
  }

  {
    DabDatabase dabDb(iDbFileName);
    ok &= check("open v1 database", dabDb.open_db() == DabDatabase::EOpenResult::Ok);
    ok &= check("user data table created", dabDb.get_db().tables().contains("EnsembleUserData"));
    ok &= check("favorite kept after migration", count_rows(dabDb.get_db(), "SELECT COUNT(*) FROM Favorite") == 1);
  }
  ok &= check("migrated schema version", exec_raw(iDbFileName, "PRAGMA user_version").toInt() == DabDatabase::cSchemaVersion);

  return ok;
}

bool test_migration_v2(const QString& iDbFileName)
{
  bool ok = true;

  // create a database and reduce the user data table to schema version 2 (without EId)
  {
    DabDatabase dabDb(iDbFileName);
    ok &= check("open for migration v2", dabDb.open_db() == DabDatabase::EOpenResult::Ok);
    EnsembleListDB ensDb(dabDb);
    ensDb.set_data_mode(EnsembleListDB::EDataMode::Device);
    ok &= check("v2 insert 5C", ensDb.insert_or_update_entry(make_entry("5C"), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
    ok &= check("v2 insert 11D", ensDb.insert_or_update_entry(make_entry("11D"), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
    ok &= check("v2 scan 5C", set_eid(ensDb, "5C", "10c1"));
    ensDb.set_data_mode(EnsembleListDB::EDataMode::Files);
    ok &= check("v2 insert file", ensDb.insert_or_update_entry(make_entry("a1b2c3d4"), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
    ok &= check("v2 scan file", set_eid(ensDb, "a1b2c3d4", "10c1"));

    QSqlQuery query(dabDb.get_db());
    ok &= check("drop user data table v3", query.exec("DROP TABLE EnsembleUserData"));
    ok &= check("create user data table v2", query.exec("CREATE TABLE EnsembleUserData (Mode INTEGER NOT NULL, FIdOrCh TEXT NOT NULL, "
                                                        "IsFav INTEGER NOT NULL DEFAULT 0, Note TEXT NOT NULL DEFAULT '', PRIMARY KEY(Mode, FIdOrCh))"));
    ok &= check("insert v2 user data", query.exec("INSERT INTO EnsembleUserData (Mode, FIdOrCh, IsFav, Note) VALUES "
                                                  "(0, '5C', 1, 'scanned'), (0, '11D', 0, 'not scanned'), (0, '13F', 1, ''), (1, 'a1b2c3d4', 1, 'file')"));
    ok &= check("remove deep scan schema", remove_deep_scan_schema(query));
    ok &= check("set version 2", query.exec("PRAGMA user_version = 2"));
  }

  {
    DabDatabase dabDb(iDbFileName);
    ok &= check("open v2 database", dabDb.open_db() == DabDatabase::EOpenResult::Ok);
    const QSqlDatabase& db = dabDb.get_db();
    ok &= check("v2 all rows migrated", count_rows(db, "SELECT COUNT(*) FROM EnsembleUserData") == 4);
    ok &= check("v2 scanned channel gets EId", count_rows(db, "SELECT COUNT(*) FROM EnsembleUserData WHERE Mode = 0 AND FIdOrCh = '5C' AND EnsembleId = '10c1'") == 1);
    ok &= check("v2 unscanned channel without EId", count_rows(db, "SELECT COUNT(*) FROM EnsembleUserData WHERE Mode = 0 AND FIdOrCh = '11D' AND EnsembleId = ''") == 1);
    ok &= check("v2 unknown channel without EId", count_rows(db, "SELECT COUNT(*) FROM EnsembleUserData WHERE Mode = 0 AND FIdOrCh = '13F' AND EnsembleId = ''") == 1);
    ok &= check("v2 file without EId", count_rows(db, "SELECT COUNT(*) FROM EnsembleUserData WHERE Mode = 1 AND EnsembleId = ''") == 1);

    EnsembleListDB ensDb(dabDb);
    ensDb.set_data_mode(EnsembleListDB::EDataMode::Device);
    ok &= check("v2 scanned shown", get_ens_user_data(ensDb, "5C") == std::make_pair(1, QString("scanned")));
    ok &= check("v2 unscanned hidden", get_ens_user_data(ensDb, "11D") == std::make_pair(0, QString()));

    // the first scan of the channel takes over the user data without EId
    ok &= check("v2 scan 11D", set_eid(ensDb, "11D", "10d2"));
    ok &= check("v2 unscanned taken over", get_ens_user_data(ensDb, "11D") == std::make_pair(0, QString("not scanned")));
    ok &= check("v2 taken over with EId", count_rows(db, "SELECT COUNT(*) FROM EnsembleUserData WHERE FIdOrCh = '11D' AND EnsembleId = '10d2'") == 1);
    ok &= check("v2 other ensemble no take over", set_eid(ensDb, "11D", "e3a1") && get_ens_user_data(ensDb, "11D") == std::make_pair(0, QString()));

    ensDb.set_data_mode(EnsembleListDB::EDataMode::Files);
    ok &= check("v2 file shown", get_ens_user_data(ensDb, "a1b2c3d4") == std::make_pair(1, QString("file")));
  }
  ok &= check("v2 migrated schema version", exec_raw(iDbFileName, "PRAGMA user_version").toInt() == DabDatabase::cSchemaVersion);

  return ok;
}

// the column "Start" shows the start time of the recording, or only the date if it is not known, the length is stored by each scan
bool test_record_start(const QString& iDbFileName)
{
  DabDatabase dabDb(iDbFileName);
  bool ok = check("open for record start", dabDb.open_db() == DabDatabase::EOpenResult::Ok);
  EnsembleListDB ensDb(dabDb);
  ensDb.set_data_mode(EnsembleListDB::EDataMode::Files);

  const auto get_text = [&ensDb](const QString& iHeader)
  {
    const std::unique_ptr<QAbstractItemModel> pModel(ensDb.create_model());
    for (i32 col = 0; col < pModel->columnCount(); ++col)
    {
      if (pModel->headerData(col, Qt::Horizontal).toString() == iHeader)
      {
        return pModel->data(pModel->index(0, col)).toString();
      }
    }
    return QString("no column");
  };
  const auto get_start = [&get_text]() { return get_text("Start\n(UTC)"); };
  const auto get_length = [&get_text]() { return get_text("Length\n(h:m:s)"); };

  EnsembleListDB::SDbEntryData entry = make_entry("a1b2c3d4");
  ok &= check("record start insert", ensDb.insert_or_update_entry(entry, EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
  ok &= check("record start empty", get_start().isEmpty() && get_length().isEmpty());

  entry.S2MedRun.dateUtc = "2025-12-31";
  ok &= check("store date only", ensDb.insert_or_update_entry(entry, EnsembleListDB::EDbDataType::UpdateSL3MedRunData));
  ok &= check("date shown", get_start() == "2025-12-31");

  entry.S2MedRun.recStart = "2025-12-31 23:59";
  entry.S2MedRun.recLength = "00:06:18";
  ok &= check("store start time", ensDb.insert_or_update_entry(entry, EnsembleListDB::EDbDataType::UpdateSL3MedRunData));
  ok &= check("start time shown", get_start() == "2025-12-31 23:59");
  ok &= check("length shown", get_length() == "00:06:18");

  entry.S2MedRun.recStart.clear();
  entry.S2MedRun.recLength.clear();
  ok &= check("store unknown start time", ensDb.insert_or_update_entry(entry, EnsembleListDB::EDbDataType::UpdateSL3MedRunData));
  ok &= check("store unknown start time (deep scan)", ensDb.insert_or_update_entry(entry, EnsembleListDB::EDbDataType::UpdateSL4DeepScanData));
  ok &= check("start time kept", get_start() == "2025-12-31 23:59");
  ok &= check("length kept", get_length() == "00:06:18");

  ok &= check("record start delete", ensDb.delete_entry("a1b2c3d4"));
  return ok;
}

// a schema version 4 database had the numbers of DAB and DAB+ services in one text column
bool test_migration_v4(const QString& iDbFileName)
{
  bool ok = true;

  {
    DabDatabase dabDb(iDbFileName);
    ok &= check("open for migration v4", dabDb.open_db() == DabDatabase::EOpenResult::Ok);
    EnsembleListDB ensDb(dabDb);
    ensDb.set_data_mode(EnsembleListDB::EDataMode::Files);
    ok &= check("v4 insert scanned", ensDb.insert_or_update_entry(make_entry("a1b2c3d4"), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
    ok &= check("v4 insert not scanned", ensDb.insert_or_update_entry(make_entry("b1b2c3d4"), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));

    QSqlQuery query(dabDb.get_db());
    ok &= check("join columns", join_num_dab_columns(query));
    ok &= check("v4 data", query.exec("UPDATE Ensemble SET NumDabDabPlus = '03|12' WHERE FIdOrCh = 'a1b2c3d4'"));
    ok &= check("set version 4", query.exec("PRAGMA user_version = 4"));
  }

  DabDatabase dabDb(iDbFileName);
  ok &= check("open v4 database", dabDb.open_db() == DabDatabase::EOpenResult::Ok);
  const QSqlDatabase& db = dabDb.get_db();
  ok &= check("v4 numbers split", count_rows(db, "SELECT COUNT(*) FROM Ensemble WHERE FIdOrCh = 'a1b2c3d4' AND NumDab = 3 AND NumDabPlus = 12") == 1);
  ok &= check("v4 not scanned stays empty", count_rows(db, "SELECT COUNT(*) FROM Ensemble WHERE FIdOrCh = 'b1b2c3d4' AND NumDab IS NULL AND NumDabPlus IS NULL") == 1);

  EnsembleListDB ensDb(dabDb);
  ensDb.set_data_mode(EnsembleListDB::EDataMode::Files);
  EnsembleListDB::SDbEntryData entry = make_entry("b1b2c3d4");
  entry.S1Fib.numDab = 1;
  entry.S1Fib.numDabPlus = 9;
  ok &= check("store numbers", ensDb.insert_or_update_entry(entry, EnsembleListDB::EDbDataType::UpdateSL2FibData));
  ok &= check("numbers stored", count_rows(db, "SELECT COUNT(*) FROM Ensemble WHERE FIdOrCh = 'b1b2c3d4' AND NumDab = 1 AND NumDabPlus = 9") == 1);

  // the frequency column is accessed with a fixed column index
  const std::unique_ptr<QAbstractItemModel> pModel(ensDb.create_model());
  ok &= check("frequency column", pModel->headerData(EnsembleListDB::CI_FFreq, Qt::Horizontal).toString() == "Ch");
  return ok;
}

EnsembleListDB::SDbEntryData make_deep_scan_entry(const QString& iFId)
{
  EnsembleListDB::SDbEntryData entry = make_entry(iFId);
  entry.S2MedRun.recStart = "2025-12-31 23:59";
  entry.S2MedRun.recLength = "00:06:18";
  auto& ds = entry.S4DeepScan;
  ds.numSlides = 12;
  ds.numLogos = 3;
  ds.numProgrammes = 240;
  ds.numDlPlus = 5;
  ds.numDrc = 4;
  ds.numTransmitters = 2;
  ds.transmitter = "Berlin";
  ds.audioErrorRate = 0.5;
  EnsembleListDB::SServiceDetails sd;
  sd.SId = 0xD210;
  sd.label = "Radio A";
  sd.isAudio = true;
  sd.isDabPlus = true;
  sd.bitRate = 96;
  sd.errorProtection = "EEP 3-A";
  sd.programType = 0;
  sd.numSlides = 7;
  ds.services.push_back(sd);
  sd = {};
  sd.SId = 0xE0D01234;
  sd.label = "Data";
  ds.services.push_back(sd);
  return entry;
}

// a schema version 3 database had neither the deep scan columns nor the service details
bool test_deep_scan(const QString& iDbFileName)
{
  bool ok = true;
  const QString fId = "a1b2c3d4";

  {
    DabDatabase dabDb(iDbFileName);
    ok &= check("open for migration v3", dabDb.open_db() == DabDatabase::EOpenResult::Ok);
    EnsembleListDB ensDb(dabDb);
    ensDb.set_data_mode(EnsembleListDB::EDataMode::Files);
    ok &= check("v3 insert file", ensDb.insert_or_update_entry(make_entry(fId), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
    ok &= check("v3 scan file", set_eid(ensDb, fId, "10c1"));

    QSqlQuery query(dabDb.get_db());
    ok &= check("remove deep scan schema", remove_deep_scan_schema(query));
    ok &= check("set version 3", query.exec("PRAGMA user_version = 3"));
  }

  DabDatabase dabDb(iDbFileName);
  ok &= check("open v3 database", dabDb.open_db() == DabDatabase::EOpenResult::Ok);
  const QSqlDatabase& db = dabDb.get_db();
  ok &= check("v3 entry kept", count_rows(db, "SELECT COUNT(*) FROM Ensemble WHERE EnsembleId = '10c1' AND ScanLevel = 3 AND NumSlides IS NULL") == 1);

  EnsembleListDB ensDb(dabDb);
  ServiceDB srvDb(dabDb);
  ensDb.set_data_mode(EnsembleListDB::EDataMode::Files);
  srvDb.set_data_mode(ServiceDB::EDataMode::FilePlayer);

  ok &= check("store deep scan", ensDb.insert_or_update_entry(make_deep_scan_entry(fId), EnsembleListDB::EDbDataType::UpdateSL4DeepScanData));
  ok &= check("deep scan level", ensDb.get_entry(fId).S0Ws.scanLevel == 4);
  ok &= check("deep scan data", count_rows(db, "SELECT COUNT(*) FROM Ensemble WHERE NumSlides = 12 AND NumDlPlus = 5 AND NumDrc = 4 AND Transmitter = 'Berlin' AND FicErrorRate IS NULL AND EnsembleId = '10c1'") == 1);

  std::vector<EnsembleListDB::SServiceDetails> details = ensDb.get_service_details(fId);
  ok &= check("service details", details.size() == 2 && details[0].SId == 0xD210 && details[0].label == "Radio A" && details[0].isDabPlus && details[0].numSlides == 7);
  ok &= check("32 bit SId", details.size() == 2 && details[1].SId == 0xE0D01234 && !details[1].isAudio);
  ok &= check("programme type 0 differs from unknown", details.size() == 2 && details[0].programType == 0 && !details[1].programType.has_value());

  // the path must stay in its column, the model is used with fixed column indices
  const std::unique_ptr<QAbstractItemModel> pModel(ensDb.create_model());
  ok &= check("file path is last column", pModel->columnCount() == EnsembleListDB::CI_FPath + 1 &&
                                          pModel->headerData(EnsembleListDB::CI_FPath, Qt::Horizontal).toString() == "FilePath");

  i32 drcCol = -1;
  for (i32 colIdx = 1; colIdx < pModel->columnCount(); ++colIdx)
  {
    if (pModel->headerData(colIdx, Qt::Horizontal).toString() == "DRC")
    {
      drcCol = colIdx;
    }
  }
  ok &= check("DRC column behind DL+", drcCol > 0 && pModel->headerData(drcCol - 1, Qt::Horizontal).toString() == "DL+" &&
                                       pModel->data(pModel->index(0, drcCol)).toInt() == 4);

  // neither a quick scan nor playing the file reduces the scan level, also the service details are kept
  srvDb.add_entry(fId, "Radio A", 0xD210);
  srvDb.delete_channel(fId);
  ok &= check("quick scan FIB data", ensDb.insert_or_update_entry(make_entry(fId), EnsembleListDB::EDbDataType::UpdateSL2FibData));
  ok &= check("quick scan deferred data", set_eid(ensDb, fId, "10c2"));
  ok &= check("level kept after quick scan", ensDb.get_entry(fId).S0Ws.scanLevel == 4);
  ok &= check("details kept after quick scan", ensDb.get_service_details(fId).size() == 2);

  // a repeated deep scan replaces the details
  EnsembleListDB::SDbEntryData entry = make_deep_scan_entry(fId);
  entry.S4DeepScan.services.pop_back();
  ok &= check("repeat deep scan", ensDb.insert_or_update_entry(entry, EnsembleListDB::EDbDataType::UpdateSL4DeepScanData));
  ok &= check("details replaced", ensDb.get_service_details(fId).size() == 1);

  ok &= check("re-init file", ensDb.insert_or_update_entry(make_entry(fId), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
  ok &= check("re-init resets deep scan", ensDb.get_entry(fId).S0Ws.scanLevel == 0 && ensDb.get_service_details(fId).empty() &&
                                          count_rows(db, "SELECT COUNT(*) FROM Ensemble WHERE NumSlides IS NULL AND NumDrc IS NULL") == 1);

  ok &= check("deep scan again", ensDb.insert_or_update_entry(entry, EnsembleListDB::EDbDataType::UpdateSL4DeepScanData));
  ok &= check("delete file entry", ensDb.delete_entry(fId));
  ok &= check("details deleted with the entry", count_rows(db, "SELECT COUNT(*) FROM ServiceDetails") == 0);

  return ok;
}

// many files are added within one transaction
bool test_transaction(const QString& iDbFileName)
{
  bool ok = true;
  DabDatabase dabDb(iDbFileName);
  ok &= check("transaction: open database", dabDb.open_db() == DabDatabase::EOpenResult::Ok);

  EnsembleListDB ensDb(dabDb);
  ensDb.set_data_mode(EnsembleListDB::EDataMode::Files);

  const auto insert = [&ensDb](const QString& iFId) { return ensDb.insert_or_update_entry(make_entry(iFId), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData); };

  ok &= check("transaction: begin", ensDb.begin_transaction());
  ok &= check("transaction: no second begin", !ensDb.begin_transaction());
  ok &= check("transaction: insert 1", insert("00000001"));
  ok &= check("transaction: insert 2", insert("00000002"));
  ok &= check("transaction: own entry found before commit", ensDb.is_entry_existing("00000001")); // needed to detect duplicates
  ok &= check("transaction: commit", ensDb.commit_transaction());
  ok &= check("transaction: no commit without begin", !ensDb.commit_transaction());
  ok &= check("transaction: insert 3 without transaction", insert("00000003"));
  ok &= check("transaction: entries stored", is_counts(ensDb.get_entry_counts(), 3, 3, 0, 0));

  return ok;
}

bool test_delete_db_file(const QString& iDbFileName)
{
  bool ok = true;

  {
    DabDatabase dabDb(iDbFileName);
    ok &= check("open delete-file database", dabDb.open_db() == DabDatabase::EOpenResult::Ok);

    {
      EnsembleListDB ensDb(dabDb);
      ServiceDB srvDb(dabDb);
      ensDb.set_data_mode(EnsembleListDB::EDataMode::Device);
      srvDb.set_data_mode(ServiceDB::EDataMode::DevicePlayer);
      ok &= check("delete-file insert 5C", ensDb.insert_or_update_entry(make_entry("5C"), EnsembleListDB::EDbDataType::InsertKeyAndS0WsData));
      ok &= check("delete-file add service 5C", srvDb.add_entry("5C", "Radio A", 0x1101));
      srvDb.set_favorite("5C", 0x1101, true);
      ok &= check("delete-file scan 5C", set_eid(ensDb, "5C", "10c1"));
      ok &= check("delete-file set note 5C", ensDb.set_note(ensDb.get_user_data_key("5C"), "note"));
    }

    ok &= check("database file exists", QFile::exists(iDbFileName));
    ok &= check("delete database file", dabDb.delete_db_file());
    ok &= check("database file deleted", !QFile::exists(iDbFileName));
  }

  // the next start creates an empty database anew
  DabDatabase dabDb(iDbFileName);
  ok &= check("reopen deleted database", dabDb.open_db() == DabDatabase::EOpenResult::Ok);
  ok &= check("no ensembles after delete", count_rows(dabDb.get_db(), "SELECT COUNT(*) FROM Ensemble") == 0);
  ok &= check("no favorites after delete", count_rows(dabDb.get_db(), "SELECT COUNT(*) FROM Favorite") == 0);
  ok &= check("no user data after delete", count_rows(dabDb.get_db(), "SELECT COUNT(*) FROM EnsembleUserData") == 0);
  ok &= check("schema version after delete", count_rows(dabDb.get_db(), "PRAGMA user_version") == DabDatabase::cSchemaVersion);

  return ok;
}
} // namespace

int main(int argc, char** argv)
{
  QApplication app(argc, argv); // QSqlQueryModel and the database driver need an application object

  const QTemporaryDir tempDir;
  if (!tempDir.isValid())
  {
    std::fprintf(stderr, "list_database_test FAILED: no temporary directory\n");
    return 1;
  }

  bool ok = true;
  ok &= test_relations_and_favorites(tempDir.filePath("relations.db"));
  ok &= test_open_handling(tempDir.path());
  ok &= test_ensemble_user_data(tempDir.filePath("userdata.db"));
  ok &= test_ensemble_entry_counts(tempDir.filePath("entrycounts.db"));
  ok &= test_migration_v1(tempDir.filePath("migration.db"));
  ok &= test_migration_v2(tempDir.filePath("migration_v2.db"));
  ok &= test_record_start(tempDir.filePath("recordstart.db"));
  ok &= test_migration_v4(tempDir.filePath("migration_v4.db"));
  ok &= test_deep_scan(tempDir.filePath("migration_v3.db"));
  ok &= test_transaction(tempDir.filePath("transaction.db"));
  ok &= test_delete_db_file(tempDir.filePath("deletefile.db"));

  if (!ok)
  {
    std::fprintf(stderr, "list_database_test FAILED\n");
    return 1;
  }

  std::printf("list_database_test passed\n");
  return 0;
}
