//
// Created by tomneda on 2025-10-24.
//
#include "dabradio.h"
#include "ui_dabradio.h"
#include "service_list_handler.h"
#include "setting_helper.h"
#include "techdata.h"
#include "itu_regions.h"
#include "copyright_info.h"
#include "appversion.h"
#include "map_viewer.h"
#include "spectrum_viewer.h"
#include "cir_viewer.h"
#include "epg_manager.h"
#include "deep_scan_collector.h"
#include "epg_viewer.h"
#include "epg_cache.h"
#include <QTimeZone>
#include "configuration.h"
#include <QMenu>
#include "gui_helpers.h"
#include "audio_manager.h"
#include "level_meter.h"
#include "mot_content_types.h"
#include "mot_slide_progress.h"
#include "window_visibility_watcher.h"
#include "qt_compat.h"
#include "path_elider.h"
#include <QDialog>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <QDialogButtonBox>
#include <QDir>
#include <QProxyStyle>
#include <QLocale>
#include <QTextDocument>
#include <array>
#include <cmath>

namespace
{
// rich text of the clock label in the header: large time above a smaller, muted date line
QString make_clock_html(const QString& iTime, const QString& iDate, const bool iIsUtc, const bool iValid)
{
  const QString timeColor = iValid ? QSL("#e8eaed") : QSL("#5f6368");
  const QString dateColor = iValid ? QSL("#9aa0a6") : QSL("#5f6368");

  QString html = QSL("<div style=\"font-size:16pt; font-weight:700; color:%1;\">%2").arg(timeColor, iTime);

  if (iIsUtc)
  {
    html += QSL("<span style=\"font-size:8pt; font-weight:400; color:%1;\"> UTC</span>").arg(dateColor);
  }

  html += QSL("</div><div style=\"font-size:9pt; color:%1;\">%2</div>").arg(dateColor, iDate.toHtmlEscaped());
  return html;
}

// ISO date with localized short weekday name, e.g. "So., 2026-11-22"
QString make_date_str(const QLocale& iLocale, const QDate& iDate)
{
  return iLocale.dayName(iDate.dayOfWeek(), QLocale::ShortFormat) + QSL(", ") + iDate.toString(QSL("yyyy-MM-dd"));
}
} // namespace

template<typename T>
void DabRadio::_add_status_label_elem(StatusInfoElem<T>& ioElem, const u32 iColor, const QString& iName, const QString& iToolTip, QGridLayout* const iopLayout,
                                      const i32 iRow, const i32 iCol)
{
  iopLayout->addWidget(_create_status_label_elem(ioElem, iColor, iName, iToolTip), iRow, iCol, Qt::AlignLeft);
}

template<typename T>
QLabel* DabRadio::_create_status_label_elem(StatusInfoElem<T>& ioElem, const u32 iColor, const QString& iName, const QString& iToolTip)
{
  ioElem.colorOn = iColor;
  ioElem.colorOff = 0x5A5A5A; // color of the inactive ("disabled") indicators, still readable on the dark card background

  // invalidate cache
  if constexpr (std::is_same_v<T, const char*>)
    ioElem.value = nullptr;
  else
    ioElem.value = !T();

  ioElem.pLbl = new QLabel(this);

  ioElem.pLbl->setObjectName("lbl" + iName);
  ioElem.pLbl->setText(iName); // important for bool elements
  ioElem.pLbl->setToolTip(iToolTip);

  QFont font = ioElem.pLbl->font();
  font.setBold(true);
  // font.setWeight(QFont::Thin);
  ioElem.pLbl->setFont(font);
  ioElem.pLbl->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred); // do not take extra space, so the gaps between the labels keep equal

  return ioElem.pLbl;
}

template<typename T>
void DabRadio::_set_status_info_status(StatusInfoElem<T>& iElem, T const iValue) const
{
  if constexpr (std::is_same_v<T, const char*>)
  {
    if (iValue == nullptr)
    {
      iElem.pLbl->setStyleSheet("QLabel { color: " + iElem.colorOff.name() + " }");
      iElem.pLbl->setText("--- --- ---");
    }
    else
    {
      iElem.pLbl->setStyleSheet("QLabel { color: " + iElem.colorOn.name() + " }");
      iElem.pLbl->setText(iValue);
    }
  }
  else if constexpr (std::is_same_v<T, bool>)
  {
    if (iElem.value != iValue)
    {
      iElem.value = iValue;
      _apply_status_info_color(iElem);
    }
  }
  else if (iElem.value != iValue)
  {
    iElem.value = iValue;
    iElem.pLbl->setStyleSheet(iElem.value ? "QLabel { color: " + iElem.colorOn.name() + " }"
                                          : "QLabel { color: " + iElem.colorOff.name() + " }");

    // trick a bit: i32 are bit rates, u32 are sample rates
    if constexpr (std::is_same_v<T, i32>)
    {
      if (iElem.value == 0)
      {
        iElem.pLbl->setText("-- kbps"); // not clean to place the unit here but it is the only one yet
      }
      else
      {
        iElem.pLbl->setText(QString::number(iValue) + " kbps"); // not clean to place the unit here but it is the only one yet
      }
    }
    else if constexpr (std::is_same_v<T, u32>)
    {
      if (iElem.value == 0)
      {
        iElem.pLbl->setText("-- kSps"); // not clean to place the unit here but it is the only one yet
      }
      else
      {
        iElem.pLbl->setText(QString::number(iValue) + " kSps"); // not clean to place the unit here but it is the only one yet
      }
    }
  }
}

void DabRadio::_set_status_info_available(StatusInfoElem<bool>& ioElem, const bool iAvailable) const
{
  if (ioElem.available != iAvailable)
  {
    ioElem.available = iAvailable;
    _apply_status_info_color(ioElem);
  }
}

void DabRadio::_apply_status_info_color(const StatusInfoElem<bool>& iElem) const
{
  const QColor& color = (iElem.available != iElem.value ? iElem.colorOn : iElem.colorOff); // available inverts the activity (router LED style)
  iElem.pLbl->setStyleSheet("QLabel { color: " + color.name() + " }");
}

template void DabRadio::_set_status_info_status<bool>(StatusInfoElem<bool>&, bool) const;
template void DabRadio::_set_status_info_status<u32>(StatusInfoElem<u32>&, u32) const;
template void DabRadio::_set_status_info_status<i32>(StatusInfoElem<i32>&, i32) const;
template void DabRadio::_set_status_info_status<const char*>(StatusInfoElem<const char*>&, const char* const) const;

void DabRadio::_reset_status_info(StatusInfo& ioStatusInfo) const
{
  _set_status_info_status(ioStatusInfo.InpBitRate, (i32)0);
  _set_status_info_status(ioStatusInfo.ProtLevel, (const char*)nullptr);
  _set_status_info_status(ioStatusInfo.AudioStandard, (const char*)nullptr);
  _set_status_info_status(ioStatusInfo.OutSampRate, (u32)0);
  _set_status_info_status(ioStatusInfo.Stereo, false);
  _set_status_info_status(ioStatusInfo.SLS, false);
  _set_status_info_available(ioStatusInfo.SLS, false);
  _set_status_info_status(ioStatusInfo.TP, false);
  _set_status_info_status(ioStatusInfo.SBR, false);
  _set_status_info_status(ioStatusInfo.PS, false);
  _set_status_info_status(ioStatusInfo.Drc, false);
  _set_status_info_status(ioStatusInfo.DlPlus, false); // a still running activity timer only switches off the light, so it can keep running
  _set_status_info_available(ioStatusInfo.DlPlus, false);
  _set_status_info_status(ioStatusInfo.Journaline, false);
  _set_status_info_available(ioStatusInfo.Journaline, false);
  _set_status_info_status(ioStatusInfo.Announce, false);
  _set_alt_status_info(ioStatusInfo, {}, {});
}

void DabRadio::_set_alt_status_info(StatusInfo& ioStatusInfo, const SFmInfo& iFmInfo, const std::vector<SDabInfo>& iDabInfoVec) const
{
  _set_status_info_status(ioStatusInfo.Alt, iFmInfo.isOnFm || !iDabInfoVec.empty());

  QString toolTip = tr("<b>ALT (Alternatives)</b><br>lit: the service is transmitted on FM or in other DAB ensembles too.<br>Only some ensembles send this information.");
  if (!iFmInfo.frequencies_kHz.empty())
  {
    toolTip += QSL("<br><br>") + tr("FM frequencies (not all of them may be receivable at your location):") + QSL("<br><b>") + get_fm_frequencies_str(iFmInfo.frequencies_kHz) + QSL("</b>");
  }
  else if (iFmInfo.isOnFm)
  {
    toolTip += QSL("<br><br>") + tr("The service is transmitted on FM too, but the broadcaster sends no FM frequencies.");
  }

  if (!iDabInfoVec.empty())
  {
    toolTip += QSL("<br><br>") + tr("Other DAB ensembles (channel, or EId if no frequency is sent; not all of them may be receivable at your location):") + QSL("<br><b>") + BandHandler::get_dab_info_str(iDabInfoVec) + QSL("</b>");
  }
  ioStatusInfo.Alt.pLbl->setToolTip(toolTip);
}

void DabRadio::_initialize_traffic_lights() const
{
  // Update interval evaluation and timeout configuration:
  // -----------------------------------------------------------------------------------------------------------------
  // Indicator         | Update Source                     | Nominal Interval     | Max Interval / Jitter      | Timeout
  // ------------------+-----------------------------------+----------------------+----------------------------+--------
  // ui->tlFicError    | FicDecoder (signal_fic_status)    | 960 ms (10 frames)   | ~1050 - 1300 ms (drop/jit) | 3000 ms
  // ui->tlAudioBuffer | AudioManager (signal_audio_buffer)| 20 - 120 ms (AU)     | ~150 - 240 ms (concealment)| 3000 ms
  // ui->tlRsCrcError  | Mp4Processor (signal_show_rs)     | 1000 - 4000 ms       | ~4080 - 6000 ms (<=24kbps) | 6000 ms
  // ui->tlFrameError  | Mp4Processor / Mp2Processor       | 3000 ms DAB+ (25 sf) | ~3000 - 4500 ms (drop/jit) | 6000 ms
  //                   |                                   | 600 - 1200 ms MP2    |                            |
  // ui->tlAacError    | Mp4Processor (signal_show_aac)    | 520 - 1560 ms (26 AU)| ~3000 - 5000 ms (CRC errs) | 6000 ms
  // ui->tlCoherent    | OfdmDecoder (signal_show_lcd_data)| ~500 - 600 ms        | ~600 - 700 ms (drop/jit)   | 3000 ms
  // -----------------------------------------------------------------------------------------------------------------
  ui->tlFicError->set_timeout(3000, TrafficLight::EStage::Off);    // make timeout bigger that the LED is not flickering while service change
  ui->tlAudioBuffer->set_timeout(3000, TrafficLight::EStage::Off);
  ui->tlRsCrcError->set_timeout(6000, TrafficLight::EStage::Off);
  ui->tlFrameError->set_timeout(6000, TrafficLight::EStage::Off);
  ui->tlAacError->set_timeout(6000, TrafficLight::EStage::Off);
  ui->tlCoherent->set_timeout(3000, TrafficLight::EStage::Off);
}

