//
// Created by tomneda on 2025-12-30.
//
#include "configuration.h"
#include "dabradio.h"
#include "service_list_handler.h"
#include "ui_dabradio.h"
#include "ensemble_list.h"
#include "setting_helper.h"
#include "dab_tables.h"
#include "itu_regions.h"
#include "qt_compat.h"
#include "file_drop_filter.h"
#include "audio_manager.h"
#include "epg_cache.h"
#include "epg_manager.h"
#include "logo_cache.h"
#include <algorithm>
#include <cmath>
#include <ranges>
#include "deep_scan_collector.h"

void DabRadio::_initialize_ensemble_list()
{
  connect(mpEnsembleList.get(), &EnsembleList::signal_file_or_channel_to_play, this, &DabRadio::_slot_file_or_channel_to_play);
  connect(mpEnsembleList.get(), &EnsembleList::signal_start_stop_scan, this, &DabRadio::_slot_start_stop_scan);
  connect(mpEnsembleList.get(), &EnsembleList::signal_delete_unused_fid_or_ch, this, [this](const QStringList& iUsedChOrFIdList) {mpServiceListHandler->delete_not_existing_channel(iUsedChOrFIdList); });
  connect(mpEnsembleList.get(), &EnsembleList::signal_entries_deleted, this, [this]() { mpServiceListHandler->reload_from_db(); });
  connect(mpEnsembleList.get(), &EnsembleList::signal_show_current_fid_or_ch_only, this, &DabRadio::_slot_show_current_fid_or_ch_only);
  connect(this, &DabRadio::signal_fib_data_status, mpEnsembleList.get(), &EnsembleList::slot_decoded_data_status);
  connect(this, &DabRadio::signal_fid_or_ch_selected, mpEnsembleList.get(), &EnsembleList::slot_select_fid_or_ch);
  connect(ui->btnEnsembleList, &QPushButton::clicked, this, &DabRadio::_slot_handle_ensemble_list_button);
  connect(mpEnsembleList.get(), &EnsembleList::signal_paths_dropped, this, &DabRadio::_slot_handle_dropped_paths);

  const auto* const pFileDropFilter = new FileDropFilter(this);
  connect(pFileDropFilter, &FileDropFilter::signal_paths_dropped, this, &DabRadio::_slot_handle_dropped_paths);

  mpEnsembleList->init_after_connect();
}

// This is called by the EnsembleList
void DabRadio::_slot_file_or_channel_to_play(const SIdentInfoEL& iIdentInfo)
{
  qDebug() << "Playing channel/FId" << iIdentInfo.fIdOrCh << "with SId" << QSL("%1").arg(iIdentInfo.sIdToPlay, 4, 16, QChar('0')) << "file path" << iIdentInfo.absPath;

  const bool fIdOrChHasChanged = mChannelDesc.set_ident_info(iIdentInfo);

  // with the current channel filter active, a filter text matching only services of the previous ensemble would leave the service list empty
  if (fIdOrChHasChanged && !mIsScanning && ui->btnFilterChannel->isChecked())
  {
    ui->ledFilterInServiceList->clear(); // this calls immediately the filter text update
  }

  if (mIsScanning)
  {
    // renew only the service list entries of the currently scanned channel/file (favorites are restored after the scan)
    mpServiceListHandler->delete_channel(iIdentInfo.fIdOrCh);
  }

  if (mIsFileMode)
  {
    if (mpInputDevice == nullptr || mpDabProcessor == nullptr || fIdOrChHasChanged) // if the file has changed
    {
      qDebug() << "New file selected with FId" << iIdentInfo.fIdOrCh << "and path" << iIdentInfo.absPath;
      _create_new_input_device_and_dab_processor(iIdentInfo.absPath);
    }
  }
  else  // device mode
  {
    if (mIsChannelRunning && fIdOrChHasChanged)
    {
      _stop_channel(); // stops also the DAB processor (but not deleted it), mIsChannelRunning -> false
      mChannelDesc.clean_channel();
      assert(!mIsChannelRunning);
    }
  }

  if (mpInputDevice == nullptr)
  {
    _inform_ensemble_list(mChannelDesc.get_ident_info(), EInfoReason::InvalidFileOrDevice);
    if (!mIsFileMode)
    {
      const QString warnMsg = "No input device found. Is a device selected?";
      _write_warning_message(warnMsg);
    }
    return;
  }
  assert(mpDabProcessor != nullptr);

  mScanSecurityTimer.start();

  _start_playing(iIdentInfo.fIdOrCh, iIdentInfo.sIdToPlay, !fIdOrChHasChanged);

  if (mIsScanning)
  {
    _show_dl_message(_get_scan_message(false));
  }
}

