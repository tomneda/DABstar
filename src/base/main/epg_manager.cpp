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
#include "epg_manager.h"
#include "mot_content_types.h"
#include "qt_compat.h"
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QTimeZone>
#include <algorithm>
#include <array>
#include <limits>
#include <ranges>
#include <zlib.h>

Q_LOGGING_CATEGORY(sLogEpgManager, "EpgManager", QtInfoMsg)

namespace
{
constexpr u8 cProfileIdBasic = 0x01; // ETSI TS 102 371, table 13

QString last_path_element(const QString& iPath)
{
  return iPath.section('/', -1).toLower();
}
}

EpgManager::EpgManager(QObject* const ipParent)
  : QObject(ipParent)
{
  mChangeTimer.setSingleShot(true);
  mChangeTimer.setInterval(cChangeNotifyDelayMs);
  connect(&mChangeTimer, &QTimer::timeout, this, [this]()
  {
    emit signal_epg_changed();
    emit signal_epg_available(has_data() || has_outdated_data_only());
  });
}

void EpgManager::clear()
{
  mServices.clear();
  mProgrammes.clear();
  mOutdatedProgrammes.clear();
  mNumOutdatedProgrammes = 0;
  mLogos.clear();
  mServiceLabels.clear();
  mAudioSIds.clear();
  mCurrentTimeUtc = QDateTime();
  mLtoMinutes = 0;
  mHasEnsembleTime = false;
  mChangeTimer.stop();
  emit signal_epg_changed();
  emit signal_epg_available(false);
}

void EpgManager::set_service_list(const std::vector<SServiceId>& iServiceList)
{
  std::map<u32, QString> labels;
  std::set<u32> audioSIds;
  for (const auto& sl : iServiceList)
  {
    labels[sl.SId] = sl.serviceLabel.trimmed();
    if (sl.isAudioChannel)
    {
      audioSIds.insert(sl.SId);
    }
  }

  if (labels != mServiceLabels || audioSIds != mAudioSIds)
  {
    mServiceLabels = std::move(labels);
    mAudioSIds = std::move(audioSIds);
    _notify_change();
  }
}

void EpgManager::set_current_time(const QDateTime& iUtc, const i32 iLtoMinutes)
{
  if (!iUtc.isValid())
  {
    return;
  }

  mCurrentTimeUtc = iUtc;
  mLtoMinutes = iLtoMinutes;
  mHasEnsembleTime = true;
}

QDateTime EpgManager::get_current_time() const
{
  return (mHasEnsembleTime ? mCurrentTimeUtc : QDateTime::currentDateTimeUtc());
}

i32 EpgManager::get_lto_minutes() const
{
  return (mHasEnsembleTime ? mLtoMinutes : QDateTime::currentDateTime().offsetFromUtc() / 60);
}

void EpgManager::handle_spi_object(const SMotSpiObject& iObject)
{
  if (iObject.isEncrypted)
  {
    qCDebug(sLogEpgManager) << "Encrypted SPI object" << iObject.contentName << "ignored";
    return;
  }

  const MOTContentBaseType baseType = getContentBaseType(static_cast<MOTContentType>(iObject.contentType));

  if (baseType == MOTBaseTypeImage)
  {
    _handle_logo(iObject);
    return;
  }

  if (baseType != MOTBaseTypeApplication)
  {
    qCDebug(sLogEpgManager) << "SPI object" << iObject.contentName << "with content type" << Qt::hex << iObject.contentType << "ignored";
    return;
  }

  // the objects can be GZIP compressed (MOT parameter CompressionType, ETSI TS 102 371, 6.4.4)
  QByteArray body = iObject.body;

  if (iObject.isCompressed)
  {
    std::optional<QByteArray> decompressed = decompress_gzip(iObject.body);

    if (!decompressed.has_value())
    {
      qCWarning(sLogEpgManager) << "Could not decompress SPI object" << iObject.contentName << "with" << iObject.body.size() << "bytes";
      return;
    }

    body = std::move(*decompressed);
  }

  const bool isAdvanced = !iObject.profileSubset.isEmpty() && !iObject.profileSubset.contains((char)cProfileIdBasic);
  const std::span<const u8> data(reinterpret_cast<const u8*>(body.constData()), (usize)body.size());
  Spi::SResult result;

  if (!mDecoder.decode(data, result))
  {
    qCWarning(sLogEpgManager) << "Could not decode SPI object" << iObject.contentName << "with" << body.size() << "bytes";
    return;
  }

  switch (result.type)
  {
  case Spi::EObjectType::ServiceInformation:
    _handle_service_information(result.serviceInformation);
    break;
  case Spi::EObjectType::Epg:
    for (const auto& schedule : result.schedules)
    {
      _handle_schedule(schedule, iObject, isAdvanced);
    }
    break;
  case Spi::EObjectType::Unknown:
    break;
  }

  _prune_old_programmes();
  _notify_change();
}