void DabRadio::_initialize_ui_elements()
{
  // handle device/file player radio button
  QButtonGroup* grpSLS = new QButtonGroup(this);
  grpSLS->addButton(ui->rbDevicePlayer, (int)EServiceListSrc::DEVICE_PLAYER);
  grpSLS->addButton(ui->rbFilePlayer, (int)EServiceListSrc::FILE_PLAYER);
  grpSLS->setExclusive(true);

  connect(grpSLS, &QButtonGroup::idClicked, this, &DabRadio::_slot_service_list_src_change);

  const i32 deviceFilePlayerId = Settings::Main::varDeviceFilePlayerId.read().toInt();
  ui->rbDevicePlayer->setChecked(deviceFilePlayerId == (int)EServiceListSrc::DEVICE_PLAYER);
  ui->rbFilePlayer->setChecked(deviceFilePlayerId == (int)EServiceListSrc::FILE_PLAYER);

  // setup styles and colors of controls
  ui->btnDeviceWidget->setStyleSheet(get_bg_style_sheet(0x38A8C0));    // cyan     — hardware device
  ui->btnTechDetails->setStyleSheet(get_bg_style_sheet(0xD8C040));     // yellow   — info panel
  ui->btnSpectrumScope->setStyleSheet(get_bg_style_sheet(0x9050C8));   // purple   — spectrum view
  ui->btnFib->setStyleSheet(get_bg_style_sheet(0xB84878));             // rose     — FIB data
  ui->btnTii->setStyleSheet(get_bg_style_sheet(0x6868A8));             // lavender — TII
  ui->btnCir->setStyleSheet(get_bg_style_sheet(0xB030A0));             // magenta  — CIR view
  ui->btnEnsembleList->setStyleSheet(get_bg_style_sheet(0x4848C8));    // indigo   — ensemble list
  ui->btnOpenSlsFolder->setStyleSheet(get_bg_style_sheet(0x1A5FB4));   // blue     — slide (SLS) folder (like the SLS indicator and the slide progress bar)
  ui->btnMap->setStyleSheet(get_bg_style_sheet(0x45bb24));             // green    — transmitter map
  ui->btnToggleMeterMode->setStyleSheet(get_bg_style_sheet(0x5060A0)); // slate blue — meter mode toggle
  ui->btnEpg->setStyleSheet(get_bg_style_sheet(cEpgColor));            // amber    — EPG (red if only outdated programmes are available)
  ui->btnJournaline->setStyleSheet(get_bg_style_sheet(cJournalineColor)); // coral    — Journaline
  ui->btnFilePlayPause->setStyleSheet(get_bg_style_sheet(0x3C9C64));   // jade     — file play/pause
  ui->btnFileFast->setStyleSheet(get_bg_style_sheet(0x3C9C64));        // jade     — fast file playback (orange while active)
  _set_dump_button_emphasized(ui->btnDumpRaw, false, cRawDumpColor);
  _set_dump_button_emphasized(ui->btnDumpEti, false, cEtiDumpColor);

  // show the same letter size on all text buttons (of the tool dock and the ensemble list button)
  const std::array<IndicatorButton*, 16> iconTextButtons{ui->btnDumpRaw, ui->btnDumpEti, ui->btnDumpFrame, ui->btnDumpAudio, ui->btnDlText,
                                                         ui->btnEpg, ui->btnJournaline, ui->btnOpenSlsFolder, ui->btnMap, ui->btnFib,
                                                         ui->btnTii, ui->btnCir, ui->btnTechDetails, ui->btnSpectrumScope, ui->btnDeviceWidget,
                                                         ui->btnEnsembleList};
  IndicatorButton::set_common_icon_text_scale(std::span(iconTextButtons));

  // EPG and JRN are only enabled if the according data is received
  ui->btnEpg->setEnabled(false);
  ui->btnJournaline->setEnabled(false);

  // no channel (DAB processor) is running yet
  _enable_ui_elements_for_safety(false);

  // ui->cmbDeviceSelect->setStyleSheet(get_combo_style_sheet(0x2E8EA3)); // cyan     — device (matches btnDeviceWidget)

  _set_map_button(EMapButtonState::Off);
  _initialize_file_player_bar();
  mpEpgMotHandler->slot_handle_slide_saving(mpConfig->cbSaveSlides->isChecked());

  const auto levelMeterMode = static_cast<ELevelMeterMode>(Settings::Main::varLevelMeterMode.read().toUInt());
  _set_level_meter_mode(levelMeterMode);
  _slot_update_audio_leveling_button(mpConfig->cbAudioLeveling->isChecked());
  _slot_update_audio_effects_button(mpConfig->cbAudioEffects->isChecked());

  _initialize_clock_label();
  _initialize_ensemble_labels();

  // set the (large) service label font in advance, as it determines the (fixed) window height
  QFont serviceNameFont = ui->lblServiceName->font();
  serviceNameFont.setPointSize(16);
  serviceNameFont.setBold(true);
  ui->lblServiceName->setStyleSheet("QLabel { color: lightblue; }");
  ui->lblServiceName->setFont(serviceNameFont);
  // an empty label is a bit lower than one with text, so keep the height with text, otherwise the window layout jumps
  ui->lblServiceName->setText(QSL("Xg"));
  ui->lblServiceName->setMinimumHeight(ui->lblServiceName->sizeHint().height());
  ui->lblServiceName->clear();

  // only the queued call will consider the button size
  invoke_method(this, &DabRadio::_slot_update_mute_state, Qt::QueuedConnection, false);
  QMetaObject::invokeMethod(this, &DabRadio::_slot_set_static_button_style, Qt::QueuedConnection);
}

void DabRadio::_initialize_indicator_buttons()
{
  const auto* watcherSpec = WindowVisibilityWatcher::bind(mpSpectrumViewer->get_widget(), ui->btnSpectrumScope);
  connect(watcherSpec, &WindowVisibilityWatcher::signal_visibility_changed, this, [this](bool visible) {
    if (!DabRadio::is_terminating() && !mSuppressVisibilityStore)
    {
      Settings::SpectrumViewer::varUiVisible.write(visible);
    }
  });

  const auto* watcherTech = WindowVisibilityWatcher::bind(mpTechDataWidget->get_widget(), ui->btnTechDetails);
  connect(watcherTech, &WindowVisibilityWatcher::signal_visibility_changed, [](bool visible) {
    if (!DabRadio::is_terminating())
    {
      Settings::TechDataViewer::varUiVisible.write(visible);
    }
  });

  const auto* watcherCir = WindowVisibilityWatcher::bind(mpCirViewer->get_widget(), ui->btnCir);
  connect(watcherCir, &WindowVisibilityWatcher::signal_visibility_changed, this, [this](bool visible) {
    if (!DabRadio::is_terminating())
    {
      if (mpDabProcessor) mpDabProcessor->activate_cir_viewer(visible);
      if (!mSuppressVisibilityStore) Settings::CirViewer::varUiVisible.write(visible);
    }
  });

  WindowVisibilityWatcher::bind(mpTiiManager->get_widget(), ui->btnTii);
  WindowVisibilityWatcher::bind(mpEnsembleList->get_widget(), ui->btnEnsembleList);
  WindowVisibilityWatcher::bind(mpConfig.get(), ui->btnConfig);

  mpDeviceWindowWatcher = WindowVisibilityWatcher::bind(mpInputDevice ? mpInputDevice->get_widget() : nullptr, ui->btnDeviceWidget);
  connect(mpDeviceWindowWatcher, &WindowVisibilityWatcher::signal_visibility_changed, [this](bool visible) {
    // Do not store the device visibility state for RTL-TCP device as it always opens at startup
    if (mpInputDevice != nullptr && mpInputDevice->should_be_visible())
    {
      return;
    }

    if (!DabRadio::is_terminating() && mpDeviceWindowWatcher != nullptr && mpDeviceWindowWatcher->get_target() != nullptr)
    {
      Settings::Main::varDeviceUiVisible.write(visible);
    }
  });

  mpFibWindowWatcher = WindowVisibilityWatcher::bind(mpFibContentTable ? mpFibContentTable->get_widget() : nullptr, ui->btnFib);
  connect(mpFibWindowWatcher, &WindowVisibilityWatcher::signal_visibility_changed, this, [this](bool visible) {
    if (!DabRadio::is_terminating() && !mFibTableClosedByApp)
    {
      Settings::FibContentViewer::varUiVisible.write(visible);
    }
  });
  mpJournalineWindowWatcher = WindowVisibilityWatcher::bind(nullptr, ui->btnJournaline);
}

