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
#include <QtSql/QSqlDatabase>
#include <QDir>
#include <optional>
#include <vector>

#include "glob_enums.h"

class DabDatabase;
class QSqlQuery;
class QTableView;
class QAbstractItemModel;

class EnsembleListDB : public QObject
{
  Q_OBJECT
public:
  explicit EnsembleListDB(const DabDatabase& iDabDatabase);
  ~EnsembleListDB() override = default;

  enum class EDataMode
  {
    Invalid,
    Device,
    Files
  };

  enum class EDbDataType
  {
    InsertKeyAndS0WsData, // this is for the primary setup, loads FId or Ch only, deletes all other entries
    UpdateSL1Failed,      // data scanned but contains invalid data
    UpdateSL2FibData,
    UpdateSL3MedRunData,
    UpdateSL4DeepScanData,
    UpdateLastPlayedSId
  };

  static constexpr i32 CI_Fav   = 0; // column index of the favorite state (both modes)
  static constexpr i32 CI_FId   = 2; // column index of FId in file mode
  static constexpr i32 CI_CH    = 1; // column index of channel name in device mode
  static constexpr i32 CI_FSL   = 4; // column index of scan level in file mode
  static constexpr i32 CI_CSL   = 2; // column index of scan level in device mode
  static constexpr i32 CI_FNote = 7; // column index of the user note in file mode
  static constexpr i32 CI_CNote = 4; // column index of the user note in device mode
  static constexpr i32 CI_FItu  = 9; // column index of the ITU code in file mode
  static constexpr i32 CI_CItu  = 6; // column index of the ITU code in device mode
  static constexpr i32 CI_FFreq = 19; // column index of the nominal frequency in file mode (shown as channel name)
  static constexpr i32 CI_FPath = 32; // column index of the file path in file mode (last column)

  struct SDataFilter
  {
    bool showNotScannedEntries = true;
    bool showScannedEntries = true;
    bool showNoSignalEntries = true;
    bool operator!=(const SDataFilter& data_filter) const
    {
      return showNotScannedEntries != data_filter.showNotScannedEntries ||
             showScannedEntries    != data_filter.showScannedEntries ||
             showNoSignalEntries   != data_filter.showNoSignalEntries;
    }
  };

  // details of a service, collected with a deep scan
  struct SServiceDetails
  {
    u32 SId = 0;
    QString label;
    bool isAudio = false;
    bool isDabPlus = false;
    i32 bitRate = 0;
    QString errorProtection;
    std::optional<i32> programType;
    std::optional<i32> language;
    i32 numSlides = 0;
  };

  struct SDbEntryData
  {
    struct
    {
      QString fIdOrCh; // for file and device based scan
    } key;

    struct
    {
      QString get_path() const { return (fileName.isEmpty() ? "" : QDir(filePath).filePath(fileName)); }
      u32 get_sid_played() const { return sIdPlayed.toUInt(nullptr, 16); } // is null if not given
      void set_sid_played(const u32 iSId) { sIdPlayed = QString("%1").arg(iSId, 4, 16, QChar('0')); } // store as hex string

      // valid for file scan only
      QString filePath;
      QString fileName;
      i32 scanLevel;
      i32 fileLengthMB;
      QString sIdPlayed;
    } S0Ws; // stage 0 working set

    struct
    {
      QString errorProtection;
      QString dscTyAppTy;
      QString audioDataRates;
      i32 numDab;     // number of DAB audio services
      i32 numDabPlus; // number of DAB+ audio services
    } S1Fib;

    struct
    {
      QString ensembleName;
      QString ensembleId;
      QString ituCountry;
      QString dateUtc;
      QString recStart;  // start date and time of the recording (UTC), empty if not known (only file mode)
      QString recLength; // play time of the recording (hh:mm:ss), empty if not known (only file mode)
      f64 snr;
      f64 mer;
      f64 basebandOffset;
      i32 nomFreqkHz;
    } S2MedRun;

