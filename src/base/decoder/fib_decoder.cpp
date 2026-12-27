/*
 * Copyright (c) 2025 by Thomas Neder (https://github.com/tomneda)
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
#include "fib_decoder.h"
#include "dabradio.h"
#include "charsets.h"
#include "bit_extractors.h"
#include <cstring>
#include <vector>
#include <algorithm>

#ifdef NDEBUG // for release-version
  static constexpr bool cShowFigDataOverview = false;
  static constexpr bool cShowFigDataStatistics = false;
#else
  static constexpr bool cShowFigDataOverview = false;
  static constexpr bool cShowFigDataStatistics = false;
#endif

static constexpr i32 cFibConsistencyCheckTime_ms =  300;  // max time necessary to collect new FIG 0/1 and FIG 0/2 data (measured 191 ms)
static constexpr i32 cCheckStateAndPrintFigs_ms = 10000;  // check last state sanity and print FIG statistic

/*static*/ std::unique_ptr<IFibDecoder> FibDecoderFactory::create(DabRadio* radio)
{
  return std::make_unique<FibDecoder>(radio);
}

FibDecoder::FibDecoder(DabRadio* mr)
  : mpRadioInterface(mr)
  , mpFibConfigFig1(std::make_unique<FibConfigFig1>())
  , mpFibConfigFig0Curr (std::make_unique<FibConfigFig0>())
  , mpFibConfigFig0Next(std::make_unique<FibConfigFig0>())
{
  connect(this, &IFibDecoder::signal_name_of_ensemble, mpRadioInterface, &DabRadio::slot_name_of_ensemble);
  connect(this, &IFibDecoder::signal_fib_time_info, mpRadioInterface, &DabRadio::slot_fib_time);
  connect(this, &IFibDecoder::signal_change_in_configuration, mpRadioInterface, &DabRadio::slot_change_in_configuration);
  connect(this, &IFibDecoder::signal_announcement_changed, mpRadioInterface, &DabRadio::slot_announcement_changed);
  connect(this, &IFibDecoder::signal_ews_available, mpRadioInterface, &DabRadio::slot_ews_available);

  mpTimerDataConsistencyCheck = new QTimer(this);
  mpTimerDataConsistencyCheck->setSingleShot(true);
  mpTimerDataConsistencyCheck->setInterval(cFibConsistencyCheckTime_ms);
  connect(mpTimerDataConsistencyCheck, &QTimer::timeout, this, &FibDecoder::_slot_timer_data_consistency_check);

  mpTimerCheckStateAndPrintFigs = new QTimer(this);
  mpTimerCheckStateAndPrintFigs->setInterval(cCheckStateAndPrintFigs_ms);
  mpTimerCheckStateAndPrintFigs->setSingleShot(true);
  connect(mpTimerCheckStateAndPrintFigs, &QTimer::timeout, this, &FibDecoder::_slot_timer_check_state_and_print_FIGs);
}

void FibDecoder::process_FIB(const std::array<std::byte, cFibSizeVitOut>& iFibBits, u16 const /*iFicNo*/)
{
  QMutexLocker lock(&mMutex); // TODO: maybe shift to emplace_back() place?

  if (mFirstFigTimePoint == FibHelper::TTP())
  {
    mFirstFigTimePoint = TCT::now();
  }

  // iFibBits: 30 Bytes Data * 8  + 16 Bit CRC = 32 Byte / 256 bits
  // The caller already does CRC16 check.
  i32 processedBytes = 0;

  mRestartFibDecoding = false;

  while (processedBytes < 30)
  {
    const u8* const d = reinterpret_cast<const u8*>(iFibBits.data()) + processedBytes * 8;

    const u8 figType = getBits_3(d, 0);
    const u8 figLength = getBits_5(d, 3);

    if (figType == 0x07 && figLength == 0x1F) // end marker
    {
      break;
    }

    switch (figType)
    {
    case 0: _process_Fig0(d); break;
    case 1: _process_Fig1(d); break;
    default:
      qDebug() << QSL("Fig type %1 not handled").arg(figType);
    }

    if (mRestartFibDecoding)
    {
      break; // an impossible content was found, so the whole FIB is untrustworthy -> continue with the next one
    }

    processedBytes += figLength + 1; // data length plus header length
  }

  if (processedBytes > 30)
  {
    qCritical() << "FIG package length error" << processedBytes;
  }

  // The service following data are repeated slowly, so they must not delay the loading of the base data. An earlier change is reported afterwards.
  if (mIsServiceFollowingChanged && mFibLoadingState >= EFibLoadingState::S4_FullyPacketDataLoaded)
  {
    mIsServiceFollowingChanged = false;
    _report_changed_data("Fig0s6/Fig0s21/Fig0s24");
  }

  if (const i64 timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
      mAnnouncementTracker.update(timeMs))
  {
    emit signal_announcement_changed();
  }
}

void FibDecoder::_reset()
{
  // the timers live in another thread than the FIB processing, so they must not be touched directly (see also _retrigger_timer_data_loaded_fast())
  QMetaObject::invokeMethod(mpTimerDataConsistencyCheck, &QTimer::stop, Qt::QueuedConnection);
  QMetaObject::invokeMethod(mpTimerCheckStateAndPrintFigs, &QTimer::stop, Qt::QueuedConnection);
  mFibLoadingState = EFibLoadingState::S0_Init;
  mDiffTimeMax = {};
  mLastTimePoint = {};
  mFirstFigTimePoint = {};

  mFig0s0 = {};
  mCifCount = 0;
  mCifCount_hi = 0;
  mCifCount_lo = 0;
  mModJulianDate = 0;
  mPrevChangeFlag = 0;
  mUtcTimeSet = {};
  mUnhandledFig0Set.clear();
  mUnhandledFig1Set.clear();
  mEwsPrintedSet.clear();
  mEwsAvailable = false;
}