void DabRadio::_initialize_status_info()
{
  const QString protLevToolTip = tr("<b>Protection level</b><br>") +
    R"(<table>)"
    R"( <thead>)"
    R"(  <tr><th>ProtLevel</th><th>CodeRate</th></tr>)"
    R"( </thead>)"
    R"( <tbody>)"
    R"(  <tr><td>EEP 1-A</td><td>1/4 (= 2/8)</td></tr>)"
    R"(  <tr><td>EEP 2-A</td><td>3/8 (= 3/8)</td></tr>)"
    R"(  <tr><td>EEP 3-A</td><td>1/2 (= 4/8)</td></tr>)"
    R"(  <tr><td>EEP 4-A</td><td>3/4 (= 6/8)</td></tr>)"
    R"(  <tr><td>EEP 1-B</td><td>4/9 (~ 7/16)</td></tr>)"
    R"(  <tr><td>EEP 2-B</td><td>4/7 (~ 9/16)</td></tr>)"
    R"(  <tr><td>EEP 3-B</td><td>4/6 (~ 11/16)</td></tr>)"
    R"(  <tr><td>EEP 4-B</td><td>4/5 (~ 13/16)</td></tr>)"
    R"(  <tr><td>UEP 1</td><td>1/3 (~ 5/15)</td></tr>)"
    R"(  <tr><td>UEP 2</td><td>2/5 (~ 6/15)</td></tr>)"
    R"(  <tr><td>UEP 3</td><td>1/2 (~ 8/15)</td></tr>)"
    R"(  <tr><td>UEP 4</td><td>3/5 (~ 9/15)</td></tr>)"
    R"(  <tr><td>UEP 5</td><td>3/4 (~ 11/15)</td></tr>)"
    R"( </tbody>)"
    R"(</table>)";

  // The indicators contain only capital letters, so the label height can be reduced to the cap height (plus a small margin)
  // instead of the full line height. This brings the rows of indicators closer together.
  constexpr i32 cCapMargin = 8;
  constexpr i32 cCapMarginServ = 2; // smaller margin for the service status lines in the "now playing" card

  // The service related indicators are placed in a 2x7 grid of the "now playing" card (two lines to save width, left aligned columns).
  // Each column holds indicators which belong together. Each column is as wide as its widest label and all columns have
  // the same gap in between, an additional empty column on the right takes the remaining width.
  // "kbps" and "kSps" have to be in the first line (see the compaction below).
  constexpr i32 cNumServCols = 8; // 7 used columns + 1 empty column
  QGridLayout* const pLayoutServ = ui->layoutServiceStatus;
  // sub-channel
  _add_status_label_elem(mStatusInfo.InpBitRate,    0x40c6db, "InpBitRate",    tr("<b>Input bit rate</b><br>bit rate of the audio service in kbps."), pLayoutServ, 0, 0);
  _add_status_label_elem(mStatusInfo.ProtLevel,     0x6AB45B, "ProtLevel",     protLevToolTip, pLayoutServ, 1, 0);
  // audio codec
  _add_status_label_elem(mStatusInfo.AudioStandard, 0xE07A58, "AudioStandard", tr("<b>Audio standard</b><br>used audio decoder standard (MP2 for DAB, AAC variants for DAB+)."), pLayoutServ, 0, 1);
  _add_status_label_elem(mStatusInfo.SBR,           0xf2c629, "SBR",           tr("<b>SBR (Spectral Band Replication)</b><br>lit: the HE-AAC bandwidth extension is used."), pLayoutServ, 1, 1);
  // stereo
  _add_status_label_elem(mStatusInfo.Stereo,        0xf2c629, "Stereo",        tr("<b>Stereo</b><br>lit: the audio is transmitted in stereo."), pLayoutServ, 0, 2);
  _add_status_label_elem(mStatusInfo.PS,            0xf2c629, "PS",            tr("<b>PS (Parametric Stereo)</b><br>lit: the HE-AAC v2 stereo extension is used."), pLayoutServ, 1, 2);
  // audio output
  _add_status_label_elem(mStatusInfo.OutSampRate,   0xE88AC8, "OutSampRate",   tr("<b>Output sample rate</b><br>sample rate of the decoded audio in kSps."), pLayoutServ, 0, 3);
  _add_status_label_elem(mStatusInfo.Drc,           0xf2c629, "DRC",           tr("<b>DRC (Dynamic Range Control)</b><br>lit: the broadcaster sends DRC data<br>(DAB+: in the AAC stream, only detectable with the FDK-AAC decoder and if a reference level or presentation mode is sent too; DAB: in the F-PAD).<br>The DRC data are not applied to the audio yet."), pLayoutServ, 1, 3);
  // traffic
  _add_status_label_elem(mStatusInfo.TP,            0xf2c629, "TP",            tr("<b>TP (Traffic Programme)</b><br>the service supports road traffic announcements."), pLayoutServ, 0, 4);
  _add_status_label_elem(mStatusInfo.Announce,      0xf2c629, "ANN",           tr("<b>ANN (Announcement)</b><br>lit: the service currently broadcasts an announcement (e.g. traffic or news).<br>The type of the announcement is shown instead of the programme type."), pLayoutServ, 1, 4);
  // data (both transmitted in the PAD of the audio service)
  _add_status_label_elem(mStatusInfo.SLS,           0x5A9CFF, "SLS",           tr("<b>SLS (Slideshow)</b><br>steady: signalled by the service.<br>flickering: MOT slideshow data are received."), pLayoutServ, 0, 5);
  _add_status_label_elem(mStatusInfo.DlPlus,        0x5A9CFF, "DL+",           tr("<b>DL+ (Dynamic Label Plus)</b><br>steady: DL+ tags (e.g. artist, title) are present.<br>flickering: new DL+ data are received."), pLayoutServ, 1, 5);
  // Journaline (transmitted in the PAD of the audio service or as a separate data service)
  _add_status_label_elem(mStatusInfo.Journaline,    cJournalineColor, "JRN",   tr("<b>JRN (Journaline)</b><br>text-based news and information service.<br>steady: Journaline data are present.<br>flickering: new Journaline data are received."), pLayoutServ, 0, 6);
  // alternatives on FM and DAB (the tooltip is set in _set_alt_status_info() as it contains the FM frequencies and DAB channels)
  _add_status_label_elem(mStatusInfo.Alt,           0xf2c629, "ALT",           QString(), pLayoutServ, 1, 6);

  // a slightly smaller font keeps the "now playing" card compact (must be set before the label heights are calculated below)
  constexpr f64 cServFontReductionPt = 1.0;
  const auto reduce_status_font = [](QWidget* const pWidget)
  {
    QFont font = pWidget->font();
    if (font.pointSizeF() > 0)
    {
      font.setPointSizeF(font.pointSizeF() - cServFontReductionPt);
    }
    else // the font size is given in pixels, so convert the reduction from points to pixels (1 pt = 1/72 inch)
    {
      const i32 reductionPx = std::max(1, qRound(cServFontReductionPt * pWidget->logicalDpiY() / 72.0));
      font.setPixelSize(font.pixelSize() - reductionPx);
    }
    pWidget->setFont(font);
  };
  for (i32 idx = 0; idx < pLayoutServ->count(); ++idx)
  {
    QWidget* const pWidget = pLayoutServ->itemAt(idx)->widget();
    reduce_status_font(pWidget);
  }

  // The value labels change their text with the service, so they get the width of their widest (usual) text.
  // Otherwise, the column widths would jump on a service change. (Rare error texts like "EEP unknown" may still widen a column.)
  const auto set_min_text_width = [](QLabel* const iopLbl, const std::initializer_list<const char*> iTexts)
  {
    const QFontMetrics fm = iopLbl->fontMetrics();
    i32 maxWidth = 0;
    for (const char* const pText : iTexts)
    {
      maxWidth = std::max(maxWidth, fm.horizontalAdvance(QString::fromUtf8(pText)));
    }
    iopLbl->setMinimumWidth(maxWidth + 2 * iopLbl->margin());
  };
  set_min_text_width(mStatusInfo.InpBitRate.pLbl,    { "-- kbps", "888 kbps" });
  set_min_text_width(mStatusInfo.ProtLevel.pLbl,     { "--- --- ---", "EEP 4-B", "UEP 5" });
  set_min_text_width(mStatusInfo.AudioStandard.pLbl, { "--- --- ---", "HE-AAC", "MP2" });
  set_min_text_width(mStatusInfo.OutSampRate.pLbl,   { "-- kSps", "88 kSps" });

  // equal gaps between the columns, scaled with the font size
  const QFontMetrics fmServ = mStatusInfo.Stereo.pLbl->fontMetrics();
  constexpr f64 cServColGapEm = 1.2; // gap between the columns in multiples of the width of an "M"
  pLayoutServ->setHorizontalSpacing(qRound(cServColGapEm * fmServ.horizontalAdvance(QChar('M'))));

  for (i32 col = 0; col < cNumServCols; ++col)
  {
    // the used columns keep the width of their widest label, only the empty last column takes the remaining width
    pLayoutServ->setColumnStretch(col, col == cNumServCols - 1 ? 1 : 0);

    // Both lines are compacted to their text height, so the "now playing" card gets as low as possible (near the logo height).
    // The first line needs room for the descenders of "kbps" and "kSps", so its text is bottom aligned and only the
    // (unused) space above the capital letters is cut off.
    if (const QLayoutItem* const pItemTop = pLayoutServ->itemAtPosition(0, col); pItemTop != nullptr)
    {
      QLabel* const pLblTop = static_cast<QLabel*>(pItemTop->widget());
      const QFontMetrics fmTop = pLblTop->fontMetrics();
      pLblTop->setAlignment(Qt::AlignLeft | Qt::AlignBottom);
      pLblTop->setFixedHeight(fmTop.capHeight() + fmTop.descent() + cCapMarginServ);
    }

    // the second line has only capital letters (no descenders), so the text can stay vertically centered
    if (const QLayoutItem* const pItemBottom = pLayoutServ->itemAtPosition(1, col); pItemBottom != nullptr)
    {
      QWidget* const pWidgetBottom = pItemBottom->widget();
      pWidgetBottom->setFixedHeight(pWidgetBottom->fontMetrics().capHeight() + 2 * cCapMarginServ);
    }
  }

  // the ensemble related indicators are placed in the ensemble header (in two rows to save width), they do not belong to the audio service
  QGridLayout* const pLayoutEns = ui->layoutEnsembleStatus;
  pLayoutEns->addWidget(_create_status_label_elem(mStatusInfo.EWS, 0xFF5040, "EWS", tr("<b>EWS (Emergency Warning System)</b><br>(ASA in Germany)<br>is available in this ensemble.")), 1, 0);

  // SPI (EPG) data of the ensemble, the color of the EPG button
  auto& spiData = mStatusInfo.SpiData;
  pLayoutEns->addWidget(_create_status_label_elem(spiData[(usize)Spi::EContentKind::ProgrammeInformation], 0xB89028, "EPG",  tr("<b>EPG (Electronic Programme Guide)</b><br>programme information of the ensemble (SPI).<br>steady: programme information received.<br>flickering: programme information is received.")), 1, 1);
  pLayoutEns->addWidget(_create_status_label_elem(spiData[(usize)Spi::EContentKind::ServiceInformation],   0xB89028, "SI",   tr("<b>SI (Service Information)</b><br>service information of the ensemble (SPI).<br>steady: service information received.<br>flickering: service information is received.")), 2, 0);
  pLayoutEns->addWidget(_create_status_label_elem(spiData[(usize)Spi::EContentKind::Logo],                 0xB89028, "LOGO", tr("<b>LOGO</b><br>station logos of the ensemble (SPI).<br>steady: logos received.<br>flickering: logos are received.")), 2, 1);

  for (i32 idx = 0; idx < pLayoutEns->count(); ++idx)
  {
    QWidget* const pWidget = pLayoutEns->itemAt(idx)->widget();
    reduce_status_font(pWidget);
    pWidget->setFixedHeight(pWidget->fontMetrics().capHeight() + cCapMargin);
  }
  // The empty rows 0 and 3 take the remaining height, so the indicator rows 1 and 2 stay together in the vertical center.
  // (An AlignVCenter of the grid in the header would shrink the columns below the label widths.)
  pLayoutEns->setRowStretch(0, 1);
  pLayoutEns->setRowStretch(3, 1);

  for (usize idx = 0; idx < Spi::cNumContentKinds; ++idx)
  {
    QTimer& timer = mSpiActivityTimers[idx];
    timer.setInterval(cDataActivityMs);
    timer.setSingleShot(true);
    connect(&timer, &QTimer::timeout, this, [this, idx]() { _set_status_info_status(mStatusInfo.SpiData[idx], false); });
  }

  mDlPlusActivityTimer.setInterval(cDataActivityMs);
  mDlPlusActivityTimer.setSingleShot(true);
  connect(&mDlPlusActivityTimer, &QTimer::timeout, this, [this]() { _set_status_info_status(mStatusInfo.DlPlus, false); });

  mJournalineActivityTimer.setInterval(cDataActivityMs);
  mJournalineActivityTimer.setSingleShot(true);
  connect(&mJournalineActivityTimer, &QTimer::timeout, this, [this]() { _set_status_info_status(mStatusInfo.Journaline, false); });

  _reset_status_info(mStatusInfo);
  _set_status_info_status(mStatusInfo.EWS, false);
  _reset_spi_status_info();
  ui->lblProgType->setVisible(false); // shown with the first service
}

// Shows the channel, the frequency and the country of the ensemble in the second line of the ensemble header
void DabRadio::_show_ensemble_details() const
{
  QStringList parts;
  if (!mEnsChannelInfo.isEmpty())
  {
    parts << mEnsChannelInfo;
  }
  if (!mEnsCountryName.isEmpty())
  {
    parts << mEnsCountryName;
  }
  ui->lblEnsDetails->set_full_text(parts.join(QSL(" · ")));
  ui->lblEnsDetails->setToolTip(mEnsChannelToolTip);

  // the country flag follows directly the details text, both together keep the (fixed) width of the ensemble name
  QPixmap flag;
  if (!mEnsCountryName.isEmpty() && !mEnsFlagFileName.isEmpty())
  {
    flag.load(mEnsFlagFileName);
  }

  i32 availWidth = ui->lblEnsName->minimumWidth(); // the ensemble name has a fixed width, see _initialize_ensemble_labels()
  if (flag.isNull())
  {
    ui->lblEnsFlag->clear();
    ui->lblEnsFlag->hide();
  }
  else
  {
    const i32 flagHeight = ui->lblEnsDetails->fontMetrics().ascent();
    const f64 dpr = ui->lblEnsFlag->devicePixelRatioF();
    QPixmap scaled = flag.scaledToHeight(qRound(flagHeight * dpr), Qt::SmoothTransformation);
    scaled.setDevicePixelRatio(dpr);
    ui->lblEnsFlag->setPixmap(scaled);
    ui->lblEnsFlag->show();
    availWidth -= qRound(scaled.width() / dpr) + ui->layoutEnsDetails->spacing();
  }

  ui->lblEnsDetails->setFixedWidth(std::max(0, std::min(ui->lblEnsDetails->get_full_text_width(), availWidth)));
}

void DabRadio::_reset_spi_status_info()
{
  for (usize idx = 0; idx < Spi::cNumContentKinds; ++idx)
  {
    mSpiActivityTimers[idx].stop();
    _set_status_info_status(mStatusInfo.SpiData[idx], false);
    _set_status_info_available(mStatusInfo.SpiData[idx], false);
  }
}

void DabRadio::_initialize_dynamic_label()
{
  qRegisterMetaType<SDlPlusInfo>(); // DL Plus information is sent from the backend thread
  mDlExtraTimer.setInterval(5000);
  connect(&mDlExtraTimer, &QTimer::timeout, this, &DabRadio::_show_next_dl_extra);
  for (MarqueeLabel* const pLabel : { ui->lblDynLabel, ui->lblDlArtist, ui->lblDlTitle, ui->lblDlExtra })
  {
    pLabel->set_placeholder_text(QSL("–")); // shows dimmed that the field is currently not used
  }
  _clear_dl_form();
  _show_dl_form_page();
}

void DabRadio::_clear_dl_form()
{
  mDlText.clear();
  mDlPlusInfo = {};
  ui->lblDynLabel->set_text("");
  _update_dl_form();
}

void DabRadio::_show_dl_form_page() const
{
  ui->stackDynLabel->setCurrentWidget(ui->pageDlForm);
}

// shows a message (e.g. while scanning or a warning) instead of the dynamic label form until the next dynamic label arrives
void DabRadio::_show_dl_message(const QString& iMsg, const QString& iColor) const
{
  // selector needed, otherwise the tool tip inherits the color
  ui->lblDlMessage->setStyleSheet(iColor.isEmpty() ? QString() : QSL("#lblDlMessage { color: %1; }").arg(iColor));
  ui->lblDlMessage->setText(iMsg);
  ui->stackDynLabel->setCurrentWidget(ui->pageDlMessage);
}