// This is called by the EnsembleList to start or stop a scan (both for device and file scan)
void DabRadio::_slot_start_stop_scan(const bool iIsScanning, const EScanType iScanType)
{
  if (iIsScanning && !mIsScanning)
  {
    mIsDeepScan = (iScanType == EScanType::Deep);
    _start_scanning(mChannelDesc);
  }
  else if (!iIsScanning && mIsScanning)
  {
    _stop_scanning(mChannelDesc);

    if (mIsFileMode && mIsChannelRunning)
    {
      // stop also the services of the last file, they are only used to collect data
      _stop_channel();
      mChannelDesc.clean_channel();
    }

    if (mIsFileMode && mpInputDevice != nullptr)
    {
      // the file was read with maximum speed, so play it from its beginning if it is also the file from before the scan
      mpInputDevice->jump_to_file_pos_per_mill(0);
      _set_file_paused(false); // a deep scan could be stopped while the reader is waiting
      mIsFileAtBegin = true;
    }

    // do not keep the last scanned file/channel running, play again the file/channel and service from before the scan (the presets are not written while scanning)
    const QString fIdOrCh = (mIsFileMode ? Settings::Main::varPresetFId : Settings::Main::varPresetCh).read().toString();
    const u32 sIdNext = (mIsFileMode ? Settings::Main::varPresetFSId : Settings::Main::varPresetCSId).read().toUInt();
    const bool isPresetValid = !fIdOrCh.isEmpty() && fIdOrCh != "0"; // is empty if nothing was played before

    // in device mode, the scan is also stopped if there is no device, so do not try to tune then (in file mode a new file reader is created)
    if (isPresetValid && (mIsFileMode || mpInputDevice != nullptr))
    {
      emit signal_fid_or_ch_selected(fIdOrCh, sIdNext);
    }
    else if (mIsFileMode)
    {
      _set_file_paused(true);
    }
  }
}

// This is called (repeatedly) after receiving FIB data, it checks if addition waiting time is necessary to gain further data
void DabRadio::_slot_ensemble_list_retrigger_timeout()
{
  // First send the already collected FIB data
  if (!mChannelDesc.fibDataSentToEL)
  {
    mChannelDesc.fibDataSentToEL = true;
    _collect_fib_data_and_emit_to_ensemble_list(mChannelDesc);
  }

  // with maximum speed, the first stable SNR and MER values are received very early, so give them some time to swing-in completely
  // (a deep scan reads the whole file anyway, so this needs no further time)
  const i32 minChecks = (_is_quick_file_scan() ? cMinDeferredDataChecksFast : cDeferredDataMaxWaitMs / cDeferredDataCheckMs);
  const bool isSwingInTime = (mIsFileMode && mIsScanning && !mIsEtiMode && mEnsListRetriggerCnt < minChecks);

  // Second, try to send deferred data
  if (isSwingInTime || !_collect_deferred_data_and_emit_to_ensemble_list(mChannelDesc, false))
  {
    // still waiting for data... wait a bit longer for FIB data
    const i32 checkInterval_ms = (_is_quick_file_scan() ? cDeferredDataCheckFastMs : cDeferredDataCheckMs);
    // if the whole file was already read, only the measured values (e.g. SNR) could still need some time
    const i32 maxWait_ms = (_is_quick_file_scan() && !mIsPlayTimeValid ? cDeferredDataMaxWaitMs / 5 : cDeferredDataMaxWaitMs);

    mEnsListRetriggerCnt++;
    if (mEnsListRetriggerCnt > maxWait_ms / checkInterval_ms)
    {
      qWarning() << "FIB data timeout, giving up";
      (void)_collect_deferred_data_and_emit_to_ensemble_list(mChannelDesc, true);
      return;
    }
    mEnsListRetriggerTimer.start(checkInterval_ms); // wait a bit longer for FIB data
  }
}

