#include "fib_decoder.h"
#include "dab_tables.h"
#include "band_handler.h"
#include "gui_helpers.h"
#include <QTextStream>
#include <QDebug>

template<typename T> inline QString hex_str(const T iVal) { return QSL("0x%1").arg(iVal, 0, 16); }
template<typename T> inline QString dec_hex_str(const T iVal) { return QSL("%1/0x%2").arg(iVal).arg(iVal, 0, 16); }

QStringList FibDecoder::get_fib_content_str_list(i32& oNumCols) const
{
  QMutexLocker lock(&mMutex);
  oNumCols = 16; // maximum necessary columns to print following content
  
  /*
   * Meaning of the first letter (for colorization):
   * C: Caption
   * H: Header
   * E: Empty Line
   * D: Data
   * S: Data of an audio service (same color as D, can be selected in the FIB window)
   * I: Information
   */
  QStringList out;

  out << QSL("H;EnsembleLabel;ShortEnsLabel;EId;ECC;LTO [h];AlarmAnnounce;NumServices;ConfigCount");
  for (const auto& fig1s0 : mpFibConfigFig1->Fig1s0_EnsembleLabelVec) // should only have one element
  {
    out << QSL("D;") + fig1s0.Name + ";" + fig1s0.NameShort + ";" + hex_str(fig1s0.EId) + ";" + _get_ensemble_addon_str();
  }

  out << QSL("E"); // empty line
  out << QSL("C;Audio services:");
  out << QSL("H;ServiceLabel;ShortServLabel;ServiceId;SubChannel;StartAddr [CU];Length [CU];Protection;CodeRate;BitRate [kbps];DabType;Language;ProgramType;Announcements;X-PAD Apps;FM;Other DAB Ensembles");

  for (const auto& fig0s2 : mpFibConfigFig0Curr->Fig0s2_BasicService_ServiceCompDefVec)
  {
    if (fig0s2.ServiceComp_C.TMId == ETMId::StreamModeAudio) // skip non-audio elements
    {
      out << QSL("S;") + _get_audio_data_str(fig0s2);
    }
  }

  out << QSL("E"); // empty line
  out << QSL("C;Primary data services:");
  out << QSL("H;ServiceLabel;ShortServLabel;ServiceId;SubChannel;StartAddr [CU];Length [CU];Protection;CodeRate;FEC_Scheme;PacketAddr;DSCTy;AppType");

  for (const auto& fig0s2 : mpFibConfigFig0Curr->Fig0s2_BasicService_ServiceCompDefVec)
  {
    if (fig0s2.ServiceComp_C.TMId == ETMId::PacketModeData && fig0s2.PD_Flag == 1) // choose primary packet data elements
    {
      out << QSL("D;") + _get_packet_data_str(fig0s2);
    }
  }

  out << QSL("E"); // empty line
  out << QSL("C;Secondary data services:");
  out << QSL("H;ServiceLabel;ShortServLabel;ServiceId;SubChannel;StartAddr [CU];Length [CU];Protection;CodeRate;FEC_Scheme;PacketAddr;DSCTy;AppType");

  for (const auto& fig0s2 : mpFibConfigFig0Curr->Fig0s2_BasicService_ServiceCompDefVec)
  {
    if (fig0s2.ServiceComp_C.TMId == ETMId::PacketModeData && fig0s2.PD_Flag == 0) // choose secondary packet data elements
    {
      out << QSL("D;") + _get_packet_data_str(fig0s2);
    }
  }

  return out;
}

QString FibDecoder::_get_ensemble_addon_str() const
{
  QString str;
  QTextStream ts(&str);

  if (const auto* const pFig0s9 = mpFibConfigFig0Curr->get_Fig0s9_CountryLtoInterTab(); pFig0s9 != nullptr)
  {
    ts << hex_str(pFig0s9->Ensemble_ECC) << ";" << (pFig0s9->LTO_minutes >= 0 ? "+" : "") << pFig0s9->LTO_minutes / 60.0 << ";";
  }
  else
  {
    ts << "-;-;";
  }

  ts << (mFig0s0.AlarmFlag == 1 ? "yes" : "no") << ";";

  if (const auto* const pFig0s7 = mpFibConfigFig0Curr->get_Fig0s7_ConfigurationInformation(); pFig0s7 != nullptr)
  {
    ts << (i32)pFig0s7->NumServices << ";" << (i32)pFig0s7->Count;
  }
  else // is sent only by a few ensembles
  {
    ts << "-;-";
  }

  return str;
}