void DabRadio::_update_dl_form()
{
  // without a running song the programme and its host are shown in the artist and title rows
  const bool showItem = !mDlPlusInfo.artist.isEmpty() || !mDlPlusInfo.title.isEmpty();
  const bool showProgramme = !showItem && (!mDlPlusInfo.programme.isEmpty() || !mDlPlusInfo.host.isEmpty());

  ui->lblDlNameArtist->setText(showProgramme ? QSL("Programme") : QSL("Artist"));
  ui->lblDlNameTitle->setText(showProgramme ? QSL("Host") : QSL("Title"));
  ui->lblDlArtist->set_text(showProgramme ? mDlPlusInfo.programme : mDlPlusInfo.artist);
  ui->lblDlTitle->set_text(showProgramme ? mDlPlusInfo.host : mDlPlusInfo.title);

  QString homepage = mDlPlusInfo.homepage;
  if (homepage.isEmpty() && mpConfig->cbUrlClickable->isChecked())
  {
    homepage = find_first_link_word(mDlText);
  }
  const QString homepageHtml = homepage.isEmpty() ? QSL("<span style=\"color: #5a606a;\">–</span>") // dimmed placeholder
                                                  : QSL("<a href=\"%1\" style=\"color: #a8d8ff;\">%2</a>").arg(make_link_target(homepage).toHtmlEscaped(), homepage.toHtmlEscaped());
  if (homepageHtml != ui->lblDlHomepage->text())
  {
    ui->lblDlHomepage->setText(homepageHtml);
  }

  if (mDlExtraIdx >= mDlPlusInfo.others.size())
  {
    mDlExtraIdx = 0;
  }

  if (mDlPlusInfo.others.empty())
  {
    ui->lblDlNameExtra->setText(QSL("More")); // placeholder name, shows that the row is used for further information
    ui->lblDlExtra->set_text("");
  }
  else
  {
    const SDlPlusKeyText& extra = mDlPlusInfo.others[mDlExtraIdx];
    ui->lblDlNameExtra->setText(extra.key);
    ui->lblDlExtra->set_text(extra.text);
  }

  if (mDlPlusInfo.others.size() > 1)
  {
    if (!mDlExtraTimer.isActive())
    {
      mDlExtraTimer.start();
    }
  }
  else
  {
    mDlExtraTimer.stop();
  }
}

void DabRadio::_show_next_dl_extra()
{
  ++mDlExtraIdx; // wraps around in _update_dl_form()
  _update_dl_form();
}

void DabRadio::_initialize_device_selector(SChannelDescriptor& ioChannelDesc) const
{
  ui->cmbDeviceSelect->addItems(mpDeviceSelector->get_device_name_list());

  const QString h = Settings::Main::varSdrDevice.read().toString();
  const i32 k = ui->cmbDeviceSelect->findText(h);

  if (k != -1)
  {
    ui->cmbDeviceSelect->setCurrentIndex(k);
    ioChannelDesc.set_device_name(h);
  }
}

void DabRadio::_initialize_version_and_copyright_info()
{
  ui->lblVersion->setText(AppVersion(mVersionStr).toDisplayString());

  // show the DABstar logo, scaled smoothly for the device pixel ratio to keep it sharp on HiDPI screens
  const f64 dpr = devicePixelRatioF();
  QPixmap logo = QPixmap(QSL(":res/logo/dabstar.png")).scaled(ui->lblCopyrightIcon->minimumSize() * dpr, Qt::KeepAspectRatio, Qt::SmoothTransformation);
  logo.setDevicePixelRatio(dpr);
  ui->lblCopyrightIcon->setPixmap(logo);

  // A click on the version label or the logo opens a dedicated window with the copyright
  // text, so the contained links become clickable (which is not possible within a tool tip).
  const QString tip(tr("<b>About DABstar</b><br>Click to show version and copyright information"));
  ui->lblVersion->setToolTip(tip);
  ui->lblVersion->setCursor(Qt::PointingHandCursor);
  ui->lblVersion->installEventFilter(this);
  ui->lblCopyrightIcon->setToolTip(tip);
  ui->lblCopyrightIcon->setCursor(Qt::PointingHandCursor);
  ui->lblCopyrightIcon->installEventFilter(this);
}

void DabRadio::_show_copyright_window()
{
  auto* const pDialog = new QDialog(this);
  pDialog->setAttribute(Qt::WA_DeleteOnClose);
  pDialog->setWindowTitle(QSL(PRJ_NAME " - Version and Copyright Information"));
  pDialog->resize(870, 500);

  auto* const pBrowser = new QTextBrowser(pDialog);
  pBrowser->setOpenExternalLinks(true); // makes the links in the text clickable
  // The link color comes from the application palette which is set up in main().
  pBrowser->setHtml(get_copyright_text());

  auto* const pButtonBox = new QDialogButtonBox(QDialogButtonBox::Close, pDialog);
  connect(pButtonBox, &QDialogButtonBox::rejected, pDialog, &QDialog::reject);

  auto* const pLayout = new QVBoxLayout(pDialog);
  pLayout->addWidget(pBrowser);
  pLayout->addWidget(pButtonBox);

  pDialog->show();
}

bool DabRadio::eventFilter(QObject* ipObj, QEvent* ipEvent)
{
  if (ipEvent->type() == QEvent::MouseButtonRelease && (ipObj == ui->lblVersion || ipObj == ui->lblCopyrightIcon))
  {
    _show_copyright_window();
    return true;
  }
  return QWidget::eventFilter(ipObj, ipEvent);
}


ESoftBitType DabRadio::_get_soft_bit_type() const
{
  return mpConfig->cbCoherentDemod->isChecked() ? ESoftBitType::COHERENT : ESoftBitType::DIFFERENTIAL;
}

void DabRadio::_slot_handle_coherent_button()
{
  // the configuration checkbox is the master (stores the setting and updates the demodulator and this button)
  mpConfig->cbCoherentDemod->setChecked(!mpConfig->cbCoherentDemod->isChecked());
}

void DabRadio::_slot_update_coherent_ui() const
{
  static const QString sCompactBtnStyle = QSL("QPushButton { padding: 0px; margin: 0px; }"); // needed to show the letter in the button
  const bool isCoherent = (_get_soft_bit_type() == ESoftBitType::COHERENT);

  if (isCoherent)
  {
    ui->btnCoherent->setText(QSL("C"));
    ui->btnCoherent->setStyleSheet(get_bg_style_sheet(0x00A840) + sCompactBtnStyle); // green
    ui->btnCoherent->setToolTip(tr("<html><head/><body><p><span style=\" font-weight:700;\">Switch to the differential demodulation</span></p><p>Current mode C: Coherent demodulation</p></body></html>"));
  }
  else
  {
    ui->btnCoherent->setText(QSL("D"));
    ui->btnCoherent->setStyleSheet(get_bg_style_sheet(0x5060A0) + sCompactBtnStyle); // slate blue
    ui->btnCoherent->setToolTip(tr("<html><head/><body><p><span style=\" font-weight:700;\">Switch to the coherent demodulation</span></p><p>Current mode D: Differential demodulation</p></body></html>"));
  }
  ui->btnCoherent->setFixedSize(QSize(14, 32));

  // The traffic light is disabled (shown off) if the coherent demodulation is not selected at all
  ui->tlCoherent->setEnabled(isCoherent);
  if (isCoherent)
  {
    ui->tlCoherent->set_stage(TrafficLight::EStage::RedYellow); // the channel estimate has to be built up first
  }
}

void DabRadio::_cleanup_ui() const
{
  ui->tlFicError->set_stage(TrafficLight::EStage::Red);
  ui->tlAudioBuffer->set_stage(TrafficLight::EStage::Red);
  ui->tlRsCrcError->set_stage(TrafficLight::EStage::Red);
  ui->tlFrameError->set_stage(TrafficLight::EStage::Red);
  ui->tlAacError->set_stage(TrafficLight::EStage::Red);
  ui->tlCoherent->set_stage(TrafficLight::EStage::RedYellow);

  if (mLevelMeterMode == ELevelMeterMode::SnrMer)
  {
    ui->levelMeterLeft->set_value(0.0f);
    ui->levelMeterRight->set_value(0.0f);
  }
  else
  {
    ui->levelMeterLeft->set_value(-100.0f);
    ui->levelMeterRight->set_value(-100.0f);
  }
  ui->loudnessMeter->reset();
  ui->rsDecodingMeter->reset();
}

void DabRadio::_set_clock_text(const QString& iText /*= QString()*/)
{
  if (!iText.isEmpty())
  {
    mClockResetTimer.start(cClockResetTimeoutMs); // if in 5000ms no new clock text is sent, this method is called with an empty iText
    ui->lblDabTime->setText(iText);
  }
  else
  {
    ui->lblDabTime->setText(make_clock_html(QSL("--:--:--"), QSL("--"), Settings::Config::cbUseUtcTime.read().toBool(), false));
  }
}

void DabRadio::_initialize_clock_label() const
{
  // keep the label width constant, otherwise the changing weekday names and digits would let the header layout jitter
  const QLocale locale;
  QTextDocument doc;
  doc.setDefaultFont(ui->lblDabTime->font());
  doc.setDocumentMargin(0);
  f64 maxWidth = 0;

  for (i32 dayIdx = 0; dayIdx < 7; ++dayIdx)
  {
    const QDate date = QDate(2026, 11, 23).addDays(dayIdx); // starts on a Monday, day and month have two digits
    doc.setHtml(make_clock_html(QSL("00:00:00"), make_date_str(locale, date), true, true));
    maxWidth = std::max(maxWidth, doc.idealWidth());
  }

  constexpr i32 cPaddingAndSlack = 2 * 8 + 4; // horizontal padding of the style sheet plus a bit of slack
  ui->lblDabTime->setFixedWidth(static_cast<i32>(std::ceil(maxWidth)) + cPaddingAndSlack);
}

void DabRadio::_initialize_ensemble_labels() const
{
  QFont font = ui->lblEnsName->font();
  font.setPointSize(14);
  font.setBold(true);
  ui->lblEnsName->setFont(font);

  // Keep the width of the ensemble block constant, otherwise the following header elements (e.g. the SNR bars) would move
  // with each ensemble change. The ensemble label has up to 16 characters, the details contain the channel and the country
  // with its flag (the frequency is shown as tool tip only). Longer texts are elided with "…".
  ui->lblEnsName->ensurePolished();
  ui->lblEnsDetails->ensurePolished();
  const i32 nameWidth = ui->lblEnsName->fontMetrics().horizontalAdvance(QSL("BBC NATIONAL DAB"));
  const i32 detailsWidth = ui->lblEnsDetails->fontMetrics().horizontalAdvance(QSL("13F · 239.200 MHz · Bosnia Herz"));
  constexpr i32 cSlack = 4;
  const i32 width = std::max(nameWidth, detailsWidth) + cSlack;
  ui->lblEnsName->setFixedWidth(width);
  ui->lblEnsFlag->hide(); // shown with a known country only
  ui->lblEnsDetails->setFixedWidth(width); // is reduced to the text width in _show_ensemble_details() to place the flag behind
}

// The EPG button is enabled if programmes of the current or of other ensembles are available. It is red if only outdated
// programmes of the current ensemble are available (e.g. of an old recording), the viewer shows them then.
void DabRadio::_update_epg_button() const
{
  const bool outdatedOnly = mpEpgManager->has_outdated_data_only();
  ui->btnEpg->setEnabled(mpEpgManager->has_data() || outdatedOnly || mHasOtherEnsemblesEpg);
  ui->btnEpg->setStyleSheet(get_bg_style_sheet(outdatedOnly ? cEpgOutdatedColor : cEpgColor));
  ui->btnEpg->setFixedSize(QSize(32, 32));
}

void DabRadio::_adapt_gui_for_device_or_file_play(const bool iPlayingDevice) const
{
#if 1
  ui->cmbDeviceSelect->setEnabled(iPlayingDevice);
#else
  ui->btnDumpRaw->setEnabled(iPlayingDevice);
  btnScanning->setEnabled(iPlayingDevice);
  mpConfig->setEnabled(iPlayingDevice);
  channelSelector->setEnabled(iPlayingDevice);
#endif
}