// Some collected FIG content turned out to be physically impossible, so at least one FIB was decoded wrongly
// (this typically happens with stale sample data at channel start). As it cannot be told which of the collected
// data sets is the faulty one, everything is thrown away and the collection starts from scratch.
void FibDecoder::_restart_fib_decoding(const QString& iReason)
{
  qWarning().noquote() << "Restart FIB decoding:" << iReason;

  mpFibConfigFig0Curr->reset();
  mpFibConfigFig0Next->reset();
  mpFibConfigFig1->reset();
  mServiceFollowing.reset();
  mAnnouncementTracker.reset();
  mIsServiceFollowingChanged = false;
  _reset();

  mRestartFibDecoding = true; // let the callers unwind, the remainder of the current FIB is not evaluated anymore
}

void FibDecoder::connect_channel()
{
  QMutexLocker lock(&mMutex);
  mpFibConfigFig0Curr->reset();
  mpFibConfigFig0Next->reset();
  mpFibConfigFig1->reset();
  mServiceFollowing.reset();
  mAnnouncementTracker.reset();
  mIsServiceFollowingChanged = false;
  _reset();
}

void FibDecoder::disconnect_channel()
{
  QMutexLocker lock(&mMutex);
  mpFibConfigFig0Curr->reset();
  mpFibConfigFig0Next->reset();
  mpFibConfigFig1->reset();
  mServiceFollowing.reset();
  mAnnouncementTracker.reset();
  mIsServiceFollowingChanged = false;
}

void FibDecoder::set_SId_for_fast_audio_selection(const u32 iSId)
{
  if (mFibLoadingState >= EFibLoadingState::S3_FullyAudioDataLoaded)
  {
    qDebug() << "SId" << iSId << "set for fast audio but ignored because necessary FIB data already loaded";
    mSIdForFastAudioSelection = 0; // feature not more necessary if FIB audio data fully collected
  }
  else
  {
    qDebug() << "SId" << iSId << "set for fast audio";
    mSIdForFastAudioSelection = iSId;
  }
}

void FibDecoder::get_data_for_audio_service(const u32 iSId, SAudioData& oAD) const
{
  // only FIG 0/1 and FIG 0/2 must be used here (other data could still not be available)
  QMutexLocker lock(&mMutex);

  oAD.isDefined = false;

  if (mFibLoadingState < EFibLoadingState::S1_FastAudioDataLoaded)
  {
    qCritical() << "Audio relevant FIB data not loaded yet";
    return;
  }

  const auto* const pFig0s2 = mpFibConfigFig0Curr->get_Fig0s2_BasicService_ServiceCompDef_of_SId_TMId(iSId, ETMId::StreamModeAudio);

  if (pFig0s2 == nullptr)
  {
    qWarning() << "SId" << hex_str(iSId) << "in FIG 0/2 not found (1)";
    return;
  }

  if (!_get_data_for_audio_service(*pFig0s2, &oAD))
  {
    return;
  }
}

void FibDecoder::get_data_for_audio_service_addon(u32 iSId, SAudioDataAddOns& oADAO) const
{
  QMutexLocker lock(&mMutex);

  const auto* const pFig0s2 = mpFibConfigFig0Curr->get_Fig0s2_BasicService_ServiceCompDef_of_SId_TMId(iSId, ETMId::StreamModeAudio);

  if (pFig0s2 == nullptr)
  {
    qWarning() << "SId" << iSId << "in FIG 0/2 not found (2)";
    return;
  }

  if (!_get_data_for_audio_service_addon(*pFig0s2, &oADAO))
  {
    return;
  }
}

bool FibDecoder::_get_data_for_audio_service(const FibConfigFig0::SFig0s2_BasicService_ServiceCompDef& iFig0s2, SAudioData* opAD) const
{
  if (opAD != nullptr) opAD->isDefined = false;

  if (iFig0s2.ServiceComp_C.PS_Flag != 1) qWarning() << "This should be only a primary service";
  if (iFig0s2.PD_Flag != 0)
  {
    qCritical() << "Unexpected big SId here" ;
    return false;
  }
  assert(iFig0s2.ServiceComp_C.TMId == ETMId::StreamModeAudio); // only audio elements
  const u8 SubChId = iFig0s2.ServiceComp_C.TMId00.SubChId;
  const u16 SId = iFig0s2.get_SId();
  if ((SId & 0xFFFF0000) != 0) qWarning() << "Unexpected primary service SId" << SId;

  const auto* const pFig0s1 = mpFibConfigFig0Curr->get_Fig0s1_BasicSubChannelOrganization_of_SubChId(SubChId);

  if (pFig0s1 == nullptr)
  {
    return false;
  }

  const auto* const pFig1s1 = mpFibConfigFig1->get_Fig1s1_ProgrammeServiceLabel_of_SId(SId);

  if (pFig1s1 == nullptr && opAD == nullptr)
  {
    return false; // for _check_packet_data_completeness() only
  }

  if (opAD != nullptr && pFig1s1 != nullptr) // pFig0s1 == nullptr could be the case for first audio startup
  {
    opAD->serviceLabel = pFig1s1->Name;
    opAD->serviceLabelShort = pFig1s1->NameShort;
  }

  if (opAD != nullptr)
  {
    opAD->SId = SId;
    opAD->SubChId = SubChId;
    opAD->CuStartAddr = pFig0s1->StartAddr;
    opAD->shortForm = pFig0s1->ShortForm;
    opAD->protLevel = pFig0s1->ProtectionLevel;
    opAD->CuSize = pFig0s1->SubChannelSize;
    opAD->bitRate = pFig0s1->BitRate;
    opAD->ASCTy = iFig0s2.ServiceComp_C.TMId00.ASCTy;
    opAD->isDefined = true;
  }

  return true;
}