void DabRadio::_collect_fib_data_and_emit_to_ensemble_list(const SChannelDescriptor& iChannelDesc) const
{
  const auto* const fibDec = mpDabProcessor->get_fib_decoder();
  const auto& idi = iChannelDesc.get_ident_info();
  assert(fibDec != nullptr);
  assert(idi.nrPackets > 0);
  assert(idi.curPacketIdx < idi.nrPackets);

  const std::vector<SServiceId> serviceList = fibDec->get_service_list();

  u32 curUsedSId = mCurPrimaryAudioService.SId;

  if (serviceList.empty())
  {
    qWarning() << "FIB service list is empty";
  }
  else if (curUsedSId == 0)
  {
    qWarning() << "FIB service list is not empty but no primary audio service is set";
    // search for first audio SId in serviceList
    for (const auto& sl : serviceList)
    {
      if (sl.isAudioChannel)
      {
        curUsedSId = sl.SId;
        break;
      }
    }
  }

  SScanResultEL sr{};
  sr.infoReason = EInfoReason::NewFib;
  sr.curPacketIdx = idi.curPacketIdx;
  sr.nrPackets = idi.nrPackets;
  sr.key.fIdOrCh = iChannelDesc.get_fId_or_ch();
  const QFileInfo fileInfo(iChannelDesc.get_ident_info().absPath);
  sr.S0Ws.fileName = fileInfo.fileName();
  sr.S0Ws.filePath = fileInfo.absolutePath();
  sr.S0Ws.set_sid_played(curUsedSId);

  i32 numDab = 0;
  i32 numDabPlus = 0;
  QSet<QString> protLevSet;
  std::set<i16> dataRateSet; // std::set is sorted instead of QSet
  std::set<u32> dscTyAppTySet; // store DSCTy and AppTY in one set for common sorting

  for (const auto& sl : serviceList)
  {
    if (sl.isAudioChannel)
    {
      SAudioData ad;
      fibDec->get_data_for_audio_service(sl.SId, ad);

      if (ad.isDefined == true)
      {
        if (ad.ASCTy == 0x3F) numDabPlus++;
        else                  numDab++;
        
        protLevSet.insert(getProtectionLevel(ad.shortForm, ad.protLevel));
        dataRateSet.insert(ad.bitRate);
      }
    }
    else // data packet
    {
      std::vector<SPacketData> pdVec;
      fibDec->get_data_for_packet_service(sl.SId, pdVec);

      for (const auto& pd : pdVec)
      {
        protLevSet.insert(getProtectionLevel(pd.shortForm, pd.protLevel));
        dscTyAppTySet.insert((pd.DSCTy << 16) | pd.appTypeVec.front()); // only us first AppType element (is usually only one)
      }
    }
  }

  QStringList protLevList = protLevSet.values();
  protLevList.sort();
  sr.S1Fib.errorProtection = protLevList.join("|");

  QStringList dataRateList;
  for (const auto& rate : dataRateSet) dataRateList.append(QString::number(rate));
  sr.S1Fib.audioDataRates = dataRateList.join("|");

  QStringList dscTyAppTyList;
  for (const auto& dscTyAppTy : dscTyAppTySet) dscTyAppTyList.append(QSL("%1[%2]").arg(dscTyAppTy >> 16).arg(dscTyAppTy & 0xFFFF));
  sr.S1Fib.dscTyAppTy = dscTyAppTyList.join("|");
  if (sr.S1Fib.dscTyAppTy.isEmpty()) sr.S1Fib.dscTyAppTy = "-";

  sr.S1Fib.numDab = numDab;
  sr.S1Fib.numDabPlus = numDabPlus;

  emit signal_fib_data_status(sr); // this fills up the EnsembleList database
}