// ETI input contains no samples, so all displays and functions depending on samples are switched off while playing ETI.
// The windows are hidden and restored later without touching their stored visibility settings.
void DabRadio::_adapt_gui_for_eti_mode(const bool iEtiMode)
{
  if (iEtiMode == mIsEtiMode)
  {
    return;
  }

  mIsEtiMode = iEtiMode;
  mSuppressVisibilityStore = true;
  mpTiiManager->set_suppress_visibility_store(true);

  if (iEtiMode)
  {
    mEtiHiddenWindows.spectrum = !mpSpectrumViewer->is_hidden();
    mEtiHiddenWindows.cir = !mpCirViewer->is_hidden();
    mEtiHiddenWindows.tii = !mpTiiManager->get_widget()->isHidden();
    mEtiHiddenWindows.map = (mpMapViewer != nullptr && !mpMapViewer->isHidden());

    mpSpectrumViewer->hide();
    mpCirViewer->hide();
    mpTiiManager->get_widget()->hide();
    if (mpMapViewer != nullptr)
    {
      mpMapViewer->hide(); // no TII data available in ETI mode, the map is kept open in background
    }

    // SNR/MER is not available, show the audio level instead (without storing this mode)
    if (mLevelMeterMode == ELevelMeterMode::SnrMer)
    {
      _set_level_meter_mode(ELevelMeterMode::AudioLevel, false);
    }
    ui->tlCoherent->setEnabled(false);
  }
  else
  {
    if (mEtiHiddenWindows.spectrum) mpSpectrumViewer->show();
    if (mEtiHiddenWindows.cir) mpCirViewer->show();
    if (mEtiHiddenWindows.tii) mpTiiManager->show_tii_display();
    if (mEtiHiddenWindows.map && mpMapViewer != nullptr) mpMapViewer->show();

    mEtiHiddenWindows = {};

    _set_level_meter_mode(static_cast<ELevelMeterMode>(Settings::Main::varLevelMeterMode.read().toUInt()), false);
    _slot_update_coherent_ui();
  }

  mSuppressVisibilityStore = false;
  mpTiiManager->set_suppress_visibility_store(false);

  ui->btnSpectrumScope->setEnabled(!iEtiMode);
  ui->btnMap->setEnabled(!iEtiMode && mChannelDesc.tiiFile);
  ui->btnToggleMeterMode->setEnabled(!iEtiMode);
  ui->btnCoherent->setEnabled(!iEtiMode);
  _enable_dab_processor_dependent_buttons();
}

void DabRadio::register_journaline_viewer(QWidget* const ipViewerWidget)
{
  if (mpJournalineWindowWatcher != nullptr)
  {
    mpJournalineWindowWatcher->attach(ipViewerWidget);
  }
  _reset_journaline_status(); // the button is enabled with the first received data
}

void DabRadio::unregister_journaline_viewer(const QWidget* const ipViewerWidget)
{
  if (DabRadio::is_terminating() || mpJournalineWindowWatcher == nullptr || mpJournalineWindowWatcher->get_target() != ipViewerWidget)
  {
    return; // another (newer) viewer is still registered
  }

  mpJournalineWindowWatcher->attach(nullptr);
  _reset_journaline_status();
}

void DabRadio::_reset_journaline_status()
{
  mJournalineActivityTimer.stop();
  _set_status_info_status(mStatusInfo.Journaline, false);
  _set_status_info_available(mStatusInfo.Journaline, false);
  ui->btnJournaline->setEnabled(false);
}

void DabRadio::set_journaline_data_received(const QWidget* const ipViewerWidget)
{
  if (mpJournalineWindowWatcher != nullptr && mpJournalineWindowWatcher->get_target() != nullptr && mpJournalineWindowWatcher->get_target() == ipViewerWidget)
  {
    ui->btnJournaline->setEnabled(true);

    // JRN indicator: steady while Journaline data are present, flickering on each new data (like the SPI indicators)
    _set_status_info_available(mStatusInfo.Journaline, true);
    if (!mJournalineActivityTimer.isActive())
    {
      _set_status_info_status(mStatusInfo.Journaline, true);
    }
    mJournalineActivityTimer.start();
  }
}

// Called (queued) by the MOT handler of an SPI (EPG) service when data of the given kind were received
void DabRadio::slot_spi_data_received(const Spi::EContentKind iKind)
{
  if (!mIsChannelRunning || iKind == Spi::EContentKind::None)
  {
    return;
  }

  const usize idx = (usize)iKind;
  QTimer& timer = mSpiActivityTimers[idx];

  if (!timer.isActive())
  {
    _set_status_info_status(mStatusInfo.SpiData[idx], true);
  }
  timer.start();
}

void DabRadio::_slot_handle_journaline_button() const
{
  if (mpJournalineWindowWatcher == nullptr)
  {
    return;
  }

  if (QWidget* const pViewerWidget = mpJournalineWindowWatcher->get_target(); pViewerWidget != nullptr)
  {
    pViewerWidget->setVisible(!pViewerWidget->isVisible());
  }
}


void DabRadio::_slot_set_static_button_style()
{
  ui->btnTechDetails->setFixedSize(QSize(32, 32));
  ui->btnMap->setFixedSize(QSize(32, 32));
  ui->btnDeviceWidget->setFixedSize(QSize(32, 32));
  ui->btnSpectrumScope->setFixedSize(QSize(32, 32));
  ui->btnConfig->setIconSize(QSize(24, 24));
  ui->btnConfig->setFixedSize(QSize(32, 32));
  ui->btnFib->setFixedSize(QSize(32, 32));
  ui->btnTii->setFixedSize(QSize(32, 32));
  ui->btnCir->setFixedSize(QSize(32, 32));
  ui->btnEnsembleList->setFixedSize(QSize(32, 32));
  ui->btnOpenSlsFolder->setFixedSize(QSize(32, 32));
  ui->btnFilePlayPause->setIconSize(QSize(24, 24));
  ui->btnFilePlayPause->setFixedSize(QSize(32, 32));
  ui->btnFileFast->setIconSize(QSize(24, 24));
  ui->btnFileFast->setFixedSize(QSize(32, 32));
  ui->btnToggleMeterMode->setFixedSize(QSize(14, 32));
  ui->btnAudioLeveling->setFixedSize(QSize(14, 16));
  ui->btnAudioEffects->setFixedSize(QSize(14, 16));
  ui->btnCoherent->setFixedSize(QSize(14, 32));
  ui->btnDumpRaw->setFixedSize(QSize(32, 32));
  ui->btnDumpEti->setFixedSize(QSize(32, 32));
  ui->btnDumpFrame->setFixedSize(QSize(32, 32));
  ui->btnDumpAudio->setFixedSize(QSize(32, 32));
  ui->btnDlText->setFixedSize(QSize(32, 32));
  ui->btnEpg->setFixedSize(QSize(32, 32));
  ui->btnJournaline->setFixedSize(QSize(32, 32));
}

void DabRadio::_slot_toggle_level_meter_mode()
{
  const ELevelMeterMode newMode = (mLevelMeterMode == ELevelMeterMode::AudioLevel) ?
                                  ELevelMeterMode::SnrMer : ELevelMeterMode::AudioLevel;
  _set_level_meter_mode(newMode);
}

void DabRadio::_slot_handle_audio_leveling_button()
{
  // the configuration checkbox is the master (stores the setting and updates the audio leveler and this button)
  mpConfig->cbAudioLeveling->setChecked(!mpConfig->cbAudioLeveling->isChecked());
}

void DabRadio::_slot_update_audio_leveling_button(const bool iEnabled)
{
  static const QString sCompactBtnStyle = QSL("QPushButton { padding: 0px; margin: 0px; }"); // needed to show the letter in the button
  ui->btnAudioLeveling->setStyleSheet(get_bg_style_sheet(iEnabled ? 0x30A0C0 : 0x606060) + sCompactBtnStyle); // cyan (like the leveling gain display) or gray
  ui->btnAudioLeveling->setFixedSize(QSize(14, 16));
}

void DabRadio::_slot_handle_audio_effects_button()
{
  // the configuration checkbox is the master (stores the setting and updates the audio effects and this button)
  mpConfig->cbAudioEffects->setChecked(!mpConfig->cbAudioEffects->isChecked());
}

void DabRadio::_slot_show_audio_effects_preset_menu(const QPoint& iPos)
{
  QMenu menu(this);

  for (i32 idx = 0; idx < mpConfig->get_audio_effects_preset_count(); ++idx)
  {
    if (idx > 0 && mpConfig->is_audio_effects_user_preset(idx) && !mpConfig->is_audio_effects_user_preset(idx - 1))
    {
      menu.addSeparator(); // between the built-in and the user presets
    }

    QAction* const pAction = menu.addAction(mpConfig->get_audio_effects_preset_name(idx));
    pAction->setCheckable(true);
    pAction->setChecked(mpConfig->is_audio_effects_preset_active(idx));
    pAction->setEnabled(mpConfig->is_audio_effects_preset_available(idx)); // empty user presets are not selectable
    pAction->setData(idx);
  }

  const QAction* const pSelected = menu.exec(ui->btnAudioEffects->mapToGlobal(iPos));

  if (pSelected != nullptr)
  {
    // choosing a preset means it should be heard, so the audio effects are switched on
    mpConfig->apply_audio_effects_preset(pSelected->data().toInt());
    mpConfig->cbAudioEffects->setChecked(true);
  }
}

void DabRadio::_slot_update_audio_effects_button(const bool iEnabled)
{
  static const QString sCompactBtnStyle = QSL("QPushButton { padding: 0px; margin: 0px; }"); // needed to show the letter in the button
  ui->btnAudioEffects->setStyleSheet(get_bg_style_sheet(iEnabled ? 0x8060C0 : 0x606060) + sCompactBtnStyle); // violet or gray
  ui->btnAudioEffects->setFixedSize(QSize(14, 16));
}

void DabRadio::_set_level_meter_mode(const ELevelMeterMode iMode, const bool iStoreSetting /*= true*/)
{
  mLevelMeterMode = iMode;
  if (iStoreSetting)
  {
    Settings::Main::varLevelMeterMode.write(static_cast<u32>(iMode));
  }

  static const QString sCompactBtnStyle = QSL("QPushButton { padding: 0px; margin: 0px; }"); // needed to show the letter in the button

  if (mLevelMeterMode == ELevelMeterMode::SnrMer)
  {
    ui->btnToggleMeterMode->setText(QSL("Q"));
    ui->btnToggleMeterMode->setStyleSheet(get_bg_style_sheet(0x00A840) + sCompactBtnStyle);
    ui->btnToggleMeterMode->setToolTip(tr("<html><head/><body><p><span style=\" font-weight:700;\">Switch the level meter display to Audio Level (L/R)</span></p><p>Current mode Q: RF Signal Quality (SNR/MER)</p></body></html>"));
    ui->btnToggleMeterMode->setFixedSize(QSize(14, 32));

    if (mpAudioManager != nullptr)
    {
      mpAudioManager->set_level_meters_enabled(false);
    }

    const QVector<QPair<f32, u32>> snrMerStops = {
      { 0.0f, 0x003820 },  // dark phosphor green
      { 0.6f, 0x00A840 },  // mid phosphor green
      { 1.0f, 0x80FF90 },  // bright phosphor peak
    };

    // Top meter: SNR (0 to 36 dB)
    ui->levelMeterLeft->set_lower_bound(0.0f);
    ui->levelMeterLeft->set_upper_bound(36.0f);
    ui->levelMeterLeft->set_major_step(6.0f);
    ui->levelMeterLeft->set_minor_step(1.0f);
    ui->levelMeterLeft->set_show_scale(false);
    ui->levelMeterLeft->set_bar_visible(true);
    ui->levelMeterLeft->set_color_stops(snrMerStops);
    ui->levelMeterLeft->setToolTip(tr("<html><head/><body><p><span style=\" font-weight:700;\">SNR (Signal-to-Noise Ratio) in dB</span></p><p>Top meter: Averaged Signal-to-Noise Ratio (SNR) in the OFDM symbol.</p></body></html>"));

    // Bottom meter: MER (0 to 36 dB)
    ui->levelMeterRight->set_lower_bound(0.0f);
    ui->levelMeterRight->set_upper_bound(36.0f);
    ui->levelMeterRight->set_major_step(6.0f);
    ui->levelMeterRight->set_minor_step(1.0f);
    ui->levelMeterRight->set_show_scale(false);
    ui->levelMeterRight->set_bar_visible(true);
    ui->levelMeterRight->set_color_stops(snrMerStops);
    ui->levelMeterRight->setToolTip(tr("<html><head/><body><p><span style=\" font-weight:700;\">MER (Modulation Error Ratio) in dB</span></p><p>Bottom meter: Averaged modulation quality in dB.</p></body></html>"));

    // Scale meter: 0 to 36 dB
    ui->levelMeterScale->set_lower_bound(0.0f);
    ui->levelMeterScale->set_upper_bound(36.0f);
    ui->levelMeterScale->set_major_step(6.0f);
    ui->levelMeterScale->set_minor_step(1.0f);
    ui->levelMeterScale->set_show_scale(true);
    ui->levelMeterScale->set_bar_visible(false);
    ui->levelMeterScale->setToolTip(tr("<html><head/><body><p><span style=\" font-weight:700;\">RF Signal Quality in dB</span></p><p>- Top: SNR (Signal-to-Noise Ratio)<br/>- Bottom: MER (Modulation Error Ratio)</p></body></html>"));

    const f32 snr = mIsChannelRunning.load() ? mChannelDesc.snrLast : 0.0f;
    const f32 mer = mIsChannelRunning.load() ? mChannelDesc.merLast : 0.0f;
    ui->levelMeterLeft->set_value(snr);
    ui->levelMeterRight->set_value(mer);
  }
  else
  {
    ui->btnToggleMeterMode->setText(QSL("A"));
    ui->btnToggleMeterMode->setStyleSheet(get_bg_style_sheet(0x5060A0) + sCompactBtnStyle);
    ui->btnToggleMeterMode->setToolTip(tr("<html><head/><body><p><span style=\" font-weight:700;\">Switch the level meter display to RF Signal Quality (SNR/MER)</span></p><p>Current mode A: Audio Level (L/R)</p></body></html>"));
    ui->btnToggleMeterMode->setFixedSize(QSize(14, 32));

    const QVector<QPair<f32, u32>> audioStops = {
      { 0.0f,       0x004018 },  // dark green baseline
      { 0.4090909f, 0x18B830 },  // standard green        (-13 dBFS)
      { 0.7727273f, 0x50E020 },  // light yellow-green    ( -5 dBFS)
      { 0.8636364f, 0xD0C800 },  // bright warm yellow    ( -3 dBFS)
      { 0.9545455f, 0xE06000 },  // orange warning        ( -1 dBFS)
      { 0.9886364f, 0xD01818 },  // red peak onset        (-0.25 dBFS)
      { 1.0f,       0xFF2828 },  // bright red            (Overflow end)
    };

    const QString audioToolTip = tr("<html><head/><body><p><span style=\" font-weight:700;\">RMS and Peak level in dBFS</span></p><p>- Top: left channel<br/>- Bottom: right channel</p><p>Use the test tone in the configuration to calibrate the peak level delay.</p></body></html>");

    // Top meter: Left audio (-22 to 0 dBFS)
    ui->levelMeterLeft->set_lower_bound(-22.0f);
    ui->levelMeterLeft->set_upper_bound(0.0f);
    ui->levelMeterLeft->set_major_step(3.0f);
    ui->levelMeterLeft->set_minor_step(1.0f);
    ui->levelMeterLeft->set_show_scale(false);
    ui->levelMeterLeft->set_bar_visible(true);
    ui->levelMeterLeft->set_color_stops(audioStops);
    ui->levelMeterLeft->setToolTip(audioToolTip);
    ui->levelMeterLeft->set_value(-100.0f);

    // Bottom meter: Right audio (-22 to 0 dBFS)
    ui->levelMeterRight->set_lower_bound(-22.0f);
    ui->levelMeterRight->set_upper_bound(0.0f);
    ui->levelMeterRight->set_major_step(3.0f);
    ui->levelMeterRight->set_minor_step(1.0f);
    ui->levelMeterRight->set_show_scale(false);
    ui->levelMeterRight->set_bar_visible(true);
    ui->levelMeterRight->set_color_stops(audioStops);
    ui->levelMeterRight->setToolTip(audioToolTip);
    ui->levelMeterRight->set_value(-100.0f);

    // Scale meter: -22 to 0 dBFS
    ui->levelMeterScale->set_lower_bound(-22.0f);
    ui->levelMeterScale->set_upper_bound(0.0f);
    ui->levelMeterScale->set_major_step(3.0f);
    ui->levelMeterScale->set_minor_step(1.0f);
    ui->levelMeterScale->set_show_scale(true);
    ui->levelMeterScale->set_bar_visible(false);
    ui->levelMeterScale->setToolTip(audioToolTip);

    if (mpAudioManager != nullptr)
    {
      mpAudioManager->set_level_meters_enabled(true);
    }
  }
}