void EpgManager::_handle_service_information(const Spi::SServiceInformation& iSI)
{
  for (const auto& service : iSI.services)
  {
    for (const auto& bearer : service.bearers)
    {
      SService& s = mServices[bearer.SId];
      s.names = service.names;
      s.shortDescription = service.shortDescription;
      s.longDescription = service.longDescription;
      s.multimedia = service.multimedia;
      s.genres = service.genres;
      if (bearer.hasEnsemble)
      {
        s.ecc = bearer.ECC;
      }
    }
  }

  qCDebug(sLogEpgManager) << "Service information with" << iSI.services.size() << "services received";
}

void EpgManager::_handle_schedule(const Spi::SSchedule& iSchedule, const SMotSpiObject& iObject, const bool iIsAdvanced)
{
  // Find the service the schedule belongs to. Prefer the serviceScope, then the MOT parameter ScopeID (bearerURI for PI),
  // then the bearers of each programme and at last the content name (older encoders named the objects with the SId).
  u32 scheduleSId = 0;

  if (!iSchedule.serviceScopes.empty())
  {
    scheduleSId = iSchedule.serviceScopes.front().SId;
  }
  else if (Spi::SBearer bearer; !iObject.scopeId.isEmpty()
           && SpiDecoder::decode_bearer(std::span(reinterpret_cast<const u8*>(iObject.scopeId.constData()), (usize)iObject.scopeId.size()), bearer))
  {
    scheduleSId = bearer.SId;
  }

  std::map<u32, std::vector<const Spi::SProgramme*>> programmesOfSId;
  i32 numDropped = 0;

  for (const auto& programme : iSchedule.programmes)
  {
    if (!iIsAdvanced && !programme.startTime.isValid())
    {
      ++numDropped;
      continue;
    }

    if (scheduleSId != 0)
    {
      programmesOfSId[scheduleSId].push_back(&programme);
    }
    else if (!programme.bearers.empty())
    {
      for (const auto& bearer : programme.bearers)
      {
        programmesOfSId[bearer.SId].push_back(&programme);
      }
    }
    else if (const u32 SId = _get_SId_from_name(iObject.contentName);
             SId != 0)
    {
      programmesOfSId[SId].push_back(&programme);
    }
    else
    {
      ++numDropped;
    }
  }

  if (numDropped > 0)
  {
    qCDebug(sLogEpgManager) << numDropped << "programmes without time or service of object" << iObject.contentName << "dropped";
  }

  for (const auto& [SId, programmes] : programmesOfSId)
  {
    auto& programmeMap = mProgrammes[SId];

    if (iIsAdvanced)
    {
      for (const auto* const pProgramme : programmes)
      {
        _merge_advanced_programme(programmeMap, *pProgramme);
      }
      continue;
    }

    // a "Basic" programme information object replaces all programmes within its scope
    QDateTime scopeStart = iSchedule.scopeStart;
    QDateTime scopeStop = iSchedule.scopeStop;
    i32 lto = 0;

    if (!scopeStart.isValid() && !iObject.scopeStart.isEmpty())
    {
      SpiDecoder::decode_time_point(std::span(reinterpret_cast<const u8*>(iObject.scopeStart.constData()), (usize)iObject.scopeStart.size()), scopeStart, lto);
    }
    if (!scopeStop.isValid() && !iObject.scopeEnd.isEmpty())
    {
      SpiDecoder::decode_time_point(std::span(reinterpret_cast<const u8*>(iObject.scopeEnd.constData()), (usize)iObject.scopeEnd.size()), scopeStop, lto);
    }

    qint64 eraseFrom = std::numeric_limits<qint64>::max();
    qint64 eraseTo = std::numeric_limits<qint64>::min();
    for (const auto* const pProgramme : programmes)
    {
      eraseFrom = std::min(eraseFrom, pProgramme->startTime.toSecsSinceEpoch());
      eraseTo = std::max(eraseTo, pProgramme->startTime.toSecsSinceEpoch() + 1);
    }
    if (scopeStart.isValid())
    {
      eraseFrom = std::min(eraseFrom, scopeStart.toSecsSinceEpoch());
    }
    if (scopeStop.isValid())
    {
      eraseTo = std::max(eraseTo, scopeStop.toSecsSinceEpoch());
    }

    // keep the replaced programmes to be able to take over data of "Advanced" objects which could have been received before
    std::map<qint64, Spi::SProgramme> replaced;
    for (auto it = programmeMap.lower_bound(eraseFrom); it != programmeMap.end() && it->first < eraseTo;)
    {
      replaced.insert(programmeMap.extract(it++));
    }

    for (const auto* const pProgramme : programmes)
    {
      auto& entry = programmeMap[pProgramme->startTime.toSecsSinceEpoch()];
      entry = *pProgramme;

      for (const auto& old : replaced | std::views::values)
      {
        if (old.shortId != 0 && old.shortId == entry.shortId)
        {
          _fill_missing_fields(entry, old);
          break;
        }
      }
    }

    qCDebug(sLogEpgManager) << "Schedule with" << programmes.size() << "programmes for SId" << Qt::hex << SId << "received";
  }
}