bool FibDecoder::_get_data_for_audio_service_addon(const FibConfigFig0::SFig0s2_BasicService_ServiceCompDef& iFig0s2, SAudioDataAddOns* opADAO) const
{
  if (iFig0s2.ServiceComp_C.PS_Flag != 1) qWarning() << "This should be only a primary service";
  if (iFig0s2.PD_Flag != 0)
  {
    qCritical() << "Unexpected big SId here" ;
    return false;
  }
  assert(iFig0s2.ServiceComp_C.TMId == ETMId::StreamModeAudio); // only audio elements
  const u8 SubChId = iFig0s2.ServiceComp_C.TMId00.SubChId;
  const u32 SId = iFig0s2.get_SId();
  if ((SId & 0xFFFF0000) != 0) qWarning() << "Unexpected big ";

  const auto* const pFig0s5  = mpFibConfigFig0Curr->get_Fig0s5_ServiceComponentLanguage_of_SubChId(SubChId);
  const auto* const pFig0s17 = mpFibConfigFig0Curr->get_Fig0s17_ProgrammeType_of_SId(SId);

  if (pFig0s5 != nullptr)  opADAO->language    = pFig0s5->Language; else opADAO->language    = std::nullopt;
  if (pFig0s17 != nullptr) opADAO->programType = pFig0s17->IntCode; else opADAO->programType = std::nullopt;

  if (const auto* const pFig0s18 = mpFibConfigFig0Curr->get_Fig0s18_AnnouncementSupport_of_SId(SId); pFig0s18 != nullptr)
  {
    opADAO->announcementSupportFlags = pFig0s18->ASuFlags;
  }
  else
  {
    opADAO->announcementSupportFlags = std::nullopt;
  }
  opADAO->activeAnnouncementFlags = mAnnouncementTracker.get_active_flags(SId);
  opADAO->fmInfo = mServiceFollowing.get_fm_info(SId);
  opADAO->dabInfoVec = mServiceFollowing.get_dab_info(SId, mFig0s0.EId);

  return true;
}

std::vector<SXPadUserApp> FibDecoder::get_xpad_user_apps_of_audio_service(const u32 iSId) const
{
  QMutexLocker lock(&mMutex);
  return _get_xpad_user_apps_of_audio_service(iSId);
}

std::vector<SXPadUserApp> FibDecoder::_get_xpad_user_apps_of_audio_service(const u32 iSId) const
{
  std::vector<SXPadUserApp> xpadUserAppVec;

  const auto* const pFig0s2 = mpFibConfigFig0Curr->get_Fig0s2_BasicService_ServiceCompDef_of_SId_TMId(iSId, ETMId::StreamModeAudio);

  if (pFig0s2 == nullptr)
  {
    return xpadUserAppVec;
  }

  // The primary service component shall use SCIdS 0, but use FIG 0/8 if it is given for the audio sub-channel
  i32 SCIdS = 0;
  const auto* const pFig0s8 = mpFibConfigFig0Curr->get_Fig0s8_ServiceCompGlobalDef_of_SId_with_SubChId(iSId);

  if (pFig0s8 != nullptr && pFig0s8->SubChId == pFig0s2->ServiceComp_C.TMId00.SubChId)
  {
    SCIdS = pFig0s8->SCIdS;
  }

  const auto* const pFig0s13 = mpFibConfigFig0Curr->get_Fig0s13_UserApplicationInformation_of_SId_SCIdS(iSId, SCIdS);

  if (pFig0s13 == nullptr)
  {
    return xpadUserAppVec;
  }

  for (i16 i = 0; i < std::min(pFig0s13->NumUserApps, (i16)pFig0s13->UserAppVec.size()); ++i)
  {
    const auto& userApp = pFig0s13->UserAppVec[i];

    if (!userApp.XPadData.has_value())
    {
      continue;
    }

    SXPadUserApp xua;
    xua.UserAppType = userApp.UserAppType;
    xua.XPadAppTy = userApp.XPadData->XPadAppTy;
    xua.DSCTy = userApp.XPadData->DSCTy;
    xua.DataGroupsUsed = (userApp.XPadData->DG_Flag == 0);
    xpadUserAppVec.emplace_back(xua);
  }

  return xpadUserAppVec;
}

std::vector<SPacketData> FibDecoder::get_spi_packet_services() const
{
  QMutexLocker lock(&mMutex);
  return _get_spi_packet_services();
}

std::vector<SPacketData> FibDecoder::_get_spi_packet_services() const
{
  std::vector<SPacketData> spiVec;

  if (mFibLoadingState < EFibLoadingState::S4_FullyPacketDataLoaded)
  {
    return spiVec;
  }

  for (const auto& fig0s2 : mpFibConfigFig0Curr->Fig0s2_BasicService_ServiceCompDefVec)
  {
    if (fig0s2.ServiceComp_C.TMId != ETMId::PacketModeData)
    {
      continue;
    }

    // check the DSCTy first to avoid warnings of not fully signalled other packet services
    const auto* const pFig0s3 = mpFibConfigFig0Curr->get_Fig0s3_ServiceComponentPacketMode_of_SCId(fig0s2.ServiceComp_C.TMId11.SCId);

    if (pFig0s3 == nullptr || pFig0s3->DSCTy != cDSCTyMot)
    {
      continue;
    }

    SPacketData pd;

    if (!_get_data_for_packet_service(fig0s2, (i16)fig0s2.ServiceComp_C_index, &pd))
    {
      continue;
    }

    if (std::ranges::find(pd.appTypeVec, cUserAppTypeSpi) == pd.appTypeVec.cend())
    {
      continue;
    }

    // the same SPI packet stream could be signalled for several services
    const bool alreadyAdded = std::ranges::any_of(spiVec, [&pd](const SPacketData& iPD)
    {
      return iPD.SubChId == pd.SubChId && iPD.PacketAddress == pd.PacketAddress;
    });

    if (!alreadyAdded)
    {
      spiVec.emplace_back(pd);
    }
  }

  return spiVec;
}