bool DabRadio::_collect_deferred_data_and_emit_to_ensemble_list(const SChannelDescriptor& iChannelDesc, const bool iForceSend) const
{
  if (!iChannelDesc.deferredData.countryName.has_value() ||
      !iChannelDesc.deferredData.snr.has_value() ||
      !iChannelDesc.deferredData.mer.has_value() ||
      !iChannelDesc.deferredData.nomFreqHz.has_value() ||
      !iChannelDesc.deferredData.bbOffset.has_value())
  {
    qDebug() << "Deferred data is not set yet, wait a bit longer for FIB data for FId/Ch" << iChannelDesc.get_fId_or_ch() << "( count" << mEnsListRetriggerCnt << ")";
    if (!iForceSend) return false;
  }

  const auto* const fibDec = mpDabProcessor->get_fib_decoder();
  assert(fibDec != nullptr);

  const u32 EId = fibDec->get_EId();
  const QString ensembleName = fibDec->get_ensemble_name();

  if (EId == 0 || ensembleName.isEmpty())
  {
    qDebug() << "FIB ensemble name is empty, wait a bit longer for FIB data";
    if (!iForceSend) return false;
  }

  const u32 mjd = fibDec->get_mod_julian_date();

  if (mjd == 0)
  {
    qDebug() << "FIB date is not set yet, wait a bit longer for FIB data";
    if (!iForceSend) return false;
  }

  if (mIsPlayTimeValid && !mRecordStartUtc.isValid())
  {
    qDebug() << "Start time of the file is not known yet, wait a bit longer for FIB data";
    if (!iForceSend) return false;
  }

  const auto& idi = iChannelDesc.get_ident_info();
  assert(idi.nrPackets > 0);
  assert(idi.curPacketIdx < idi.nrPackets);

  SScanResultEL sr{};
  sr.infoReason = EInfoReason::DeferredData;
  sr.curPacketIdx = idi.curPacketIdx;
  sr.nrPackets = idi.nrPackets;
  sr.key.fIdOrCh = iChannelDesc.get_fId_or_ch();
  const QFileInfo fileInfo(iChannelDesc.get_ident_info().absPath);
  sr.S0Ws.fileName = fileInfo.fileName();
  sr.S0Ws.filePath = fileInfo.absolutePath();

  sr.S2MedRun.ensembleName = ensembleName;
  sr.S2MedRun.ensembleId = QSL("%1").arg(EId, 4, 16, QChar('0'));
  sr.S2MedRun.ituCountry = iChannelDesc.deferredData.countryName.value_or("-");
  sr.S2MedRun.mer = std::round(iChannelDesc.deferredData.mer.value_or(iChannelDesc.merLast) * 10) / 10.0;
  sr.S2MedRun.snr = std::round(iChannelDesc.deferredData.snr.value_or(iChannelDesc.snrLast) * 10) / 10.0;
  sr.S2MedRun.basebandOffset = iChannelDesc.deferredData.bbOffset.value_or(0);
  sr.S2MedRun.nomFreqkHz = iChannelDesc.deferredData.nomFreqHz.value_or(0) / 1000;

  // get UTC date from FIB
  if (mjd == 0)
  {
    qDebug() << "FIB date is not set";
    sr.S2MedRun.dateUtc = "-";
  }
  else
  {
    i32 year, month, day;
    _get_ymd_from_mod_julian_date(year, month, day, mjd);
    sr.S2MedRun.dateUtc = QDate(year, month, day).toString("yyyy-MM-dd");
  }

  sr.S2MedRun.recStart = _get_record_start_str();
  sr.S2MedRun.recLength = _get_record_length_str();

  qDebug() << "Sending deferred data to ensemble list, ForceSend" << iForceSend;
  emit signal_fib_data_status(sr); // this fills up the EnsembleList database

  return true;
}

QString DabRadio::_get_record_start_str() const
{
  return (mIsFileMode && mRecordStartUtc.isValid() ? mRecordStartUtc.toString("yyyy-MM-dd hh:mm") : QString());
}