void EpgManager::_merge_advanced_programme(std::map<qint64, Spi::SProgramme>& ioProgrammes, const Spi::SProgramme& iProgramme) const
{
  // ETSI TS 102 371, 5.4.2: "Basic" and "Advanced" programmes are merged by the shortId
  for (auto& p : ioProgrammes | std::views::values)
  {
    if ((iProgramme.shortId != 0 && p.shortId == iProgramme.shortId) || (iProgramme.shortId == 0 && !iProgramme.crid.isEmpty() && p.crid == iProgramme.crid))
    {
      _fill_missing_fields(p, iProgramme);
      return;
    }
  }
}

void EpgManager::_fill_missing_fields(Spi::SProgramme& ioProgramme, const Spi::SProgramme& iOther)
{
  if (ioProgramme.crid.isEmpty())             { ioProgramme.crid = iOther.crid; }
  if (ioProgramme.names.shortName.isEmpty())  { ioProgramme.names.shortName = iOther.names.shortName; }
  if (ioProgramme.names.mediumName.isEmpty()) { ioProgramme.names.mediumName = iOther.names.mediumName; }
  if (ioProgramme.names.longName.isEmpty())   { ioProgramme.names.longName = iOther.names.longName; }
  if (ioProgramme.shortDescription.isEmpty()) { ioProgramme.shortDescription = iOther.shortDescription; }
  if (ioProgramme.longDescription.isEmpty())  { ioProgramme.longDescription = iOther.longDescription; }
  if (ioProgramme.genres.empty())             { ioProgramme.genres = iOther.genres; }
  if (ioProgramme.multimedia.empty())         { ioProgramme.multimedia = iOther.multimedia; }
  if (ioProgramme.durationSec < 0)            { ioProgramme.durationSec = iOther.durationSec; }
}