void FibDecoder::get_data_for_packet_service(const u32 iSId, std::vector<SPacketData>& oPDVec) const
{
  QMutexLocker lock(&mMutex);

  if (mFibLoadingState < EFibLoadingState::S4_FullyPacketDataLoaded)
  {
    qCritical() << "Data packet relevant FIB data not loaded yet";
    return;
  }

  i16 numComp = 0;

  for (i16 compIdx = 0; compIdx < FibConfigFig0::SFig0s2_BasicService_ServiceCompDef::cNumServiceCompMax; ++compIdx)
  {
    if (numComp > 0 && compIdx >= numComp)
    {
      break;  // quit for loop
    }

    const auto* const pFig0s2 = mpFibConfigFig0Curr->get_Fig0s2_BasicService_ServiceCompDef_of_SId_ScIdx(iSId, compIdx);

    if (pFig0s2 == nullptr || pFig0s2->ServiceComp_C.TMId != ETMId::PacketModeData)
    {
      continue;
    }

    if (numComp > 0 && numComp != pFig0s2->NumServiceComp)
    {
      qCritical() << "numComp mismatch";
      continue;
    }

    numComp = pFig0s2->NumServiceComp;

    if (numComp <= 0)
    {
      qCritical() << "numComp <= 0";
      continue;
    }

    SPacketData pd;
    if (!_get_data_for_packet_service(*pFig0s2, compIdx, &pd))
    {
      continue; // TODO: or return?
    }

    oPDVec.emplace_back(pd);
  }  // for (i16 compIdx ...

  qDebug() << oPDVec.size() << "packets found";
  // for (const auto & pd : oPDVec)
  // {
  //   qDebug() << "ServiceName" << pd.serviceName.trimmed() << "SId" << pd.SId << "SCIdS" << pd.SCIdS << "SubChId" << pd.subchId << "CUStartAddr" << pd.startAddr
  //            << "ShortForm" << pd.shortForm << "ProtLevel" << pd.protLevel << "CUSize" << pd.length << "BitRate" << pd.bitRate << "FEC_scheme" << pd.FEC_scheme
  //            << "DSCTy" << pd.DSCTy << "DGflag" << pd.DGflag << "PacketAddress" << pd.packetAddress << "AppType" << pd.appTypeVec[0];
  // }
}

bool FibDecoder::_get_data_for_packet_service(const FibConfigFig0::SFig0s2_BasicService_ServiceCompDef& iFig0s2, const i16 iCompIdx, SPacketData* opPD) const
{
  if (opPD != nullptr) opPD->isDefined = false;

  if (iCompIdx >= FibConfigFig0::SFig0s2_BasicService_ServiceCompDef::cNumServiceCompMax)
  {
    return false;
  }

  assert(iFig0s2.ServiceComp_C.TMId == ETMId::PacketModeData);

  const auto* const pFig0s3 = mpFibConfigFig0Curr->get_Fig0s3_ServiceComponentPacketMode_of_SCId(iFig0s2.ServiceComp_C.TMId11.SCId);

  if (pFig0s3 == nullptr)
  {
    qWarning() << "SCId" << iFig0s2.ServiceComp_C.TMId11.SCId << "in FIG 0/3 not found";
    return false;
  }

  const auto* const pFig0s1 = mpFibConfigFig0Curr->get_Fig0s1_BasicSubChannelOrganization_of_SubChId(pFig0s3->SubChId);

  if (pFig0s1 == nullptr)
  {
    qWarning() << "SubChId" << pFig0s3->SubChId << "in FIG 0/1 not found";
    return false;
  }

  const u32 SId = iFig0s2.get_SId();
  const auto* const pFig0s8 = mpFibConfigFig0Curr->get_Fig0s8_ServiceCompGlobalDef_of_SId_with_SCId(SId); // TODO: only for long form valid (with SCId)?

  if (pFig0s8 == nullptr)
  {
    qWarning() << "SId" << SId << "in FIG 0/8 not found";
    return false;
  }

  const auto pFig0s13 = mpFibConfigFig0Curr->get_Fig0s13_UserApplicationInformation_of_SId_SCIdS(SId, pFig0s8->SCIdS);

  if (pFig0s13 == nullptr || pFig0s13->NumUserApps < 1)
  {
    qWarning() << "SId" << SId << "and SCIdS" << pFig0s8->SCIdS << "in FIG 0/13 not found";
    return false;
  }

  const auto* const pFig0s14 = mpFibConfigFig0Curr->get_Fig0s14_SubChannelOrganization_of_SubChId(pFig0s3->SubChId);
  const auto* const pFig0s5 = mpFibConfigFig0Curr->get_Fig0s5_ServiceComponentLanguage_of_SCId(iFig0s2.ServiceComp_C.TMId11.SCId);

  if (opPD != nullptr)
  {
    opPD->SId = SId;
    opPD->SCIdS = pFig0s8->SCIdS;
    opPD->SubChId = pFig0s3->SubChId;
    opPD->CuStartAddr = pFig0s1->StartAddr;
    opPD->shortForm = pFig0s1->ShortForm;
    opPD->protLevel = pFig0s1->ProtectionLevel;
    opPD->CuSize = pFig0s1->SubChannelSize;
    opPD->bitRate = pFig0s1->BitRate;
    opPD->FEC_scheme = pFig0s14 != nullptr ? pFig0s14->FEC_scheme : 0;
    opPD->DSCTy = pFig0s3->DSCTy;
    opPD->DGflag = pFig0s3->DG_Flag;
    opPD->PacketAddress = pFig0s3->PacketAddress;
    const i16 numUserApps = std::min(pFig0s13->NumUserApps, (i16)pFig0s13->UserAppVec.size());
    opPD->appTypeVec.resize(numUserApps);
    for (i16 i = 0; i < numUserApps; ++i)
    {
      opPD->appTypeVec[i] = pFig0s13->UserAppVec[i].UserAppType;
    }
    if (opPD->appTypeVec.empty()) opPD->appTypeVec.emplace_back(-1); // ensure at least one element
    if (pFig0s5 != nullptr) opPD->language = pFig0s5->Language; else opPD->language = std::nullopt;
    opPD->isDefined = true; // TODO: obsolete, as vector element would not be existing else
  }

  // get service labels
  if (iFig0s2.ServiceComp_C.PS_Flag == 0) // is secondary
  {
    const auto* const pFig1s4 = mpFibConfigFig1->get_Fig1s4_ServiceComponentLabel_of_SId_SCIdS(SId, pFig0s8->SCIdS);

    if (pFig1s4 != nullptr)
    {
      if (opPD != nullptr)
      {
        opPD->serviceLabel = pFig1s4->Name;
        opPD->serviceLabelShort = pFig1s4->NameShort;
      }
    }
    else
    {
      return false;
    }
  }
  else // is primary (PS_Flag == 1)
  {
    const auto* const pFig1s5 = mpFibConfigFig1->get_Fig1s5_DataServiceLabel_of_SId(SId);

    if (pFig1s5 != nullptr)
    {
      if (opPD != nullptr)
      {
        opPD->serviceLabel = pFig1s5->Name;
        opPD->serviceLabelShort = pFig1s5->NameShort;
      }
    }
    else
    {
      return false;
    }
  }

  return true;
}