QString DabRadio::_get_record_length_str() const
{
  const i32 length_s = (mIsFileMode && mpInputDevice != nullptr ? (i32)std::lround(mpInputDevice->get_file_duration_s()) : 0);

  if (length_s <= 0)
  {
    return {};
  }

  return QSL("%1:%2:%3").arg(length_s / 3600, 2, 10, QChar('0')).arg((length_s / 60) % 60, 2, 10, QChar('0')).arg(length_s % 60, 2, 10, QChar('0'));
}

// All necessary data to start the services of the file are known now
void DabRadio::_begin_deep_scan_of_file()
{
  assert(mpInputDevice != nullptr);

  // read the file from the beginning, as the part until here was read without decoding the services,
  // but wait at the beginning until the already read data are processed and the services are started
  mpInputDevice->set_file_paused(true); // before the jump, otherwise the first data could be read too early
  mpInputDevice->jump_to_file_pos_per_mill(0);
  mDeepScanLastFibCount = -1;
  mDeepScanIdleCnt = 0;
  mDeepScanStartTimer.start();
}

// A service with several components (e.g. audio and data) can be contained several times in the service list
std::map<u32, SServiceId> DabRadio::_get_unique_services() const
{
  std::map<u32, SServiceId> services;

  for (const SServiceId& sl : mServiceList)
  {
    const auto [it, isNew] = services.try_emplace(sl.SId, sl);

    if (!isNew && sl.isAudioChannel && !it->second.isAudioChannel)
    {
      it->second = sl; // prefer the audio component, its label is the one of the service
    }
  }

  return services;
}

void DabRadio::_slot_start_deep_scan_collecting()
{
  if (!mIsDeepScan || !mIsChannelRunning || mpDabProcessor == nullptr || mpDeepScanCollector != nullptr)
  {
    return;
  }

  if (const i64 fibCount = mpDabProcessor->get_fib_counts().total;
      fibCount != mDeepScanLastFibCount)
  {
    mDeepScanLastFibCount = fibCount;
    mDeepScanIdleCnt = 0;
  }
  else
  {
    ++mDeepScanIdleCnt;
  }

  if (mDeepScanIdleCnt < 2)
  {
    mDeepScanStartTimer.start(); // still data in the buffers
    return;
  }

  // the receiver is still synchronized to the former file position, without this the first frames would be faulty
  mpDabProcessor->restart_sync();

  mpDeepScanCollector = std::make_unique<DeepScanCollector>();
  connect(mpDeepScanCollector.get(), &DeepScanCollector::signal_new_mot_object, mpEpgMotHandler.get(), &EpgMotHandler::save_collected_mot_object);

  _load_epg_cache(); // before the EPG services start, so the received objects replace the cached ones
  _start_epg_services();
  mpDabProcessor->reset_fib_counts();
  mIsPlayTimeValid = true; // the file is read from its beginning again

  const IFibDecoder* const pFibDec = mpDabProcessor->get_fib_decoder();

  for (const SServiceId& sl : _get_unique_services() | std::views::values)
  {
    if (sl.isAudioChannel)
    {
      SAudioData ad;
      pFibDec->get_data_for_audio_service(sl.SId, ad);

      if (ad.isDefined && ad.bitRate > 0)
      {
        i16 spiXPadAppTy = -1;

        for (const auto& xua : pFibDec->get_xpad_user_apps_of_audio_service(sl.SId))
        {
          if (xua.DataGroupsUsed && xua.UserAppType == cUserAppTypeSpi && xua.DSCTy == cDSCTyMot)
          {
            spiXPadAppTy = xua.XPadAppTy;
            break;
          }
        }

        mpDabProcessor->start_collecting_audio_service(ad, mpDeepScanCollector->add_service(sl.SId, sl.serviceLabel, spiXPadAppTy));
      }
    }

    // stand-alone data services and data services belonging to an audio service, SPI is received via the EPG services
    std::vector<SPacketData> pdVec;
    pFibDec->get_data_for_packet_service(sl.SId, pdVec);

    for (const SPacketData& pd : pdVec)
    {
      if (pd.isDefined && pd.bitRate > 0 && pd.DSCTy == cDSCTyMot && std::ranges::find(pd.appTypeVec, cUserAppTypeSpi) == pd.appTypeVec.cend())
      {
        mpDabProcessor->start_collecting_packet_service(pd, mpDeepScanCollector->add_service(sl.SId, sl.serviceLabel));
      }
    }
  }

  mFileServicesStarted = true;
  _update_file_fast_mode();
  mpInputDevice->set_file_paused(mFilePaused);
}