void EpgManager::_handle_logo(const SMotSpiObject& iObject)
{
  if (iObject.contentName.isEmpty() || iObject.body.isEmpty())
  {
    return;
  }

  if (mLogos.size() >= cMaxLogos && !mLogos.contains(iObject.contentName))
  {
    return;
  }

  mLogos[iObject.contentName] = iObject.body;
  _notify_change();
}

void EpgManager::_prune_old_programmes()
{
  if (!mHasEnsembleTime) // with a recorded file the system time could be far away from the time of the programmes
  {
    return;
  }

  const qint64 limit = mCurrentTimeUtc.toSecsSinceEpoch() - cKeepPastProgrammesSec;

  for (auto itSId = mProgrammes.begin(); itSId != mProgrammes.end();)
  {
    auto& programmeMap = itSId->second;

    for (auto it = programmeMap.begin(); it != programmeMap.end();)
    {
      const qint64 stop = it->first + std::max(it->second.durationSec, 0);
      if (stop < limit)
      {
        auto node = programmeMap.extract(it++);
        _store_outdated_programme(itSId->first, node.key(), std::move(node.mapped()));
      }
      else
      {
        break; // sorted by start time
      }
    }

    itSId = (programmeMap.empty() ? mProgrammes.erase(itSId) : std::next(itSId));
  }
}

void EpgManager::_store_outdated_programme(const u32 iSId, const qint64 iStart, Spi::SProgramme&& iProgramme)
{
  auto& programmeMap = mOutdatedProgrammes[iSId];

  if (const auto it = programmeMap.find(iStart); it != programmeMap.end())
  {
    it->second = std::move(iProgramme); // received again (the objects are repeated in the carousel)
    return;
  }

  if (mNumOutdatedProgrammes >= cMaxOutdatedProgrammes)
  {
    if (programmeMap.empty())
    {
      mOutdatedProgrammes.erase(iSId);
    }
    return;
  }

  programmeMap.emplace(iStart, std::move(iProgramme));
  ++mNumOutdatedProgrammes;
}

void EpgManager::_notify_change()
{
  if (!mChangeTimer.isActive())
  {
    mChangeTimer.start();
  }
}

u32 EpgManager::_get_SId_from_name(const QString& iName) const
{
  for (const auto& SId : mServiceLabels | std::views::keys)
  {
    if (iName.contains(QString::number(SId, 16), Qt::CaseInsensitive))
    {
      return SId;
    }
  }
  return 0;
}

std::vector<u32> EpgManager::get_service_ids(const EData iData) const
{
  const TProgrammeMap& programmeMap = (iData == EData::Outdated ? mOutdatedProgrammes : mProgrammes);
  std::vector<u32> SIds;
  SIds.reserve(programmeMap.size());
  for (const auto& SId : programmeMap | std::views::keys)
  {
    SIds.push_back(SId);
  }

  _sort_by_label(SIds);
  return SIds;
}

std::vector<u32> EpgManager::get_selectable_service_ids(const EData iData) const
{
  const TProgrammeMap& programmeMap = (iData == EData::Outdated ? mOutdatedProgrammes : mProgrammes);
  std::set<u32> SIdSet = mAudioSIds;
  for (const auto& SId : programmeMap | std::views::keys)
  {
    SIdSet.insert(SId);
  }

  std::vector<u32> SIds(SIdSet.cbegin(), SIdSet.cend());
  _sort_by_label(SIds);
  return SIds;
}

bool EpgManager::has_programmes(const u32 iSId, const EData iData) const
{
  const TProgrammeMap& programmeMap = (iData == EData::Outdated ? mOutdatedProgrammes : mProgrammes);
  const auto it = programmeMap.find(iSId);
  return it != programmeMap.end() && !it->second.empty();
}

void EpgManager::_sort_by_label(std::vector<u32>& ioSIds) const
{
  std::ranges::sort(ioSIds, [this](const u32 iA, const u32 iB)
  {
    return get_service_label(iA).compare(get_service_label(iB), Qt::CaseInsensitive) < 0;
  });
}