std::vector<SServiceId> FibDecoder::get_service_list() const
{
  QMutexLocker lock(&mMutex);
  std::vector<SServiceId> services;

  std::set<u32> spiSIds;
  for (const auto& pd : _get_spi_packet_services())
  {
    spiSIds.insert(pd.SId);
  }

  // if (_are_fib_data_loaded())
  // {
    services.reserve(mpFibConfigFig1->serviceLabel_To_SId_SCIdS_Map.size());
    for (const auto& [serviceLabel, SId_SCIdS] : mpFibConfigFig1->serviceLabel_To_SId_SCIdS_Map)
    {
      if (SId_SCIdS.SCIdS <= 0) // avoid using listing secondary subservices (negative SCIdS means "not specified")
      {
        const auto* pFig0s2 = mpFibConfigFig0Curr->get_Fig0s2_BasicService_ServiceCompDef_of_SId_TMId(SId_SCIdS.SId, ETMId::StreamModeAudio);
        SServiceId ed;
        ed.isAudioChannel = pFig0s2 != nullptr; // else is a primary data service
        ed.hasSpiEpgData = spiSIds.contains(SId_SCIdS.SId);
        ed.serviceLabel = serviceLabel;
        ed.SId = SId_SCIdS.SId;
        services.emplace_back(ed);
      }
    }
  // }
  // else
  // {
  //   qWarning() << "Fib data not loaded yet";
  // }

  return services;
}

QString FibDecoder::get_service_label_from_SId_SCIdS(const u32 iSId, const i32 iSCIdS) const
{
  QMutexLocker lock(&mMutex);
  const auto* const pFig1s4 = mpFibConfigFig1->get_Fig1s4_ServiceComponentLabel_of_SId_SCIdS(iSId, iSCIdS);

  if (pFig1s4 == nullptr)
  {
    qWarning() << "SId" << iSId << "and SCIdS" << iSCIdS << "in FIG 1/4 not found";
    return {};
  }

  return pFig1s4->Name;
}

void FibDecoder::get_SId_SCIdS_from_service_label(const QString& iServiceLabel, u32& oSId, i32& oSCIdS) const
{
  QMutexLocker lock(&mMutex);
  const FibConfigFig1::SSId_SCIdS* pSId_SCIdS = mpFibConfigFig1->get_SId_SCIdS_from_service_label(iServiceLabel);

  if (pSId_SCIdS == nullptr || pSId_SCIdS->SId == 0)
  {
    oSId = 0;
    oSCIdS = 0;
  }
  else
  {
    oSId = pSId_SCIdS->SId;
    oSCIdS = pSId_SCIdS->SCIdS;  // SCIdS may be negative, check if this works
  }
}

i32 FibDecoder::get_EId() const
{
  QMutexLocker lock(&mMutex);
  if (!mpFibConfigFig1->Fig1s0_EnsembleLabelVec.empty())
  {
    return mpFibConfigFig1->Fig1s0_EnsembleLabelVec[0].EId;
  }

  return 0;
}

QString FibDecoder::get_ensemble_name() const
{
  QMutexLocker lock(&mMutex);
  if (!mpFibConfigFig1->Fig1s0_EnsembleLabelVec.empty())
  {
    return mpFibConfigFig1->Fig1s0_EnsembleLabelVec[0].Name;
  }

  return " ";
}

std::vector<i8> FibDecoder::get_sub_channel_id_list() const
{
  std::vector<i8> subChannels(mpFibConfigFig0Curr->Fig0s1_BasicSubChannelOrganizationVec.size());

  for (size_t i = 0; i < mpFibConfigFig0Curr->Fig0s1_BasicSubChannelOrganizationVec.size(); ++i)
  {
    subChannels[i] = mpFibConfigFig0Curr->Fig0s1_BasicSubChannelOrganizationVec[i].SubChId;
  }

  return subChannels;
}

i32 FibDecoder::get_cif_count() const
{
  QMutexLocker lock(&mMutex);
  return mCifCount;
}

void FibDecoder::get_cif_count(i16* h, i16* l) const
{
  QMutexLocker lock(&mMutex);
  *h = mCifCount_hi;
  *l = mCifCount_lo;
}

u8 FibDecoder::get_ecc() const
{
  QMutexLocker lock(&mMutex);
  if (const auto* const pFig0s9 = mpFibConfigFig0Curr->get_Fig0s9_CountryLtoInterTab();
      pFig0s9 != nullptr)
  {
    return pFig0s9->Ensemble_ECC;
  }
  return 0;
}


u32 FibDecoder::get_mod_julian_date() const
{
  QMutexLocker lock(&mMutex);
  return mModJulianDate;
}

void FibDecoder::get_sub_channel_info(SChannelData* d, const i32 iSubChId) const
{
  QMutexLocker lock(&mMutex);

  static constexpr FibConfigFig0::SFig0s1_BasicSubChannelOrganization emptySubChannel{};

  const auto* const pFig0s1 = mpFibConfigFig0Curr->get_Fig0s1_BasicSubChannelOrganization_of_SubChId(iSubChId);

  d->in_use = pFig0s1 != nullptr;

  const auto& scd = d->in_use ? *pFig0s1 : emptySubChannel;

  d->id = scd.SubChId;
  d->start_cu = scd.StartAddr;
  d->protlev = scd.ProtectionLevel;
  d->size = scd.SubChannelSize;
  d->bitrate = scd.BitRate;
  d->uepFlag = scd.ShortForm;
}