// The file was completely read and the results of the last data are received
void DabRadio::_slot_finish_deep_scan_of_file()
{
  if (!mIsDeepScan || mpDeepScanCollector == nullptr || mpDabProcessor == nullptr)
  {
    return;
  }

  // the file could be read faster than the time waited for the data of the former scan levels
  if (mEnsListRetriggerTimer.isActive())
  {
    mEnsListRetriggerTimer.stop();

    if (!mChannelDesc.fibDataSentToEL)
    {
      mChannelDesc.fibDataSentToEL = true;
      _collect_fib_data_and_emit_to_ensemble_list(mChannelDesc);
    }
    (void)_collect_deferred_data_and_emit_to_ensemble_list(mChannelDesc, true);
  }

  _store_received_logos();
  mpEpgMotHandler->save_epg_xmltv(*mpEpgManager, mChannelDesc.ecc_byte, (u16)mChannelDesc.Eid);

  _collect_deep_scan_data_and_emit_to_ensemble_list(mChannelDesc); // this starts also the next file, so do nothing behind it
}

void DabRadio::_collect_deep_scan_data_and_emit_to_ensemble_list(const SChannelDescriptor& iChannelDesc) const
{
  const IFibDecoder* const pFibDec = mpDabProcessor->get_fib_decoder();
  const auto& idi = iChannelDesc.get_ident_info();
  const DeepScanCollector::SResult result = mpDeepScanCollector->get_result();

  SScanResultEL sr{};
  sr.infoReason = EInfoReason::DeepScanData;
  sr.curPacketIdx = idi.curPacketIdx;
  sr.nrPackets = idi.nrPackets;
  sr.key.fIdOrCh = iChannelDesc.get_fId_or_ch();
  const QFileInfo fileInfo(idi.absPath);
  sr.S0Ws.fileName = fileInfo.fileName();
  sr.S0Ws.filePath = fileInfo.absolutePath();

  auto& ds = sr.S4DeepScan;
  sr.S2MedRun.recStart = _get_record_start_str();
  sr.S2MedRun.recLength = _get_record_length_str();
  ds.numSlides = result.numSlides;
  ds.numDlPlus = result.numDlPlus;
  ds.numDrc = result.numDrc;
  ds.numProgrammes = (i32)mpEpgManager->get_num_programmes();

  const auto round_percent = [](const f64 iPercent) { return std::round(iPercent * 100.0) / 100.0; };

  if (result.audioErrorRate.has_value())
  {
    ds.audioErrorRate = round_percent(*result.audioErrorRate);
  }

  if (const auto fibCounts = mpDabProcessor->get_fib_counts();
      fibCounts.total > 0)
  {
    ds.ficErrorRate = round_percent(100.0 * (f64)fibCounts.faulty / (f64)fibCounts.total);
  }

  if (!mIsEtiMode) // ETI contains no TII
  {
    ds.numTransmitters = result.numTransmitters;

    if (result.strongestTransmitter.has_value())
    {
      const auto& tx = *result.strongestTransmitter;
      const QString name = mpTiiManager->get_transmitter_name(tx.mainId, tx.subId);
      ds.transmitter = (name.isEmpty() ? QSL("TII %1-%2").arg(tx.mainId, 2, 10, QChar('0')).arg(tx.subId, 2, 10, QChar('0')) : name);
    }
  }

  for (const SServiceId& sl : _get_unique_services() | std::views::values)
  {
    EnsembleListDB::SServiceDetails sd;
    sd.SId = sl.SId;
    sd.label = sl.serviceLabel.trimmed();
    sd.isAudio = sl.isAudioChannel;
    bool hasJournaline = false;

    if (sl.isAudioChannel)
    {
      SAudioData ad;
      pFibDec->get_data_for_audio_service(sl.SId, ad);

      if (ad.isDefined)
      {
        sd.isDabPlus = (ad.ASCTy == 0x3F);
        sd.bitRate = ad.bitRate;
        sd.errorProtection = getProtectionLevel(ad.shortForm, ad.protLevel);
      }

      SAudioDataAddOns adao;
      pFibDec->get_data_for_audio_service_addon(sl.SId, adao);
      sd.programType = adao.programType;
      sd.language = adao.language;

      for (const auto& xua : pFibDec->get_xpad_user_apps_of_audio_service(sl.SId))
      {
        hasJournaline |= (xua.UserAppType == cUserAppTypeJournaline && xua.DataGroupsUsed);
      }
    }

    std::vector<SPacketData> pdVec;
    pFibDec->get_data_for_packet_service(sl.SId, pdVec);

    for (const SPacketData& pd : pdVec)
    {
      hasJournaline |= (pd.DSCTy == 44 || (pd.DSCTy == 5 && std::ranges::find(pd.appTypeVec, cUserAppTypeJournaline) != pd.appTypeVec.cend()));

      if (!sl.isAudioChannel && pd.isDefined && sd.bitRate == 0)
      {
        sd.bitRate = pd.bitRate;
        sd.errorProtection = getProtectionLevel(pd.shortForm, pd.protLevel);
        sd.language = pd.language;
      }
    }

    if (const auto it = result.services.find(sl.SId); it != result.services.cend())
    {
      sd.numSlides = it->second.numSlides;
    }

    ds.numJournaline += (hasJournaline ? 1 : 0);
    ds.numLogos += (mpEpgManager->get_logo(sl.SId, LogoCache::cLogoSize).isNull() ? 0 : 1);
    ds.services.emplace_back(std::move(sd));
  }

  emit signal_fib_data_status(sr); // this fills up the EnsembleList database
}