std::optional<QByteArray> EpgManager::decompress_gzip(const QByteArray& iData)
{
  z_stream stream{};

  if (inflateInit2(&stream, 15 + 32) != Z_OK) // 15: max. window size, +32: detect the GZIP (or zlib) header automatically
  {
    return std::nullopt;
  }

  stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(iData.constData()));
  stream.avail_in = (uInt)iData.size();

  QByteArray output;
  std::array<char, 16 * 1024> buffer{};
  i32 ret = Z_OK;

  while (ret != Z_STREAM_END)
  {
    stream.next_out = reinterpret_cast<Bytef*>(buffer.data());
    stream.avail_out = (uInt)buffer.size();
    ret = inflate(&stream, Z_NO_FLUSH);

    if ((ret != Z_OK && ret != Z_STREAM_END) || output.size() + (i64)(buffer.size() - stream.avail_out) > cMaxDecompressedSize)
    {
      inflateEnd(&stream);
      return std::nullopt; // e.g. invalid or truncated data (Z_BUF_ERROR if no input is left)
    }

    output.append(buffer.data(), (qsizetype)(buffer.size() - stream.avail_out));
  }

  inflateEnd(&stream);
  return output;
}

QString EpgManager::get_service_label(const u32 iSId) const
{
  if (const auto it = mServiceLabels.find(iSId); it != mServiceLabels.end() && !it->second.isEmpty())
  {
    return it->second;
  }

  if (const auto it = mServices.find(iSId); it != mServices.end())
  {
    if (const QString name = it->second.names.best(); !name.isEmpty())
    {
      return name;
    }
  }

  return QString("SId %1").arg(iSId, 0, 16).toUpper();
}

const EpgManager::SService* EpgManager::get_service(const u32 iSId) const
{
  const auto it = mServices.find(iSId);
  return (it != mServices.end() ? &it->second : nullptr);
}

std::vector<Spi::SProgramme> EpgManager::get_programmes(const u32 iSId, const EData iData) const
{
  const TProgrammeMap& programmeMap = (iData == EData::Outdated ? mOutdatedProgrammes : mProgrammes);
  std::vector<Spi::SProgramme> programmes;

  if (const auto it = programmeMap.find(iSId); it != programmeMap.end())
  {
    programmes.reserve(it->second.size());
    for (const auto& programme : it->second | std::views::values)
    {
      programmes.push_back(programme);
    }
  }
  return programmes;
}

std::optional<Spi::SProgramme> EpgManager::get_current_programme(const u32 iSId) const
{
  const auto itSId = mProgrammes.find(iSId);
  if (itSId == mProgrammes.end() || itSId->second.empty())
  {
    return std::nullopt;
  }

  const auto& programmeMap = itSId->second; // start time -> programme
  const qint64 now = get_current_time().toSecsSinceEpoch();
  auto it = programmeMap.upper_bound(now);  // first programme starting after now

  if (it == programmeMap.begin())
  {
    return std::nullopt; // all programmes start in the future
  }

  const auto itNext = it;
  --it; // the last programme started before or at now
  const Spi::SProgramme& programme = it->second;

  // without a duration the programme runs until the next one starts
  const qint64 end = (programme.durationSec > 0 ? it->first + programme.durationSec
                                                : (itNext != programmeMap.end() ? itNext->first : std::numeric_limits<qint64>::max()));
  if (now >= end)
  {
    return std::nullopt;
  }
  return programme;
}

const QByteArray* EpgManager::_find_logo_data(const QString& iUrl) const
{
  if (iUrl.isEmpty())
  {
    return nullptr;
  }

  if (const auto it = mLogos.find(iUrl); it != mLogos.end())
  {
    return &it->second;
  }

  const QString fileName = last_path_element(iUrl);
  for (const auto& [name, data] : mLogos)
  {
    if (last_path_element(name) == fileName)
    {
      return &data;
    }
  }
  return nullptr;
}