bool FibDecoder::_extract_character_set_label(FibConfigFig1::SFig1_DataField& oFig1DF, const u8* const d, const i16 iLabelOffs) const
{
  oFig1DF.Charset = getBits_4(d, 8);

  if (!is_charset_valid((ECharacterSet)oFig1DF.Charset))
  {
    qCritical() << "invalid character set" << (int)oFig1DF.Charset;
    return false;
  }

  char label[17];
  label[16] = 0;

  for (i32 i = 0; i < 16; i++)
  {
    label[i] = getBits_8(d, iLabelOffs + 8 * i);
  }

  oFig1DF.CharFlagField = getBits(d, iLabelOffs + 16 * 8, 16);
  const ECharacterSet charset = (ECharacterSet)oFig1DF.Charset;
  oFig1DF.Name = to_QString_using_charset(label, charset, charset == ECharacterSet::UnicodeUcs2 ? 16 : -1); // UCS-2 contains null bytes within the text
  oFig1DF.Name.resize(16, ' '); // fill up to 16 spaces

  // retrieve short name
  oFig1DF.NameShort.reserve(8);
  for (u16 bitIdx = 0; bitIdx < 16; ++bitIdx)
  {
    if (oFig1DF.CharFlagField & (1 << (15 - bitIdx)))
    {
      oFig1DF.NameShort.push_back(oFig1DF.Name[bitIdx]);
    }
  }
  oFig1DF.NameShort.resize(8, ' '); // fill up to 8 spaces

  return true;
}

void FibDecoder::_retrigger_timer_data_loaded_fast(const char* const iCallerName)
{
  // evaluate maximum time difference between calls to check whether the empiric time cMaxFibLoadingTimeFast_ms is high enough
  const std::chrono::time_point currTimePoint = std::chrono::system_clock::now(); // see issue https://github.com/tomneda/DABstar/issues/99
  const auto diff = std::chrono::duration_cast<std::chrono::milliseconds>(currTimePoint - mLastTimePoint);
  constexpr std::chrono::time_point<std::chrono::system_clock> cBaseVal{};
  if (mLastTimePoint > cBaseVal && diff > mDiffTimeMax) mDiffTimeMax = diff;
  mLastTimePoint = currTimePoint;
  // qInfo() << "Fast caller" << iCallerName << "Time elapsed [ms]" << diff.count() << "Diff Max" << mDiffMaxFast.count();

  if (mFibLoadingState >= EFibLoadingState::S4_FullyPacketDataLoaded)
  {
    qInfo() << "FIB data collection were already finished for" << iCallerName << ", diff time to last [ms]" << diff.count() << ", max needed time [ms]" << mDiffTimeMax.count() << "-> reload data";
    mFibLoadingState = EFibLoadingState::S5_DeferredDataLoaded;
    emit signal_fib_loaded_state(EFibLoadingState::S5_DeferredDataLoaded);
    return;
  }

  // mpTimerDataLoaded->start() must be called that way as it is a different thread without event-loop which is calling
  QMetaObject::invokeMethod(mpTimerDataConsistencyCheck, qOverload<>(&QTimer::start), Qt::QueuedConnection);
  QMetaObject::invokeMethod(mpTimerCheckStateAndPrintFigs, qOverload<>(&QTimer::start), Qt::QueuedConnection); // retrigger also slow timer as it must always come at last
}

void FibDecoder::_retrigger_timer_data_loaded_slow(const char* const iCallerName)
{
  _retrigger_timer_data_loaded_fast(iCallerName);
}

// For already known data whose content has changed. This is a normal process while receiving, so it neither delays the loading of the FIB data
// nor is it considered in the measured loading time. While loading, the new content is read anyway with the next loading state.
void FibDecoder::_report_changed_data(const char* const iCallerName)
{
  if (mFibLoadingState < EFibLoadingState::S4_FullyPacketDataLoaded)
  {
    return;
  }

  qDebug() << "FIB data changed for" << iCallerName;
  mFibLoadingState = EFibLoadingState::S5_DeferredDataLoaded;
  emit signal_fib_loaded_state(EFibLoadingState::S5_DeferredDataLoaded);
}

void FibDecoder::_process_fast_audio_selection()
{
  assert(mSIdForFastAudioSelection > 0);
  if (const auto* const pFig0s2 = mpFibConfigFig0Curr->get_Fig0s2_BasicService_ServiceCompDef_of_SId_TMId(mSIdForFastAudioSelection, ETMId::StreamModeAudio);
      pFig0s2 != nullptr)
  {
    if (const auto* const pFig0s1 = mpFibConfigFig0Curr->get_Fig0s1_BasicSubChannelOrganization_of_SubChId(pFig0s2->ServiceComp_C.TMId00.SubChId);
        pFig0s1 != nullptr)
    {
      qDebug() << "Fast audio selection for SId" << hex_str(mSIdForFastAudioSelection) << "successful";
      mSIdForFastAudioSelection = 0;

      if (mFibLoadingState < EFibLoadingState::S1_FastAudioDataLoaded) // emit only a higher state as before except of the deferred data
      {
        mFibLoadingState = EFibLoadingState::S1_FastAudioDataLoaded;
        emit signal_fib_loaded_state(EFibLoadingState::S1_FastAudioDataLoaded);
      }
    }
  }
}