// This is called if there was a failure while scanning
void DabRadio::_inform_ensemble_list(const SIdentInfoEL& iIdentInfoEL, const EInfoReason iInfoReason)
{
  assert(!mIsScanning || iIdentInfoEL.nrPackets > 0);
  assert(!mIsScanning || iIdentInfoEL.curPacketIdx < iIdentInfoEL.nrPackets);
  mEnsListRetriggerTimer.stop();

  SScanResultEL sr{};
  sr.infoReason = iInfoReason;
  sr.curPacketIdx = iIdentInfoEL.curPacketIdx;
  sr.nrPackets = iIdentInfoEL.nrPackets;
  sr.key.fIdOrCh = iIdentInfoEL.fIdOrCh;
  const QFileInfo fileInfo(iIdentInfoEL.absPath);
  sr.S0Ws.fileName = fileInfo.fileName();
  sr.S0Ws.filePath = fileInfo.absolutePath();
  sr.S0Ws.set_sid_played(mCurPrimaryAudioService.SId);

  emit signal_fib_data_status(sr);
}

void DabRadio::_slot_handle_ensemble_list_button() const
{
  if (mpEnsembleList == nullptr)
  {
    return;
  }

  mpEnsembleList->setVisible(mpEnsembleList->is_hidden());
}

void DabRadio::_slot_show_current_fid_or_ch_only(const bool iShowOnlyCurrentFIdOrCh) const
{
  mpServiceListHandler->set_sort_to_FId_Or_Ch(iShowOnlyCurrentFIdOrCh);
  mpServiceListHandler->set_selector(mChannelDesc.get_fId_or_ch(), mChannelDesc.get_sId_next());

  const QSignalBlocker blocker(ui->btnFilterChannel);
  ui->btnFilterChannel->setChecked(iShowOnlyCurrentFIdOrCh);
  _update_service_filter_chips();
}

void DabRadio::_slot_service_list_src_change(const int iIdClicked)
{
  _set_service_list_src(static_cast<EServiceListSrc>(iIdClicked), true);
}