    struct
    {
      i32 numSlides;     // different slides of all services
      i32 numLogos;      // services with a logo
      i32 numProgrammes; // EPG programmes of all services
      i32 numJournaline; // services with Journaline
      i32 numDlPlus;     // services with DL Plus
      i32 numDrc;        // services with DRC data
      std::optional<i32> numTransmitters; // empty if no TII is available (ETI)
      QString transmitter; // name of the strongest transmitter
      std::optional<f64> ficErrorRate;   // in percent
      std::optional<f64> audioErrorRate; // in percent, of all services
      std::vector<SServiceDetails> services;
    } S4DeepScan;
  };

  // key of the user data of an entry: in device mode channel + EId of the received ensemble (so the data does not
  // appear at another ensemble on the same channel), in file mode FId only (eId is empty)
  struct SUserDataKey
  {
    QString fIdOrCh; // empty if no user data can be assigned (no entry or EId not known yet in device mode)
    QString eId;

    [[nodiscard]] bool is_valid() const { return !fIdOrCh.isEmpty(); }
    bool operator==(const SUserDataKey&) const = default;
  };

  // user data of an entry, stored in an own table which is kept with deleting entries
  struct SUserData
  {
    bool isFav = false;
    QString note;
  };

  // number of entries of the current data mode (independent of the data filter)
  struct SEntryCounts
  {
    i32 total = 0;
    i32 notScanned = 0;
    i32 noSignal = 0;
    i32 valid = 0;
  };

  void set_data_mode(EDataMode iDataMode);
  EDataMode get_data_mode() const { return mDataMode; }
  void delete_table(); // deletes all entries of the current data mode (and their services)
  [[nodiscard]] bool is_table_existing(EDataMode iDataMode) const;
  bool insert_or_update_entry(const SDbEntryData& iEntryData, EDbDataType iDataType) const;
  bool begin_transaction() const; // all following changes are written at once with commit_transaction(), which is much faster with many entries
  bool commit_transaction() const; // all changes since begin_transaction() are discarded if this fails
  bool delete_entry(const QString& iFIdOrCh) const;
  bool delete_invalid_entries() const;
  [[nodiscard]] i32 get_nr_unscanned_entries() const; // get number of entries with EId not given yet
  [[nodiscard]] SEntryCounts get_entry_counts() const;
  [[nodiscard]] SDbEntryData get_entry(const QString& iFIdOrCh) const;
  bool is_entry_existing(const QString& iFIdOrCh) const;
  void set_data_filter(const SDataFilter& iDataFilter);
  QAbstractItemModel* create_model();
  [[nodiscard]] std::vector<SServiceDetails> get_service_details(const QString& iFIdOrCh) const; // empty if no deep scan was done
  [[nodiscard]] QString get_full_path(const QString& iFId) const;
  [[nodiscard]] SUserDataKey get_user_data_key(const QString& iFIdOrCh) const; // invalid key if no user data can be assigned
  [[nodiscard]] SUserData get_user_data(const SUserDataKey& iKey) const;
  bool set_favorite(const SUserDataKey& iKey, bool iIsFav) const;
  bool set_note(const SUserDataKey& iKey, const QString& iNote) const;

private:
  mutable QSqlDatabase mDB; // mutable for the transactions
  EDataMode mDataMode = EDataMode::Invalid;
  SDataFilter mDataFilter{};

  [[nodiscard]] i32 _cur_mode() const;
  bool _store_deep_scan_data(const SDbEntryData& iEntryData) const;
  bool _delete_service_details(const QString& iFIdOrCh) const;
  bool _exec(QSqlQuery& ioQuery, const char* iWhat) const;
  bool _delete_empty_user_data(const SUserDataKey& iKey) const;
  bool _take_over_user_data_without_eid(const QString& iCh, const QString& iEId) const;
};