void DabRadio::_show_or_hide_windows_from_config()
{
  if (Settings::SpectrumViewer::varUiVisible.read().toBool())
  {
    mpSpectrumViewer->show();
  }

  if (Settings::TechDataViewer::varUiVisible.read().toBool())
  {
    mpTechDataWidget->show();
  }

  if (Settings::TiiViewer::varUiVisible.read().toBool())
  {
    mpTiiManager->show_tii_display();
  }
}

void DabRadio::_slot_handle_config_button()
{
  mpConfig->setVisible(mpConfig->isHidden());
}

void DabRadio::slot_set_and_show_freq_corr_rf_Hz(const i32 iFreqCorrRF)
{
  if (mpInputDevice != nullptr && mChannelDesc.deferredData.nomFreqHz.has_value())
  {
    mpInputDevice->setVFOFrequency(mChannelDesc.deferredData.nomFreqHz.value() + iFreqCorrRF);
  }

  mpSpectrumViewer->show_freq_corr_rf_Hz(iFreqCorrRF);
}

void DabRadio::slot_show_freq_corr_bb_Hz(i32 iFreqCorrBB)
{
  if (mNumPendingStarts > 0)
  {
    return;
  }

  mChannelDesc.deferredData.bbOffset = iFreqCorrBB;
  mpSpectrumViewer->show_freq_corr_bb_Hz(iFreqCorrBB);
}

void DabRadio::_get_ymd_from_mod_julian_date(i32& oYear, i32& oMonth, i32& oDay, const i32 iMJD) const
{
  // Convert Modified Julian Date (MJD) to Gregorian calendar date (year, month, day)
  // This algorithm follows the method described by Jean Meeus in "Astronomical Algorithms"
  const i32 J = iMJD + 2400001;  // Convert Modified Julian Date to Julian Date by adding offset
  const i32 j = J + 32044;       // Add constant to account for the difference between Julian and Gregorian calendars

  // Break down the date into cycles of different lengths
  const i32 g = j / 146097;   // Number of complete 400-year cycles (146097 days per 400-year cycle, a avr. year take 365.2422 days)
  const i32 dg = j % 146097;  // Remaining days after complete 400-year cycles

  // Handle century years (100-year cycles)
  const i32 c = ((dg / 36524) + 1) * 3 / 4;  // Number of complete 100-year cycles, adjusted for leap years
  const i32 dc = dg - c * 36524;             // Remaining days after complete 100-year cycles

  // Handle 4-year cycles
  const i32 b = dc / 1461;   // Number of complete 4-year cycles (1461 days per 4-year cycle)
  const i32 db = dc % 1461;  // Remaining days after complete 4-year cycles

  // Handle individual years within a 4-year cycle
  const i32 a = ((db / 365) + 1) * 3 / 4;  // Year within the 4-year cycle, adjusted for leap years
  const i32 da = db - a * 365;             // Day of the year (0-based)

  // Calculate the preliminary year
  const i32 y = g * 400 + c * 100 + b * 4 + a;  // Combine all cycle components to get the year

  // Calculate month and day
  // The formula shifts the calendar to start in March (m=0) and end in February (m=11)
  // This simplifies leap year calculations
  const i32 m = ((da * 5 + 308) / 153) - 2;      // Convert day of year to month (with shifted calendar)
  const i32 d = da - ((m + 4) * 153 / 5) + 122;  // Calculate day of month

  // Adjust year and month to standard calendar format (January = 1, December = 12)
  oYear = y - 4800 + ((m + 2) / 12);  // Final Gregorian year
  oMonth = ((m + 2) % 12) + 1;        // Final Gregorian month (1-12)
  oDay = d + 1;                       // Final Gregorian day of month (1-based)
}

i32 DabRadio::_get_local_time(i32& oLocalHour, i32& oLocalMinute, const i32 iUtcHour, const i32 iUtcMinute, const i32 iLtoMinutes) const
{
  oLocalHour = iUtcHour;
  oLocalMinute = iUtcMinute;

  oLocalMinute += iLtoMinutes; // consider local time offset, including daylight saving time

  while (oLocalMinute >= 60)
  {
    oLocalMinute -= 60;
    oLocalHour++;
  }

  while (oLocalMinute < 0)
  {
    oLocalMinute += 60;
    oLocalHour--;
  }

  if (oLocalHour > 23)
  {
    oLocalHour -= 24;
    return 1; // shift date to the next day
  }

  if (oLocalHour < 0)
  {
    oLocalHour += 24;
    return -1; // shift date to the previous day
  }

  return 0; // no day-shift needed
}

QString DabRadio::_conv_to_time_str(const i32 iYear, const i32 iMonth, const i32 iDay, const i32 iHours, const i32 iMinutes, const i32 iSeconds, const bool iIsUtc) const
{
  // two lines in the ensemble header: time above the date
  QString time = QString::number(iHours).rightJustified(2, '0') + ":" +
                 QString::number(iMinutes).rightJustified(2, '0');

  if (iSeconds >= 0)
  {
    time += ":" + QString::number(iSeconds).rightJustified(2, '0');
  }

  return make_clock_html(time, make_date_str(QLocale(), QDate(iYear, iMonth, iDay)), iIsUtc, true);
}

void DabRadio::slot_fib_time(const IFibDecoder::SUtcTimeSet& iFibTimeInfo)
{
  if (mNumPendingStarts > 0)
  {
    return;
  }

  // convert to local time and adapt date if needed
  const i32 daysOffs = _get_local_time(mLocalTime.hour, mLocalTime.minute, iFibTimeInfo.Hour, iFibTimeInfo.Minute, iFibTimeInfo.LTO_Minutes);

  mUTC.hour = iFibTimeInfo.Hour;
  mUTC.minute = iFibTimeInfo.Minute;
  mUTC.second = mLocalTime.second = iFibTimeInfo.Second;

  _get_ymd_from_mod_julian_date(mUTC.year, mUTC.month, mUTC.day, iFibTimeInfo.ModJulianDate);

  mpEpgManager->set_current_time(QDateTime(QDate(mUTC.year, mUTC.month, mUTC.day), QTime(mUTC.hour, mUTC.minute, std::max<i32>(iFibTimeInfo.Second, 0)), utc_time_zone()),
                                 iFibTimeInfo.LTO_Minutes);

  if (mIsPlayTimeValid && !mRecordStartUtc.isValid())
  {
    // the number of FIBs is a more exact measure of the play time than the progress of the file reader (which is ahead of the decoder)
    constexpr i32 cFibDurationMs = 8; // 12 FIBs per 96 ms frame
    mRecordStartUtc = DeepScanCollector::calc_start_time(mpEpgManager->get_current_time(), iFibTimeInfo.FibCount * cFibDurationMs);
  }

  if (mUTC.minute != mServiceListMinute) // the current programmes in the service list could have changed
  {
    mServiceListMinute = mUTC.minute;
    mpServiceListHandler->update_view();
    _update_now_playing(); // the progress of the current programme
  }

  if (daysOffs != 0) // save a bit calculation time if local date is same than UTC date
  {
    _get_ymd_from_mod_julian_date(mLocalTime.year, mLocalTime.month, mLocalTime.day, iFibTimeInfo.ModJulianDate + daysOffs);
  }
  else
  {
    mLocalTime.year = mUTC.year;
    mLocalTime.month = mUTC.month;
    mLocalTime.day = mUTC.day;
  }

  if (Settings::Config::cbUseUtcTime.read().toBool())
  {
    _set_clock_text(_conv_to_time_str(mUTC.year, mUTC.month, mUTC.day, mUTC.hour, mUTC.minute, iFibTimeInfo.Second, true));
  }
  else
  {
    _set_clock_text(_conv_to_time_str(mLocalTime.year, mLocalTime.month, mLocalTime.day, mLocalTime.hour, mLocalTime.minute, iFibTimeInfo.Second, false));
  }
}

void DabRadio::_clean_screen(StatusInfo& ioStatusInfo)
{
  _clear_dl_form();
  if (!mIsScanning)
  {
    _show_dl_form_page(); // while scanning the scan message is kept
  }
  ui->lblServiceName->setText("");
  ui->lblServiceName->setToolTip("");
  ui->lblProgType->setText("");
  ui->lblProgType->setVisible(false);
  ui->lblServiceLogo->clear();
  ui->lblEpgNow->setText("");
  ui->lblEpgNow->setToolTip("");
  ui->lblEpgRemaining->setText("");
  ui->progEpg->setValue(0);
  mpTechDataWidget->cleanUp();
  _reset_status_info(ioStatusInfo);

  if (mLevelMeterMode == ELevelMeterMode::SnrMer)
  {
    ui->levelMeterLeft->set_value(0.0f);
    ui->levelMeterRight->set_value(0.0f);
  }
  else
  {
    ui->levelMeterLeft->set_value(-100.0f);
    ui->levelMeterRight->set_value(-100.0f);
  }
}

// called from the MP4 decoder or MP2 decoder
void DabRadio::slot_show_frame_errors(i32 iFrameErrors)
{
  if (!mIsChannelRunning.load())
  {
    return;
  }
  ui->tlFrameError->set_stage(_error_to_traffic_light_stage(iFrameErrors));
}