bool FibDecoder::_check_audio_data_completeness() const
{
  qDebug() << "Check audio data completeness with" << mpFibConfigFig0Curr->Fig0s2_BasicService_ServiceCompDefVec.size() << "FIG0/2 elements";

  if (mFibLoadingState != EFibLoadingState::S2_PrimaryBaseDataLoaded)
  {
    qCritical() << "Wrong expected state for audio data:" << (int)mFibLoadingState;
    return false;
  }

  bool audioDataFound = false; // we expect always audio data

  // In the case, not all FIG0/2 where loaded a wrong decision could be made here.
  // The information form FIG 0/7 would help here but they are seldom transferred.
  for (const auto& fig0s2 : mpFibConfigFig0Curr->Fig0s2_BasicService_ServiceCompDefVec)
  {
    if (fig0s2.ServiceComp_C.TMId == ETMId::StreamModeAudio) // maybe flag also already made positive checks
    {
      audioDataFound = true;
      if (!_get_data_for_audio_service(fig0s2, nullptr))
      {
        qWarning().noquote() << " --> Some audio FIG data for SId" << hex_str(fig0s2.get_SId()) << "missing";
        return false;
      }
    }
  }

  if (!audioDataFound)
  {
    qWarning() << " --> no Audio FIG2/0 data found";
    return false;
  }

  qDebug() << " --> Audio data complete";
  return true;
}

bool FibDecoder::_check_packet_data_completeness() const
{
  qDebug() << "Check packet data completeness";

  if (mFibLoadingState != EFibLoadingState::S3_FullyAudioDataLoaded)
  {
    qCritical() << "Wrong expected state for packet data:" << (int)mFibLoadingState;
    return false;
  }

  // In the case, not all FIG0/2 where loaded a wrong decision could be made here.
  // The information form FIG 0/7 would help here but they are seldom transferred.
  for (const auto& fig0s2 : mpFibConfigFig0Curr->Fig0s2_BasicService_ServiceCompDefVec)
  {
    if (fig0s2.ServiceComp_C.TMId == ETMId::PacketModeData) // maybe flag also already made positive checks
    {
      for (i16 compIdx = 0; compIdx < fig0s2.NumServiceComp; ++compIdx)
      {
        if (!_get_data_for_packet_service(fig0s2, compIdx, nullptr))
        {
          qDebug().noquote() << " --> Some packet FIG data for SId" << hex_str(fig0s2.get_SId()) << "and compIdx" << compIdx << "missing";
          return false;
        }
      }
    }
  }
  qDebug() << " --> Packet data complete";
  return true;
}

void FibDecoder::_slot_timer_data_consistency_check()
{
  // Triggering this methode means only that FIG 0/1 and FIG 0/2 data are (very likely) fully loaded
  // This timer timeout happens again as still data loaded by FIG 1/1 until state >= S3_FullyAudioDataLoaded is reached
  QMutexLocker lock(&mMutex);

  if (mFibLoadingState <= EFibLoadingState::S2_PrimaryBaseDataLoaded) // == repeated calls must be possible
  {
    // Change the internal state to signal the loaded FIG 0/1 and FIG 0/2 data
    mFibLoadingState = EFibLoadingState::S2_PrimaryBaseDataLoaded;

    // ... but only trigger the next state via callback if FIG 1/1 data are loaded
    if (_check_audio_data_completeness())
    {
      mFibLoadingState = EFibLoadingState::S3_FullyAudioDataLoaded;
      emit signal_fib_loaded_state(EFibLoadingState::S3_FullyAudioDataLoaded);
    }
  }

  if (mFibLoadingState == EFibLoadingState::S3_FullyAudioDataLoaded) // == repeated calls must be possible
  {
    // FIG 0/1 and FIG 0/2 data should be surely loaded here
    if (_check_packet_data_completeness())
    {
      mFibLoadingState = EFibLoadingState::S4_FullyPacketDataLoaded;

      // There is no more data expected, so print FIG content and statistics
      if constexpr (cShowFigDataOverview || cShowFigDataStatistics)
      {
        qInfo() << "Printing FIG data overview and statistics in" << cCheckStateAndPrintFigs_ms << "ms";
        mpTimerCheckStateAndPrintFigs->start(); // must be shown deferred because still repetition data are collected
      }
      emit signal_fib_loaded_state(EFibLoadingState::S4_FullyPacketDataLoaded);
    }
  }
}