void DabRadio::_set_service_list_src(const EServiceListSrc iServiceListSrc, const bool iPlayPreset)
{
  assert(mpEnsembleList != nullptr);
  // const EServiceListSrc src = static_cast<EServiceListSrc>(qobject_cast<QButtonGroup *>(sender())->checkedId());
  mEnsListServiceListSrc = iServiceListSrc;

  // Handle the service list source change based on the selected radio button
  switch (mEnsListServiceListSrc)
  {
  case EServiceListSrc::DEVICE_PLAYER:
  {
    // Switch to device mode
    mIsFileMode = false;
    mpTiiManager->set_file_mode(false);
    _adapt_map_viewer_to_play_mode(false);
    _adapt_gui_for_device_or_file_play(true);
    _create_new_input_device_and_dab_processor(mChannelDesc.get_device_or_file_name());
    ui->cmbDeviceSelect->setEnabled(true);
    connect(ui->cmbDeviceSelect, &QComboBox::textActivated, this, &DabRadio::_slot_device_selected);
    mpEnsembleList->set_list_mode(EnsembleList::EListMode::PlayFromDevice);
    mpServiceListHandler->set_data_mode(ServiceListHandler::EDataMode::DevicePlayer);
    const QString ch = Settings::Main::varPresetCh.read().toString();
    const u32 sIdNext = Settings::Main::varPresetCSId.read().toUInt();
    if (iPlayPreset && !ch.isEmpty() && ch != "0") // is empty at first start
    {
      emit signal_fid_or_ch_selected(ch, sIdNext);
    }
    break;
  }

  case EServiceListSrc::FILE_PLAYER:
  {
    // Switch to file player mode
    mIsFileMode = true;
    mpTiiManager->set_file_mode(true);
    _adapt_map_viewer_to_play_mode(true);
    _adapt_gui_for_device_or_file_play(false);
    disconnect(ui->cmbDeviceSelect, &QComboBox::textActivated, this, &DabRadio::_slot_device_selected);
    // _create_new_input_device_and_dab_processor is called later as the file path is not known yet, but we can stop current processes
    _clean_up_dab_processor_and_input_device();
    _show_file_player_bar(false); // the cleanup keeps it in file mode, but no file reader follows directly here
    _adapt_gui_for_eti_mode(false);
    mpEnsembleList->set_list_mode(EnsembleList::EListMode::PlayFromFiles);
    mpServiceListHandler->set_data_mode(ServiceListHandler::EDataMode::FilePlayer);
    const QString fId = Settings::Main::varPresetFId.read().toString();
    const u32 sIdNext = Settings::Main::varPresetFSId.read().toUInt();
    slot_set_and_show_freq_corr_rf_Hz(0); // set the "Rf Freq. Corr." display to 0 as "DC avoidance algorithm" is switched off while file play
    if (iPlayPreset && !fId.isEmpty() && fId != "0") // is empty at first start
    {
      emit signal_fid_or_ch_selected(fId, sIdNext);
    }
    break;
  }
  }

  Settings::Main::varDeviceFilePlayerId.write((int)iServiceListSrc);
}

// Files dragged onto the main window or the ensemble list are handled like "Add a single file and play...",
// folders like "Add files in path" (recursive)
void DabRadio::_slot_handle_dropped_paths(const QStringList& iPaths)
{
  assert(mpEnsembleList != nullptr);

  if (mIsScanning)
  {
    return; // like the disabled device/file player radio buttons while scanning
  }

  const bool switchedToFileMode = !mIsFileMode;

  if (switchedToFileMode)
  {
    ui->rbFilePlayer->setChecked(true); // does not emit idClicked()
    _set_service_list_src(EServiceListSrc::FILE_PLAYER, false); // a dropped file is played instead of the preset
  }

  if (!mpEnsembleList->add_paths_and_play_first(iPaths) && switchedToFileMode)
  {
    // no dropped file could be added, so behave like a manual switch to the file player
    const QString fId = Settings::Main::varPresetFId.read().toString();
    if (!fId.isEmpty() && fId != "0")
    {
      emit signal_fid_or_ch_selected(fId, Settings::Main::varPresetFSId.read().toUInt());
    }
  }
}