// called from the aac decoder
void DabRadio::slot_show_aac_errors(i32 iAacErrors)
{
  if (!mIsChannelRunning.load())
  {
    return;
  }
  ui->tlAacError->set_stage(_error_to_traffic_light_stage(iAacErrors));
}

TrafficLight::EStage DabRadio::_error_to_traffic_light_stage(const i32 iErrorCount)
{
  if (iErrorCount < 0)
  {
    return TrafficLight::EStage::Off;
  }
  if (iErrorCount == 0)
  {
    return TrafficLight::EStage::Green;
  }
  if (iErrorCount == 1)
  {
    return TrafficLight::EStage::YellowGreen;
  }
  if (iErrorCount <= 3)
  {
    return TrafficLight::EStage::Yellow;
  }
  if (iErrorCount <= 5)
  {
    return TrafficLight::EStage::RedYellow;
  }
  return TrafficLight::EStage::Red;
}

TrafficLight::EStage DabRadio::_fic_to_traffic_light_stage(const i32 iSuccessPercent)
{
  if (iSuccessPercent < 0)
  {
    return TrafficLight::EStage::Off;
  }
  if (iSuccessPercent >= 95)
  {
    return TrafficLight::EStage::Green;
  }
  if (iSuccessPercent >= 85)
  {
    return TrafficLight::EStage::YellowGreen;
  }
  if (iSuccessPercent >= 65)
  {
    return TrafficLight::EStage::Yellow;
  }
  if (iSuccessPercent >= 45)
  {
    return TrafficLight::EStage::RedYellow;
  }
  return TrafficLight::EStage::Red;
}

TrafficLight::EStage DabRadio::_rs_crc_to_traffic_light_stage(const bool iRsError, const bool iCrcError)
{
  if (iCrcError)
  {
    return TrafficLight::EStage::Red;
  }
  if (iRsError)
  {
    return TrafficLight::EStage::Yellow;
  }
  return TrafficLight::EStage::Green;
}

// called from the ficHandler
void DabRadio::slot_show_fic_status(const i32 iSuccessPercent, const f32 iBER) const
{
  if (!mIsChannelRunning.load())
  {
    return;
  }

  ui->tlFicError->set_stage(_fic_to_traffic_light_stage(iSuccessPercent));

  if (!mpSpectrumViewer->is_hidden())
  {
    mpSpectrumViewer->show_fic_ber(iBER);
  }
}

// called from the AudioManager
void DabRadio::slot_show_audio_buffer_filled_state(i32 iPercent, i32 iQualFillState, i32 iCorrDir) const
{
  const bool showRed = (iQualFillState != 0); // the buffer is currently filled to low or too high
  const bool showYellow = (iCorrDir != 0); // is currently an audio rate adaptioin running?

  TrafficLight::EStage stage;

  if (!showRed && !showYellow)
  {
    stage = TrafficLight::EStage::Green;
  }
  else if (showRed && showYellow)
  {
    stage = TrafficLight::EStage::RedYellow;
  }
  else if (!showRed && showYellow)
  {
    stage = TrafficLight::EStage::YellowGreen;
  }
  else
  {
    stage = TrafficLight::EStage::Red;
  }

  ui->tlAudioBuffer->set_stage(stage);
}

// called from the PAD handler
void DabRadio::slot_show_label(const QString& iLabel)
{
  if (mIsChannelRunning.load())
  {
    mDlText = iLabel;
    mDlText.remove(QChar('\0')); // null characters may trail the actual content
    ui->lblDynLabel->set_text(mDlText);
    _show_dl_form_page();
    _update_dl_form(); // the homepage might be taken from the text
  }

  // if DL text is ON, some work is still to be done
  FILE* const pDlTextFile = mpEpgMotHandler->get_dl_text_file();
  if ((pDlTextFile == nullptr) || (mDynLabelCache.add_if_new(iLabel)))
  {
    return;
  }

  QDateTime theDateTime = QDateTime::currentDateTime();
  fprintf(pDlTextFile,
          "%s.%s %4d-%02d-%02d %02d:%02d:%02d  %s\n",
          mChannelDesc.get_fId_or_ch().toUtf8().data(),
          mCurPrimaryAudioService.serviceLabel.toUtf8().data(),
          mLocalTime.year,
          mLocalTime.month,
          mLocalTime.day,
          mLocalTime.hour,
          mLocalTime.minute,
          mLocalTime.second,
          iLabel.toUtf8().data());
}

// called from the PAD handler, an empty info clears the DL Plus rows (the rows are kept to avoid layout jumps)
void DabRadio::slot_show_dl_plus(const SDlPlusInfo& iInfo)
{
  if (!mIsChannelRunning.load())
  {
    return;
  }

  if (!(iInfo.others == mDlPlusInfo.others))
  {
    mDlExtraIdx = 0; // start the further information from the beginning
    mDlExtraTimer.stop(); // restarted with the full interval in _update_dl_form()
  }
  mDlPlusInfo = iInfo;
  _update_dl_form();

  // DL+ indicator: steady while valid DL+ tags are present, flickering on each new DL+ data (like the SPI indicators),
  // an empty info (clearing the DL+ display) switches it off
  const bool hasDlPlus = !iInfo.is_empty();
  _set_status_info_available(mStatusInfo.DlPlus, hasDlPlus);
  if (hasDlPlus)
  {
    if (!mDlPlusActivityTimer.isActive())
    {
      _set_status_info_status(mStatusInfo.DlPlus, true);
    }
    mDlPlusActivityTimer.start();
  }
}

void DabRadio::slot_set_stereo(const bool iStereo)
{
  _set_status_info_status(mStatusInfo.Stereo, iStereo);
}

void DabRadio::slot_show_tii(const std::vector<STiiResult>& iTiiList)
{
  if (mpMapViewer != nullptr)
  {
    mpMapViewer->set_snr(mChannelDesc.snrLast);
  }
  mpTiiManager->show_tii(iTiiList);

  if (mpDeepScanCollector != nullptr)
  {
    mpDeepScanCollector->add_tii(iTiiList);
  }
}

void DabRadio::slot_show_spectrum(i32 /*amount*/) const
{
  if (!mIsChannelRunning.load())
  {
    return;
  }

  mpSpectrumViewer->show_spectrum(mpInputDevice->getVFOFrequency());
}

void DabRadio::slot_show_cir() const
{
  if (!mIsChannelRunning.load() || mpCirViewer->is_hidden())
  {
    return;
  }

  mpCirViewer->show_cir();
}

void DabRadio::slot_show_iq(i32 iAmount, f32 iAvg) const
{
  if (!mIsChannelRunning.load())
  {
    return;
  }

  mpSpectrumViewer->show_iq(iAmount, iAvg);
}

void DabRadio::slot_show_lcd_data(const OfdmDecoder::SLcdData& iQD)
{
  if (!mIsChannelRunning.load() || mNumPendingStarts > 0)
  {
    return;
  }

  // The SNR/MER could swing-in for a while, so check if it's within a reasonable range
  if (std::abs(iQD.SNR - mChannelDesc.snrLast) < 0.5f)
  {
    mChannelDesc.deferredData.snr = iQD.SNR;
  }

  if (std::abs(iQD.MER - mChannelDesc.merLast) < 0.5f)
  {
    mChannelDesc.deferredData.mer = iQD.MER;
  }

  mChannelDesc.snrLast = iQD.SNR;
  mChannelDesc.merLast = iQD.MER;

  ui->tlCoherent->set_stage(iQD.CoherentReady ? TrafficLight::EStage::Green : TrafficLight::EStage::RedYellow);
  ui->signalBars->set_snr(iQD.SNR);

  if (mLevelMeterMode == ELevelMeterMode::SnrMer)
  {
    ui->levelMeterLeft->set_value(iQD.SNR);
    ui->levelMeterRight->set_value(iQD.MER);
  }

  if (!mpSpectrumViewer->is_hidden())
  {
    mpSpectrumViewer->show_lcd_data(iQD.CurOfdmSymbolNo, iQD.MER, iQD.TestData1, iQD.TestData2, iQD.MeanSigmaSqFreqCorr, iQD.SNR);
  }
}

void DabRadio::slot_show_digital_peak_and_rms_level(const f32 iLevelPeak, const f32 iLevelRms) const
{
  if (!mIsChannelRunning.load())
  {
    return;
  }

  mpSpectrumViewer->show_digital_peak_and_rms_level(iLevelPeak, iLevelRms);
}

void DabRadio::slot_pad_mot_progress(const i32 iPercent) const
{
  mpMotSlideProgress->do_progress(iPercent);
}

// called from the MP4 decoder
void DabRadio::slot_show_rs_corrections(const i32 iRsError, const i32 iCrcError)
{
  if (!mIsChannelRunning)
  {
    return;
  }

  ui->tlRsCrcError->set_stage(_rs_crc_to_traffic_light_stage(iRsError > 0, iCrcError > 0));

  if (!mpTechDataWidget->isHidden())
  {
    mpTechDataWidget->slot_show_rs_corrections(iRsError, iCrcError);
  }
}

// called from the MP4 decoder
void DabRadio::slot_show_rs_errors(const i32 iRsErrors) const
{
  if (!mIsChannelRunning)
  {
    return;
  }

  if (!mpTechDataWidget->isHidden())
  {
    mpTechDataWidget->slot_show_rs_errors(iRsErrors);
  }
}

// called from the MP4 decoder
void DabRadio::slot_show_iterative_decoding(const i32 iNumCodewords, const i32 iUncorrBefore, const i32 iUncorrAfter) const
{
  if (!mIsChannelRunning)
  {
    return;
  }

  ui->rsDecodingMeter->set_values(iNumCodewords, iUncorrBefore, iUncorrAfter);
}

// called from the DAB processor
void DabRadio::slot_show_clock_error(const f32 e) const
{
  if (!mIsChannelRunning.load())
  {
    return;
  }
  if (!mpSpectrumViewer->is_hidden())
  {
    mpSpectrumViewer->show_clock_error(e);
  }
}

// called from the phasesynchronizer
void DabRadio::slot_show_correlation(const f32 iThreshold, const QVector<i32>& iV)
{
  if (!mIsChannelRunning.load())
  {
    return;
  }

  mpSpectrumViewer->show_correlation(iThreshold, iV, mpTiiManager->get_transmitter_ids());
  mChannelDesc.nrTransmitters = iV.size();
}

[[maybe_unused]] static QString hex_to_str(i32 v)
{
  QString res;
  for (i32 i = 0; i < 4; i++)
  {
    u8 t = (v & 0xF000) >> 12;
    QChar c = t <= 9 ? (char)('0' + t) : (char)('A' + t - 10);
    res.append(c);
    v <<= 4;
  }
  return res;
}

// a slot, called by the fib processor
void DabRadio::slot_name_of_ensemble(const i32 iEId, const QString& iEnsName, const QString& iEnsNameShort)
{
  // qCDebug(sLogRadioInterface) << Q_FUNC_INFO << iEId << iEnsName << iEnsNameShort;

  if (!mIsChannelRunning.load())
  {
    return;
  }

  _display_ensemble_name(iEnsName, static_cast<u32>(iEId));

  mChannelDesc.ensembleName = iEnsName;
  mChannelDesc.ensembleNameShort = iEnsNameShort;
  mChannelDesc.Eid = iEId;
  mpEpgMotHandler->set_channel_info(mChannelDesc.get_fId_or_ch_descr(), iEnsName);
  mpEpgCache->set_ensemble_info(mChannelDesc.get_fId_or_ch(), iEnsName); // only stored if the cache is opened for the ensemble (channel or FId)
  mpTiiManager->set_channel_info(mChannelDesc.get_fId_or_ch(),
                                 mChannelDesc.Eid,
                                 mChannelDesc.deferredData.countryName.value_or("-"),
                                 mChannelDesc.get_type_info());
  if (!mChannelDesc.itu_code_decoded)
  {
    _check_for_itu_code();
  }
}

// closes the FIB window without changing the stored visibility state (used on channel stop and shutdown)
void DabRadio::_close_fib_content_table()
{
  if (mpFibContentTable == nullptr)
  {
    return;
  }

  mFibTableClosedByApp = true;
  mpFibContentTable->hide();
  mpFibContentTable.reset();
  if (mpFibWindowWatcher != nullptr)
  {
    mpFibWindowWatcher->attach(nullptr);
  }
  mFibTableClosedByApp = false;
}