void FibDecoder::_slot_timer_check_state_and_print_FIGs()
{
  if constexpr (cShowFigDataOverview || cShowFigDataStatistics)
  {
    constexpr bool cCollectStatisticsOnly = !cShowFigDataOverview;

    const FibHelper::TTP& ctp = mFirstFigTimePoint;
    const FibHelper::TTP ctpNow = TCT::now();
    SStatistic statFig0s1(ctp);
    SStatistic statFig0s2(ctp);
    SStatistic statFig0s3(ctp);
    SStatistic statFig0s5(ctp);
    SStatistic statFig0s7(ctp);
    SStatistic statFig0s8(ctp);
    SStatistic statFig0s9(ctp);
    SStatistic statFig0s13(ctp);
    SStatistic statFig0s14(ctp);
    SStatistic statFig0s17(ctp);
    SStatistic statFig0s18(ctp);
    SStatistic statFig1s0(ctp);
    SStatistic statFig1s1(ctp);
    SStatistic statFig1s4(ctp);
    SStatistic statFig1s5(ctp);

    qInfo();
    qInfo() << "----- FIG contents" << (mpFibConfigFig1->Fig1s0_EnsembleLabelVec.empty() ? " (no ensemble label loaded)" : mpFibConfigFig1->Fig1s0_EnsembleLabelVec[0].Name.trimmed()) << "-----";

    mpFibConfigFig0Curr->print_Fig0s1_BasicSubChannelOrganization(statFig0s1, cCollectStatisticsOnly);
    mpFibConfigFig0Curr->print_Fig0s2_BasicService_ServiceCompDef(statFig0s2, cCollectStatisticsOnly);
    mpFibConfigFig0Curr->print_Fig0s3_ServiceComponentPacketMode(statFig0s3, cCollectStatisticsOnly);
    mpFibConfigFig0Curr->print_Fig0s5_ServiceComponentLanguage(statFig0s5, cCollectStatisticsOnly);
    mpFibConfigFig0Curr->print_Fig0s7_ConfigurationInformation(statFig0s7, cCollectStatisticsOnly);
    mpFibConfigFig0Curr->print_Fig0s8_ServiceCompGlobalDef(statFig0s8, cCollectStatisticsOnly);
    mpFibConfigFig0Curr->print_Fig0s9_CountryLtoInterTab(statFig0s9, cCollectStatisticsOnly);
    mpFibConfigFig0Curr->print_Fig0s13_UserApplicationInformation(statFig0s13, cCollectStatisticsOnly);
    mpFibConfigFig0Curr->print_Fig0s14_SubChannelOrganization(statFig0s14, cCollectStatisticsOnly);
    mpFibConfigFig0Curr->print_Fig0s17_ProgrammeType(statFig0s17, cCollectStatisticsOnly);
    mpFibConfigFig0Curr->print_Fig0s18_AnnouncementSupport(statFig0s18, cCollectStatisticsOnly);
    mpFibConfigFig1->print_Fig1s0_EnsembleLabel(statFig1s0, cCollectStatisticsOnly);
    mpFibConfigFig1->print_Fig1s1_ProgrammeServiceLabelVec(statFig1s1, cCollectStatisticsOnly);
    mpFibConfigFig1->print_Fig1s4_ServiceComponentLabel(statFig1s4, cCollectStatisticsOnly);
    mpFibConfigFig1->print_Fig1s5_DataServiceLabel(statFig1s5, cCollectStatisticsOnly);

    if constexpr (cShowFigDataStatistics)
    {
      qInfo();
      qInfo().noquote() << "----- FIG storage time statistic -----";
      qInfo().noquote() << print_statistic_header();
      qInfo() << "Runtime since first FIB processed:" << std::chrono::duration_cast<std::chrono::milliseconds>(ctpNow - ctp).count() << "ms";
      qInfo().noquote() << "Fig0/ 1:" << print_statistic(statFig0s1);
      qInfo().noquote() << "Fig0/ 2:" << print_statistic(statFig0s2);
      qInfo().noquote() << "Fig0/ 3:" << print_statistic(statFig0s3);
      qInfo().noquote() << "Fig0/ 5:" << print_statistic(statFig0s5);
      qInfo().noquote() << "Fig0/ 7:" << print_statistic(statFig0s7);
      qInfo().noquote() << "Fig0/ 8:" << print_statistic(statFig0s8);
      qInfo().noquote() << "Fig0/ 9:" << print_statistic(statFig0s9);
      qInfo().noquote() << "Fig0/13:" << print_statistic(statFig0s13);
      qInfo().noquote() << "Fig0/14:" << print_statistic(statFig0s14);
      qInfo().noquote() << "Fig0/17:" << print_statistic(statFig0s17);
      qInfo().noquote() << "Fig0/18:" << print_statistic(statFig0s18);
      qInfo().noquote() << "Fig1/ 0:" << print_statistic(statFig1s0);
      qInfo().noquote() << "Fig1/ 1:" << print_statistic(statFig1s1);
      qInfo().noquote() << "Fig1/ 4:" << print_statistic(statFig1s4);
      qInfo().noquote() << "Fig1/ 5:" << print_statistic(statFig1s5);
    }

    // show not handled FIGs
    for (const auto& extension: mUnhandledFig0Set)
    {
      qDebug().noquote() << QSL("FIG 0/%1 not handled").arg(extension);
    }

    for (const auto& extension: mUnhandledFig1Set)
    {
      qDebug().noquote() << QSL("FIG 1/%1 not handled").arg(extension);
    }
  }

  if (mFibLoadingState < EFibLoadingState::S3_FullyAudioDataLoaded)
  {
    qWarning() << "Audio FIG data seems inconsistent or not complete. Trying to activate at least the remaining audio services...";
    mFibLoadingState = EFibLoadingState::S3_FullyAudioDataLoaded;
    emit signal_fib_loaded_state(EFibLoadingState::S3_FullyAudioDataLoaded);
  }

  if (mFibLoadingState < EFibLoadingState::S4_FullyPacketDataLoaded)
  {
    qWarning() << "Packet FIG data seems inconsistent or not complete. Trying to activate the remaining packet services...";
    mFibLoadingState = EFibLoadingState::S4_FullyPacketDataLoaded;
    emit signal_fib_loaded_state(EFibLoadingState::S4_FullyPacketDataLoaded);
  }
}

FibDecoder::SFigHeader FibDecoder::_get_fig_header(const u8* const d) const
{
  SFigHeader header;
  header.Length  = getBits_5(d,  3); // FIG header length in bytes, the flags below are already included in the header length

  header.CN_Flag = getBits_1(d,  8); // (Current/Next) this 1-bit flag shall indicate one of two situations, according to the Extension, as follows:
                                     //     a) MCI - the type 0 field applies to the current or the next version of the multiplex configuration, as follows:
                                     //          0: current configuration;  1: next configuration.
                                     //     b) SIV - the type 0 field carries information for a database.
                                     // used in FIG type 0 extensions: 1, 2, 3, 4, (6), 7, 8, 13, 14, (21), (24)   ()==SIV, else MCI

  header.OE_Flag = getBits_1(d,  9); // (Other Ensemble) this 1-bit flag shall indicate, according to the Extension, whether the information is related to this or another ensemble, as follows:
                                     //     0: this ensemble; 1: other ensemble (or FM or AM or DRM service).
                                     // used in FIG type 0 extensions: 21

  header.PD_Flag = getBits_1(d, 10); // (Programme/Data) this 1-bit flag shall indicate, according to the Extension, whether the Service Identifiers (SIds) are in the 16-bit or 32-bit format, as follows:
                                     //     0: 16-bit SId, used for programme services;  1: 32-bit SId, used for data services.
                                     //     When the P/D flag is not used, the Service Identifier (SId) takes the 16-bit format.
                                     //     NOTE:  16-bit and 32-bit Service Identifiers may not be mixed in the same type 0 field.
                                     // used in FIG type 0 extensions: 2, 6, 8, 13, 20, 24
  return header; // should be "moved"
}
