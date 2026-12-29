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

#include "dab_constants.h"
#include "mot_spi_object.h"
#include "spi_decoder.h"
#include <QObject>
#include <QPixmap>
#include <QTimer>
#include <map>
#include <optional>
#include <set>
#include <vector>

// Collects the SPI (EPG) data of the current ensemble: the service information and the programme schedules.
// The objects are received via EPG services running in the background (ETSI TS 102 371).
class EpgManager : public QObject
{
  Q_OBJECT

public:
  struct SService
  {
    Spi::SNames names;
    QString shortDescription;
    QString longDescription;
    std::vector<Spi::SMultimedia> multimedia;
    std::vector<QString> genres;
    u8 ecc = 0; // ECC of the bearer, 0 if not given
  };

  enum class EData
  {
    Current, // programmes which are not outdated
    Outdated // programmes ended longer ago (e.g. of an old recording), kept to be able to show them if no current ones are available
  };

  struct SLogoName // information contained in the ContentName of a logo, e.g. "d210_Dlf_128x128.png" or "d3a5-42e3952cf0fda3eb54ce23b6.png"
  {
    u32 SId = 0; // 0 if the name does not start with a SId
    u16 width = 0; // 0 if not given
    u16 height = 0;
  };

  explicit EpgManager(QObject* ipParent = nullptr);
  ~EpgManager() override = default;

  void clear(); // called on channel change
  void handle_spi_object(const SMotSpiObject& iObject);
  void set_service_list(const std::vector<SServiceId>& iServiceList); // service labels of the ensemble (from FIC)
  void set_current_time(const QDateTime& iUtc, i32 iLtoMinutes);      // time and local time offset of the ensemble (from FIC)

  [[nodiscard]] bool has_data() const { return !mProgrammes.empty(); }
  [[nodiscard]] bool has_outdated_data_only() const { return mProgrammes.empty() && !mOutdatedProgrammes.empty(); }
  [[nodiscard]] bool has_service_information() const { return !mServices.empty(); }
  [[nodiscard]] bool has_logos() const { return !mLogos.empty(); }
  [[nodiscard]] std::vector<u32> get_service_ids(EData iData = EData::Current) const; // services with programme data, sorted by label
  [[nodiscard]] std::vector<u32> get_selectable_service_ids(EData iData = EData::Current) const; // audio services of the service list and services with programme data, sorted by label
  [[nodiscard]] bool has_programmes(u32 iSId, EData iData = EData::Current) const;
  [[nodiscard]] QString get_service_label(u32 iSId) const;
  [[nodiscard]] const SService* get_service(u32 iSId) const;
  [[nodiscard]] std::vector<Spi::SProgramme> get_programmes(u32 iSId, EData iData = EData::Current) const; // sorted by start time
  [[nodiscard]] std::optional<Spi::SProgramme> get_current_programme(u32 iSId) const; // the programme running at the current time
  [[nodiscard]] usize get_num_programmes() const; // of all services, including the outdated ones
  [[nodiscard]] QPixmap get_logo(u32 iSId, i32 iPreferredSize) const;
  [[nodiscard]] std::map<u32, u8> get_logo_services() const; // SId -> ECC (0 if not known) of all services a logo could be received for, also of other ensembles
  [[nodiscard]] static SLogoName parse_logo_name(const QString& iContentName);
  [[nodiscard]] static std::optional<QByteArray> decompress_gzip(const QByteArray& iData); // empty if the data are invalid or too large
  [[nodiscard]] QDateTime get_current_time() const; // UTC, of the ensemble if known, else of the system
  [[nodiscard]] i32 get_lto_minutes() const; // local time offset of the ensemble if known, else of the system

signals:
  void signal_epg_changed();             // coalesced, so not each received object triggers an update
  void signal_epg_available(bool oAvailable); // current or (only) outdated programmes are available

private:
  static constexpr i32 cChangeNotifyDelayMs = 500;
  static constexpr i32 cKeepPastProgrammesSec = 6 * 3600; // keep programmes this long after their end
  static constexpr usize cMaxLogos = 512; // the SPI data can contain the logos of the services of several ensembles
  static constexpr i64 cMaxDecompressedSize = 16 * 1024 * 1024; // limit of a decompressed SPI object

  SpiDecoder mDecoder;
  std::map<u32, SService> mServices;                              // SId -> service information
  using TProgrammeMap = std::map<u32, std::map<qint64, Spi::SProgramme>>; // SId -> (start time in s since epoch -> programme)
  static constexpr usize cMaxOutdatedProgrammes = 10'000;

  TProgrammeMap mProgrammes;
  TProgrammeMap mOutdatedProgrammes; // the pruned programmes
  usize mNumOutdatedProgrammes = 0;
  std::map<QString, QByteArray> mLogos;                           // MOT ContentName -> picture data
  std::map<u32, QString> mServiceLabels;                          // SId -> service label from FIC
  std::set<u32> mAudioSIds;                                       // audio services of the service list
  QDateTime mCurrentTimeUtc;
  i32 mLtoMinutes = 0;
  bool mHasEnsembleTime = false;
  QTimer mChangeTimer;

  void _handle_service_information(const Spi::SServiceInformation& iSI);
  void _handle_schedule(const Spi::SSchedule& iSchedule, const SMotSpiObject& iObject, bool iIsAdvanced);
  void _merge_advanced_programme(std::map<qint64, Spi::SProgramme>& ioProgrammes, const Spi::SProgramme& iProgramme) const;
  static void _fill_missing_fields(Spi::SProgramme& ioProgramme, const Spi::SProgramme& iOther);
  void _handle_logo(const SMotSpiObject& iObject);
  void _prune_old_programmes();
  void _store_outdated_programme(u32 iSId, qint64 iStart, Spi::SProgramme&& iProgramme);
  void _notify_change();
  void _sort_by_label(std::vector<u32>& ioSIds) const;
  u32 _get_SId_from_name(const QString& iName) const;
  const QByteArray* _find_logo_data(const QString& iUrl) const;
  const QByteArray* _find_logo_data_by_name(u32 iSId, i32 iPreferredSize) const;
  static i32 _get_logo_score(u16 iWidth, u16 iHeight, i32 iPreferredSize);
};