void DabRadio::_slot_handle_content_button()
{
  if (mpDabProcessor == nullptr)
  {
    return;
  }

  if (mpFibContentTable != nullptr)
  {
    const bool isShown = mpFibContentTable->is_visible();
    mpFibContentTable->hide();
    mpFibContentTable.reset();
    if (mpFibWindowWatcher != nullptr)
    {
      mpFibWindowWatcher->attach(nullptr);
    }
    if (isShown) return;
  }

  i32 numCols = 0;
  const QStringList s = mpDabProcessor->get_fib_decoder()->get_fib_content_str_list(numCols); // every list entry is one line
  mpFibContentTable.reset(new FibContentTable(this, &Settings::Storage::instance(), mChannelDesc.get_fId_or_ch_descr(), numCols));
  connect(mpFibContentTable.get(), &FibContentTable::signal_go_service_id, this, &DabRadio::slot_handle_fib_content_selector);

  for (const auto& sl : s)
  {
    mpFibContentTable->add_line(sl);
  }
  mpFibContentTable->show();
  mpFibContentTable->set_current_service(mCurPrimaryAudioService.SId);
  if (mpFibWindowWatcher != nullptr)
  {
    mpFibWindowWatcher->attach(mpFibContentTable->get_widget());
  }
}

void DabRadio::_slot_handle_next_service_button()
{
  mpServiceListHandler->jump_entries(+1);
}

void DabRadio::_slot_handle_file_looped()
{
  if (mNumPendingStarts == 0)
  {
    mIsPlayTimeValid = false;
  }

  if (mpDeepScanCollector != nullptr)
  {
    mDeepScanEndTimer.start(); // the file reader waits at the file end, as it is not acknowledged here
    return;
  }

  _handle_file_end();

  if (mpInputDevice != nullptr) // in fast mode, the file reader waits until the file end is handled
  {
    mpInputDevice->acknowledge_file_looped();
  }
}

void DabRadio::_handle_file_end()
{
  // do nothing while the user holds the slider handle (e.g. moved to the file end)
  if (mIsScanning || !mIsFileMode || ui->sliderFilePos->isSliderDown())
  {
    return;
  }

  switch (static_cast<EFileEndAction>(ui->cmbFileEndAction->currentIndex()))
  {
  case EFileEndAction::Stop:            _set_file_paused(true); break; // the reader has already wrapped to the file begin
  case EFileEndAction::Loop:            break;
  case EFileEndAction::AutoNextService: _slot_handle_next_service_button(); break;
  }
}

// Let a left click on the slider groove jump directly to the click position (instead of doing a page step)
class FileSliderStyle : public QProxyStyle
{
public:
  i32 styleHint(StyleHint iHint, const QStyleOption* ipOption, const QWidget* ipWidget, QStyleHintReturn* opReturnData) const override
  {
    if (iHint == SH_Slider_AbsoluteSetButtons)
    {
      return Qt::LeftButton;
    }
    return QProxyStyle::styleHint(iHint, ipOption, ipWidget, opReturnData);
  }
};

static QString format_play_time(const f32 iTime_s)
{
  const i32 t = (i32)iTime_s;
  if (t >= 3600)
  {
    return QString("%1:%2:%3").arg(t / 3600).arg((t / 60) % 60, 2, 10, QChar('0')).arg(t % 60, 2, 10, QChar('0'));
  }
  return QString("%1:%2").arg(t / 60).arg(t % 60, 2, 10, QChar('0'));
}

void DabRadio::_initialize_file_player_bar()
{
  ui->lblFileName->set_elide_mode(ElidedLabel::EElideMode::Path);
  ui->sliderFilePos->setFixedHeight(31);
  ui->sliderFilePos->setStyleSheet("QSlider::handle:horizontal { width:  16px; margin-top: -9px;  margin-bottom: -9px; border-radius: 5px; }");
  auto* const pSliderStyle = new FileSliderStyle;
  pSliderStyle->setParent(ui->sliderFilePos); // the widget does not take the ownership of the style
  ui->sliderFilePos->setStyle(pSliderStyle);

  connect(ui->sliderFilePos, &QSlider::sliderPressed, this, &DabRadio::_slot_file_slider_pressed);
  connect(ui->sliderFilePos, &QSlider::sliderReleased, this, &DabRadio::_slot_file_slider_released);
  connect(ui->sliderFilePos, &QSlider::sliderMoved, this, &DabRadio::_slot_file_slider_moved);
  connect(ui->btnFilePlayPause, &QPushButton::clicked, this, &DabRadio::_slot_handle_file_play_pause_button);
  connect(ui->btnFileFast, &QPushButton::toggled, this, &DabRadio::_slot_handle_file_fast_button);
}

// called after a new file reader was created
void DabRadio::_setup_file_player_bar(const QString& iFileName)
{
  // the label does not widen the window (size policy "Ignored"), so folder names in the middle of a long path are
  // replaced with "…" and the full path is in the tooltip
  ui->lblFileName->set_full_text(to_display_path(iFileName));
  ui->lblFileName->setToolTip(QDir::toNativeSeparators(iFileName));

  mFileTotalTimeText = format_play_time(mpInputDevice->get_file_duration_s());
  mFileSliderMovementPos = -1;
  _set_file_paused(false); // a new file reader always starts playing
  ui->sliderFilePos->setValue(0);
  ui->lblFileTime->setText(format_play_time(0) + " / " + mFileTotalTimeText);
  // keep the label width stable while the elapsed time is counting up (assume equal width digits)
  ui->lblFileTime->setMinimumWidth(ui->lblFileTime->fontMetrics().horizontalAdvance(mFileTotalTimeText + " / " + mFileTotalTimeText));
  _show_file_player_bar(true);
}

void DabRadio::_show_file_player_bar(const bool iShow)
{
  if (ui->frmFilePlayer->isHidden() != iShow)
  {
    return; // no change
  }

  ui->frmFilePlayer->setVisible(iShow);

  // The main window has a fixed height (determined at startup without the bar), so add the bar height to it.
  // Otherwise, the left (service list) and right column would stretch differently and their bottom rows would not be aligned anymore.
  // Always calculate from the startup height, as the window may have already grown with the layout minimum size meanwhile.
  i32 barHeight = 0;
  if (iShow)
  {
    ui->frmFilePlayer->ensurePolished(); // the style (sheet) is applied not before the bar is visible
    barHeight = ui->frmFilePlayer->sizeHint().height() + layout()->spacing();
  }
  setFixedHeight(mWindowBaseHeight + barHeight);
}

void DabRadio::_enable_file_player_controls(const bool iEnable) const
{
  ui->btnFilePlayPause->setEnabled(iEnable);
  ui->btnFileFast->setEnabled(iEnable);
  ui->sliderFilePos->setEnabled(iEnable);
  ui->cmbFileEndAction->setEnabled(iEnable);
}

void DabRadio::_set_file_paused(const bool iPaused)
{
  mFilePaused = iPaused;
  ui->btnFilePlayPause->setIcon(QIcon(mFilePaused ? ":res/icons/play24.svg" : ":res/icons/pause24.svg"));

  if (mpInputDevice != nullptr && mIsFileMode)
  {
    mpInputDevice->set_file_paused(mFilePaused);
  }
}

void DabRadio::_slot_handle_file_play_pause_button()
{
  _set_file_paused(!mFilePaused);
}

void DabRadio::_slot_handle_file_fast_button(const bool iChecked)
{
  // jade like the play/pause button, orange while active
  ui->btnFileFast->setStyleSheet(get_bg_style_sheet(iChecked ? 0xF08020 : 0x3C9C64));
  _update_file_fast_mode();
}

// The FIB data evaluation and the service start need real time, so a (short) file could be over before any data is collected.
// Therefore, while playing the fast mode begins not before the services are started.
void DabRadio::_update_file_fast_mode()
{
  // a scan starts no services with audio, so the file can be read fast from its beginning
  const bool isFast = mIsFileMode && (mIsScanning || (ui->btnFileFast->isChecked() && mFileServicesStarted));

  // disconnect the audio before the file gets fast
  mpAudioManager->set_fast_playback(isFast);
  ui->tlAudioBuffer->setEnabled(!isFast); // shown off if disabled

  if (mpInputDevice != nullptr && mIsFileMode)
  {
    mpInputDevice->set_file_fast_mode(isFast);
  }
}

void DabRadio::_slot_file_progress(const i32 iPerMill, const f32 iElapsed_s)
{
  if (mFileSliderMovementPos < 0) // suppress slider update while mouse move on slider
  {
    ui->sliderFilePos->setValue(iPerMill);
  }
  ui->lblFileTime->setText(format_play_time(iElapsed_s) + " / " + mFileTotalTimeText);

  if (mpDeepScanCollector != nullptr)
  {
    mpEnsembleList->set_deep_scan_file_progress(iPerMill);
  }

  if (mpInputDevice != nullptr) // in fast mode, the file reader waits if the GUI cannot follow
  {
    mpInputDevice->acknowledge_file_progress();
  }
}

void DabRadio::_slot_file_slider_pressed()
{
  // with a click on the groove the slider has already jumped to the click position here
  _slot_file_slider_moved(ui->sliderFilePos->value());
}

void DabRadio::_slot_file_slider_released()
{
  mFileSliderMovementPos = -1;
}

void DabRadio::_slot_file_slider_moved(const i32 iPerMill)
{
  if (mpInputDevice == nullptr || !mIsFileMode)
  {
    return;
  }
  mFileSliderMovementPos = iPerMill; // iPerMill = [0; 1000]
  mIsPlayTimeValid = false;
  mpInputDevice->jump_to_file_pos_per_mill(iPerMill);
}

void DabRadio::_slot_handle_target_service_button()
{
  mpServiceListHandler->jump_entries(0);
}

// In those case we are sure not to have an operating dabProcessor, we hide some buttons
void DabRadio::_enable_ui_elements_for_safety(const bool iEnable) const
{
  ui->ledFilterInServiceList->setEnabled(iEnable);
  _enable_dab_processor_dependent_buttons();
}

// These buttons are only usable with a running channel (DAB processor), so their state is derived from the current operating state
void DabRadio::_enable_dab_processor_dependent_buttons() const
{
  const bool isRunning = mIsChannelRunning && mpDabProcessor != nullptr;
  const bool hasSamples = isRunning && !mIsEtiMode; // there are no samples or soft bits available with ETI input

  ui->btnTechDetails->setEnabled(isRunning);
  ui->btnFib->setEnabled(isRunning && !mIsScanning);
  ui->btnCir->setEnabled(hasSamples);
  ui->btnTii->setEnabled(hasSamples);
  ui->btnDumpRaw->setEnabled(hasSamples && !mIsScanning);
  ui->btnDumpEti->setEnabled(hasSamples && !mIsScanning);
}

void DabRadio::_slot_handle_mute_button()
{
  _slot_update_mute_state(!mMutingActive);
}

void DabRadio::_slot_update_mute_state(const bool iMute)
{
  mMutingActive = iMute;
  // neutral button while audio is playing, red only as a warning while muted
  ui->btnMuteAudio->setStyleSheet(mMutingActive ? get_bg_style_sheet(0xFF3C3C, Qt::white) : QString());
  ui->btnMuteAudio->setIcon(QIcon(mMutingActive ? ":res/icons/muted24.svg" : ":res/icons/unmuted24.svg"));
  ui->btnMuteAudio->setIconSize(QSize(24, 24));
  ui->btnMuteAudio->setFixedSize(QSize(32, 32));
  mpAudioManager->slot_set_mute(mMutingActive);
}

void DabRadio::_set_map_button(const EMapButtonState iMapButtonState) const
{
  switch (iMapButtonState)
  {
  case EMapButtonState::Off:
    ui->btnMap->set_indicator_active(false);
    ui->btnMap->setEnabled(!mIsEtiMode);
    break;
  case EMapButtonState::On:
    ui->btnMap->set_indicator_active(true);
    ui->btnMap->setEnabled(!mIsEtiMode);
    break;
  }

  ui->btnMap->setFixedSize(QSize(32, 32));
}

QString DabRadio::_get_scan_message(const bool iEndMsg) const
{
  QString s = "<span style='color:yellow;'>";
  s += (iEndMsg ? "Scan ended - Select a service on the left" : "Scanning " + mChannelDesc.get_type_info());
  s += "</span>";
  s += "<br><span style='color:lightblue; font-size:small;'>Found DAB ensembles: " + QString::number(mScanResult.nrChannels) + "</span>";
  s += "<br><span style='color:lightblue; font-size:small;'>Found audio services: " + QString::number(mScanResult.nrAudioServices) + "</span>";
  s += "<br><span style='color:lightblue; font-size:small;'>Found packet services: " + QString::number(mScanResult.nrNonAudioServices) + "</span>";
  return s;
}