QString FibDecoder::_get_audio_data_str(const FibConfigFig0::SFig0s2_BasicService_ServiceCompDef& iFig0s2) const
{
  SAudioData ad;
  SAudioDataAddOns adao;
  if (!_get_data_for_audio_service(iFig0s2, &ad) || !_get_data_for_audio_service_addon(iFig0s2, &adao))
  {
    return QSL("-;-;-;-;-;-;-;-;-;-;-;-;-;-;-;-");
  }

  QString str;
  QTextStream ts(&str);

  ts << ad.serviceLabel << ";";
  ts << ad.serviceLabelShort << ";";
  ts << hex_str(ad.SId) << ";";
  ts << ad.SubChId << ";";
  ts << ad.CuStartAddr << ";";
  ts << ad.CuSize << ";";
  ts << getProtectionLevel(ad.shortForm, ad.protLevel) << ";";
  ts << getCodeRate(ad.shortForm, ad.protLevel) << ";";
  ts << ad.bitRate << ";";
  ts << dec_hex_str(ad.ASCTy) << (ad.ASCTy == 0x3F ? " (DAB+);" : " (DAB);");
  ts << (adao.language.has_value() ?getLanguage(adao.language.value()) : "-") << ";";
  ts << (adao.programType.has_value() ? QString::number(adao.programType.value()) + " (" + getProgramType(adao.programType.value()) + ")" : "-") << ";";
  ts << (adao.announcementSupportFlags.value_or(0) != 0 ? get_announcement_types_str(adao.announcementSupportFlags.value()) : "-") << ";";

  QStringList xpadApps;
  for (const auto& xua : _get_xpad_user_apps_of_audio_service(ad.SId))
  {
    const char* const pName = get_user_app_type_str(xua.UserAppType);
    xpadApps << (pName != nullptr ? QString(pName) : hex_str(xua.UserAppType));
  }
  ts << (xpadApps.isEmpty() ? "-" : xpadApps.join(", ")) << ";";

  ts << (!adao.fmInfo.isOnFm ? "-" : adao.fmInfo.frequencies_kHz.empty() ? "yes" : get_fm_frequencies_str(adao.fmInfo.frequencies_kHz)) << ";";
  ts << (adao.dabInfoVec.empty() ? "-" : BandHandler::get_dab_info_str(adao.dabInfoVec));

  return str;
}

QString FibDecoder::_get_packet_data_str(const FibConfigFig0::SFig0s2_BasicService_ServiceCompDef& iFig0s2) const
{
  SPacketData pd;
  if (!_get_data_for_packet_service(iFig0s2, 0, &pd))
  {
    return QSL("Inconsistent data;-;") + hex_str(iFig0s2.get_SId()) + QSL(";-;-;-;-;-;-;-;-;-;");
    // return "-;-;-;-;-;-;-;-;-;-;-;-;";
  }

  QString str;
  QTextStream ts(&str);

  ts << pd.serviceLabel << ";";
  ts << pd.serviceLabelShort << ";";
  ts << hex_str(pd.SId) << ";";
  ts << pd.SubChId << ";";
  ts << pd.CuStartAddr << ";";
  ts << pd.CuSize << ";";
  ts << getProtectionLevel(pd.shortForm, pd.protLevel) << ";";
  ts << getCodeRate(pd.shortForm, pd.protLevel) << ";";
  ts << QString::number(pd.FEC_scheme) << ";";
  ts << pd.PacketAddress << ";";

  assert(!pd.appTypeVec.empty()); // must have at least one element
  ts << pd.DSCTy << " (" << get_DSCTy_AppType(pd.DSCTy, pd.appTypeVec[0]) << ");";

  for (i16 i = 0; i < (i16)pd.appTypeVec.size(); ++i)
  {
    ts << dec_hex_str(pd.appTypeVec[i]);
    if (i < (i16)pd.appTypeVec.size() - 1)
    {
      ts << ",";
    }
  }

  return str;
}