EpgManager::SLogoName EpgManager::parse_logo_name(const QString& iContentName)
{
  // the SId (4 or 8 hex digits) is followed by '_' or '-', an optional size "WxH" stands at the end of the name
  static const QRegularExpression reSId(QSL("^([0-9a-fA-F]{4}|[0-9a-fA-F]{8})[_-]"));
  static const QRegularExpression reSize(QSL("_(\\d{1,4})x(\\d{1,4})(\\.[^.]*)?$"));

  SLogoName logoName;
  const QString name = iContentName.section('/', -1);

  if (const QRegularExpressionMatch m = reSId.match(name); m.hasMatch())
  {
    logoName.SId = m.captured(1).toUInt(nullptr, 16);
  }
  if (const QRegularExpressionMatch m = reSize.match(name); m.hasMatch())
  {
    logoName.width = (u16)m.captured(1).toUInt();
    logoName.height = (u16)m.captured(2).toUInt();
  }
  return logoName;
}

i32 EpgManager::_get_logo_score(const u16 iWidth, const u16 iHeight, const i32 iPreferredSize)
{
  // the size nearest to the preferred one is the best (lowest score), square logos are preferred
  const i32 size = std::max<i32>(iWidth, iHeight);
  i32 score = (size > 0 ? std::abs(size - iPreferredSize) : 10000);
  if (iWidth != iHeight)
  {
    score += 1000;
  }
  return score;
}

// Fallback if the service information gives no logo for the service (e.g. it was not received): many broadcasters
// name the logos with the SId at the beginning.
const QByteArray* EpgManager::_find_logo_data_by_name(const u32 iSId, const i32 iPreferredSize) const
{
  const QByteArray* pBest = nullptr;
  i32 bestScore = std::numeric_limits<i32>::max();

  for (const auto& [name, data] : mLogos)
  {
    const SLogoName logoName = parse_logo_name(name);
    if (logoName.SId != iSId)
    {
      continue;
    }

    if (const i32 score = _get_logo_score(logoName.width, logoName.height, iPreferredSize); score < bestScore)
    {
      bestScore = score;
      pBest = &data;
    }
  }
  return pBest;
}

// The SPI data can also contain the services and logos of other ensembles (e.g. of a regional multiplex), these are
// included here. If a SId has no logo, get_logo() returns a null pixmap.
std::map<u32, u8> EpgManager::get_logo_services() const
{
  std::map<u32, u8> services; // SId -> ECC

  if (mLogos.empty())
  {
    return services;
  }

  for (const auto& [SId, service] : mServices)
  {
    if (SId != 0 && !service.multimedia.empty())
    {
      services[SId] = service.ecc;
    }
  }

  for (const auto& name : mLogos | std::views::keys)
  {
    if (const u32 SId = parse_logo_name(name).SId; SId != 0)
    {
      services.try_emplace(SId, 0);
    }
  }
  return services;
}

usize EpgManager::get_num_programmes() const
{
  usize num = 0;
  for (const TProgrammeMap* const pMap : { &mProgrammes, &mOutdatedProgrammes })
  {
    for (const auto& programmes : *pMap | std::views::values)
    {
      num += programmes.size();
    }
  }
  return num;
}

QPixmap EpgManager::get_logo(const u32 iSId, const i32 iPreferredSize) const
{
  const QByteArray* pBest = nullptr;

  if (const SService* const pService = get_service(iSId); pService != nullptr)
  {
    i32 bestScore = std::numeric_limits<i32>::max();

    for (const auto& mm : pService->multimedia)
    {
      const QByteArray* const pData = _find_logo_data(mm.url);
      if (pData == nullptr)
      {
        continue;
      }

      if (const i32 score = _get_logo_score(mm.width, mm.height, iPreferredSize); score < bestScore)
      {
        bestScore = score;
        pBest = pData;
      }
    }
  }

  if (pBest == nullptr && iSId != 0)
  {
    pBest = _find_logo_data_by_name(iSId, iPreferredSize);
  }

  QPixmap pixmap;
  if (pBest != nullptr)
  {
    pixmap.loadFromData(*pBest);
  }
  return pixmap;
}
