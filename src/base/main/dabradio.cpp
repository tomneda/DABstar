/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C)  2015, 2016, 2017, 2018, 2019, 2020, 2021
 *    Jan van Katwijk (J.vanKatwijk@gmail.com)
 *    Lazy Chair Computing
 *
 *    This file is part of the Qt-DAB
 *
 *    Qt-DAB is free software; you can redistribute it and/or modify
 *    it under the terms of the GNU General Public License as published by
 *    the Free Software Foundation; either version 2 of the License, or
 *    (at your option) any later version.
 *
 *    Qt-DAB is distributed in the hope that it will be useful,
 *    but WITHOUT ANY WARRANTY; without even the implied warranty of
 *    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *    GNU General Public License for more details.
 *
 *    You should have received a copy of the GNU General Public License
 *    along with Qt-DAB; if not, write to the Free Software
 *    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#include "dabradio.h"
#include "ui_dabradio.h"
#include "dab_tables.h"
#include "techdata.h"
#include "service_list_handler.h"
#include "setting_helper.h"
#include "qt_compat.h"
#include "epg_manager.h"
#include "deep_scan_collector.h"
#include "epg_cache.h"
#include "epg_viewer.h"
#include "map_viewer.h"
#include "updatechecker.h"
#include "updatedialog.h"
#include "appversion.h"
#include "spectrum_viewer.h"
#include "cir_viewer.h"
#include "configuration.h"
#include "ensemble_list.h"
#include "itu_regions.h"
#include "audio_manager.h"
#include "audio_pipeline.h"
#include "mot_slide_progress.h"
#include "mot_content_types.h"
#include "window_visibility_watcher.h"
#include "gui_helpers.h"
#include "dab_database.h"
#include "logo_cache.h"
#include "app_paths.h"
#include <QApplication>
#include <QPainter>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QCheckBox>
#include <QVBoxLayout>
#include <QPushButton>
#include <array>
#include <algorithm>
#include <iterator>
#include <map>
#include <span>

#if defined(_WIN32)
  #include <windows.h>
#else
  #include <unistd.h>
#endif

// Q_LOGGING_CATEGORY(sLogDabRadio, "DabRadio", QtDebugMsg)
Q_LOGGING_CATEGORY(sLogDabRadio, "DabRadio", QtInfoMsg)

DabRadio::DabRadio(QSettings* const ipSettings, const DabDatabase& iDabDatabase, const i32 iDataPort, QWidget* iParent)
  : QWidget(iParent)
  , mDbFileName(QDir::toNativeSeparators(iDabDatabase.get_db().databaseName()))
  , ui(new Ui_DabRadio)
  , mpSpectrumBuffer(sRingBufferFactoryCmplx.get_ringbuffer(RingBufferFactory<cf32>::EId::SpectrumBuffer).get())
  , mpIqBuffer(sRingBufferFactoryCmplx.get_ringbuffer(RingBufferFactory<cf32>::EId::IqBuffer).get())
  , mpCarrBuffer(sRingBufferFactoryFloat.get_ringbuffer(RingBufferFactory<f32>::EId::CarrBuffer).get())
  , mpResponseBuffer(sRingBufferFactoryFloat.get_ringbuffer(RingBufferFactory<f32>::EId::ResponseBuffer).get())
  , mpFrameBuffer(sRingBufferFactoryUInt8.get_ringbuffer(RingBufferFactory<u8>::EId::FrameBuffer).get())
  , mpDataBuffer(sRingBufferFactoryUInt8.get_ringbuffer(RingBufferFactory<u8>::EId::DataBuffer).get())
  , mpAudioBufferFromDecoder(sRingBufferFactoryInt16.get_ringbuffer(RingBufferFactory<i16>::EId::AudioFromDecoder).get())
  , mpAudioBufferToOutput(sRingBufferFactoryInt16.get_ringbuffer(RingBufferFactory<i16>::EId::AudioToOutput).get())
  , mpTechDataBuffer(sRingBufferFactoryInt16.get_ringbuffer(RingBufferFactory<i16>::EId::TechDataBuffer).get())
  , mpCirBuffer(sRingBufferFactoryCmplx.get_ringbuffer(RingBufferFactory<cf32>::EId::CirBuffer).get())
  , mpSpectrumViewer(new SpectrumViewer(this, ipSettings, mpSpectrumBuffer, mpIqBuffer, mpCarrBuffer, mpResponseBuffer))
  , mpCirViewer(new CirViewer(mpCirBuffer))
  , mpConfig(new Configuration(this))
  , mpItuTables(new ItuTables())
  , mOpenFileDialog(ipSettings)
  , mpDeviceSelector(create_device_selector(ipSettings))
{
  // "mProcessParams" is introduced to reduce the number of parameters for the dabProcessor
  mProcessParams.spectrumBuffer = mpSpectrumBuffer;
  mProcessParams.iqBuffer = mpIqBuffer;
  mProcessParams.carrBuffer = mpCarrBuffer;
  mProcessParams.responseBuffer = mpResponseBuffer;
  mProcessParams.frameBuffer = mpFrameBuffer;
  mProcessParams.cirBuffer = mpCirBuffer;
  mProcessParams.threshold = 3.0f;
  mProcessParams.tiiFramesToCount = 8;

  // set on top or not? checked at start up
  if (Settings::Config::cbAlwaysOnTop.read().toBool())
  {
    setWindowFlags(windowFlags() | Qt::WindowStaysOnTopHint);
  }

  ui->setupUi(this);


  setWindowTitle(PRJ_NAME);

  ui->frmFilePlayer->hide(); // only visible while playing a file, must be hidden before the (fixed) window height is determined
  Settings::Main::posAndSize.read_widget_geometry(this, false, true);
  Settings::Main::cmbFileEndAction.register_widget_and_update_ui_from_setting(ui->cmbFileEndAction, "Loop");

  mpServiceListHandler.reset(new ServiceListHandler(iDabDatabase, ui->tblServiceList));
  mpLogoCache = std::make_unique<LogoCache>(QDir(get_app_cache_dir()).filePath("station_logos"));
  mpServiceListHandler->set_logo_provider([this](const u8 iEcc, const u32 iSId) { return mpLogoCache->get(iEcc, iSId); });
  mpServiceListHandler->set_programme_provider([this](const u32 iSId) { return _get_current_programme_text(iSId); });
  mpTechDataWidget.reset(new TechData(this, mpTechDataBuffer));
  mpEnsembleList.reset(new EnsembleList(iDabDatabase));
  mpMotSlideProgress.reset(new MotSlideProgress(ui->gapProgBarMot));

  qDebug("Using Qt version: " QT_VERSION_STR);

  _initialize_traffic_lights();
  _initialize_audio_output();
  _initialize_epg_mot_handler();
  _initialize_epg();
  _initialize_tii_manager();
  _initialize_signal_slot_connections();
  _initialize_ui_elements();
  _initialize_service_filter();
  _initialize_ensemble_list();
  _initialize_indicator_buttons();
  _initialize_status_info();
  _initialize_dynamic_label();
  _initialize_version_and_copyright_info();
  _initialize_device_selector(mChannelDesc);

  // The fixed window height was determined above, before e.g. the service status labels were created and the service label font
  // was set. Raise it to the now larger minimum layout height, otherwise the right tool dock gets squeezed (smaller button spacing).
  // The cached sizes of the widgets and the nested layouts are updated not before the window is shown, so invalidate them first.
  for (QWidget* const pWidget : findChildren<QWidget*>())
  {
    pWidget->updateGeometry();
  }
  for (QLayout* const pLayout : findChildren<QLayout*>())
  {
    pLayout->invalidate();
  }
  setFixedHeight(std::max(height(), minimumSizeHint().height()));
  mWindowBaseHeight = height();

  mpEpgMotHandler->show_pause_slide();
  _set_clock_text();

  _get_local_position_from_config(mLocalPos);
  mpTiiManager->set_local_pos(mLocalPos);

  _slot_update_coherent_ui();
  connect(mpConfig->cbCoherentDemod, &QCheckBox::stateChangedSubst, this, &DabRadio::_slot_update_coherent_ui);
  mpServiceListHandler->reload_from_db();

#ifdef DATA_STREAMER
  dataStreamer = new tcpServer(iDataPort);
#else
  (void)iDataPort;
#endif

  connect(ui->btnMap, &QPushButton::clicked, this,  &DabRadio::_slot_handle_map_button);
  connect(ui->btnEpg, &QPushButton::clicked, this, &DabRadio::_slot_handle_epg_button);
  connect(ui->btnJournaline, &QPushButton::clicked, this, &DabRadio::_slot_handle_journaline_button);
  connect(this, &DabRadio::signal_dab_processor_started, mpSpectrumViewer.get(), &SpectrumViewer::slot_update_settings);
  connect(ui->btnConfig, &QPushButton::clicked, this, &DabRadio::_slot_handle_config_button);

  _initialize_and_start_timers();

  _show_or_hide_windows_from_config();

  // Preselect if it is device or file mode, this finally starts the DAB processor
  const i32 deviceFilePlayerId = Settings::Main::varDeviceFilePlayerId.read().toInt(); // device or file player?

  _slot_service_list_src_change(deviceFilePlayerId);
  _restore_map_viewer_from_config(); // needs the device or file mode

  QTimer::singleShot(5000, this, &DabRadio::_slot_check_for_update);
}

DabRadio::~DabRadio()
{
  mpAudioManager.reset(); // shut down audio thread before UI is deleted

  delete ui;

  qCInfo(sLogDabRadio) << "RadioInterface is deleted";
}

void DabRadio::_slot_device_selected(const QString& iDeviceName)
{
  assert(!mIsFileMode);
  // _stop_scanning(mChannelDesc);
  mChannelDesc.set_device_name(iDeviceName);
  Settings::Main::varSdrDevice.write(iDeviceName);
  _create_new_input_device_and_dab_processor(iDeviceName);
  const QString ch = Settings::Main::varPresetCh.read().toString();
  const u32 sIdNext = Settings::Main::varPresetCSId.read().toUInt();
  if (!ch.isEmpty() && ch != "0")
  {
    emit signal_fid_or_ch_selected(ch, sIdNext);
  }
}

// might be called when scanning only from DAB processor and security timer
void DabRadio::_slot_no_dip_sync_found()
{
  if (mNumPendingStarts > 0)
  {
    return;
  }

  if (_is_deep_scan_reading_file())
  {
    return; // the signal was already found, it may be lost for some time within the file
  }

  mScanSecurityTimer.stop();
  if (mDipSyncState != EDipSyncState::DipNotFound) // avoid repeated calls to the ensemble list
  {
    mDipSyncState = EDipSyncState::DipNotFound;
    _inform_ensemble_list(mChannelDesc.get_ident_info(), EInfoReason::NoNullSymbDet);
  }
}

void DabRadio::_slot_dip_sync_found()
{
  mDipSyncState = EDipSyncState::DipFound;
}

// triggers when the security timer timed-out to ensure a stable behavior
void DabRadio::_slot_scanning_security_timeout()
{
  qCWarning(sLogDabRadio).noquote() << "Scanning security timeout triggered for" << mChannelDesc.get_type_info() << " (too weak signal received)";
  _inform_ensemble_list(mChannelDesc.get_ident_info(), (mDipSyncState == EDipSyncState::DipFound ? EInfoReason::WeakSignalDet : EInfoReason::NoNullSymbDet));
}

// sendDatagram is triggered by the ip handler,
void DabRadio::slot_send_datagram(i32 iLength)
{
  auto* const localBuffer = make_vla(u8, iLength);

  if (mpDataBuffer->get_ring_buffer_read_available() < iLength)
  {
    qWarning() << "slot_send_datagram: not enough data in ring buffer";
    return;
  }

  mpDataBuffer->get_data_from_ring_buffer(localBuffer, iLength);
}

//
// tdcData is triggered by the backend.
void DabRadio::slot_handle_tdc_data(i32 iFrameType, i32 iLength)
{
  qCDebug(sLogDabRadio) << Q_FUNC_INFO << iFrameType << iLength;
#ifdef DATA_STREAMER
  auto* const localBuffer = make_vla(u8, iLength + 8);
#endif
  (void)iFrameType;
  if (!mIsChannelRunning)
  {
    return;
  }
  if (mpDataBuffer->get_ring_buffer_read_available() < iLength)
  {
    qWarning() << "slot_handle_tdc_data: not enough data in ring buffer";
    return;
  }

  // dump data to screen
  // mpDataBuffer->get_data_from_ring_buffer(localBuffer, iLength);
  // qCDebug(sLogRadioInterface) << "tdcData: " << QString::fromWCharArray(reinterpret_cast<wchar_t *>(localBuffer), iLength);

#ifdef DATA_STREAMER
  localBuffer[0] = 0xFF;
  localBuffer[1] = 0x00;
  localBuffer[2] = 0xFF;
  localBuffer[3] = 0x00;
  localBuffer[4] = (iLength & 0xFF) >> 8;
  localBuffer[5] = iLength & 0xFF;
  localBuffer[6] = 0x00;
  localBuffer[7] = iFrameType == 0 ? 0 : 0xFF;
  if (mIsChannelRunning)
  {
    dataStreamer->sendData(std::span(localBuffer, iLength + 8));
  }
#endif
}

/**
  * If a change is detected, we have to restart the selected
  * service - if any. If the service is a secondary service,
  * it might be the case that we have to start the main service
  * how do we find that?
  *
  * Response to a signal, so we presume that the signaling body exists
  * signal may be pending though
  */
void DabRadio::slot_change_in_configuration()
{
  qCWarning(sLogDabRadio) << "Configuration change is not supported yet -> Consider providing sample data where such a configuration change happens";
}

void DabRadio::_slot_terminate_process()
{
  sIsTerminating = true;

  if (mIsScanning)
  {
    _stop_scanning(mChannelDesc);
  }

  slot_map_terminate();

  mIsChannelRunning.store(false);
  _adapt_gui_for_device_or_file_play(false);
  mpTiiManager->hide_tii_display();

  Settings::Main::posAndSize.write_widget_geometry(this);

  mpConfig->save_position_and_config();

#ifdef  DATA_STREAMER
  qInfo() << "going to close the dataStreamer";
  delete        dataStreamer;
#endif

  mDisplayTimer.stop();
  mEnsListRetriggerTimer.stop();
  mScanSecurityTimer.stop();
  mpEpgViewer.reset();

  mpAudioManager->stop_audio_output();

  mpEpgMotHandler->close_dl_text_file();

  if (mpDabProcessor != nullptr)
  {
    mpDabProcessor->stop();
  }

  mpTechDataWidget->hide();

  _close_fib_content_table();

  // mBandHandler.saveSettings();
  // mBandHandler.hide();

  mpAudioManager->stop_all_dumping();
  _stop_source_dumping(mDumpStatus);

  mpConfig->hide();
  usleep(1000);    // pending signals

  // everything should be halted by now
  mpSpectrumViewer->hide();
  mpCirViewer->hide();

  mpDabProcessor.reset();
  mpInputDevice.reset();

  qInfo() << "Terminated DAB radio";
}

void DabRadio::_slot_handle_device_widget_button() const
{
  if (mpInputDevice == nullptr)
  {
    return;
  }

  mpInputDevice->setVisible(mpInputDevice->isHidden());
}


////////////////////////////////////////////////////////////////////////////

void DabRadio::slot_set_stream_selector(i32 iIndex)
{
  if (!mIsChannelRunning)
  {
    return;
  }

  mpAudioManager->slot_set_audio_device(mpConfig->cmbSoundOutput->itemData(iIndex).toByteArray());
}

void DabRadio::_slot_handle_tech_detail_button()
{
  if (!mIsChannelRunning)
  {
    return;
  }

  mpTechDataWidget->setVisible(mpTechDataWidget->isHidden());
}

void DabRadio::_slot_handle_cir_button()
{
  if (!mIsChannelRunning || mIsEtiMode)
    return;

  mpCirViewer->setVisible(mpCirViewer->is_hidden());
}

void DabRadio::_slot_handle_open_sls_folder_button() const
{
  open_folder_and_select_file(mpEpgMotHandler->get_last_saved_sls_path(), mpEpgMotHandler->get_sls_folder());
}

void DabRadio::_slot_handle_reset_button()
{
  if (!mIsChannelRunning)
  {
    return;
  }

  _stop_scanning(mChannelDesc);
  _stop_channel();
  mChannelDesc.clean_channel();
  _start_channel(mChannelDesc.get_fId_or_ch(), mChannelDesc.get_sId_next());
}

void DabRadio::_slot_handle_set_to_defaults_button()
{
  const QFileInfo settingsFileInfo(Settings::Storage::instance().fileName());
  const SSetToDefaultsOptions defaultOptions;

  QDialog dialog(mpConfig.get());
  dialog.setWindowFlag(Qt::Tool, true); // does not generate a task bar icon
  dialog.setWindowTitle(PRJ_NAME " - Set Defaults");

  auto* const pLayout = new QVBoxLayout(&dialog);

  auto* const pHeader = new QLabel("<p><b>Select what should be reset:</b></p>", &dialog);
  pHeader->setTextFormat(Qt::RichText);
  pLayout->addWidget(pHeader);

  // adds a check box with an indented explanation below it
  const auto add_check_box = [&dialog, pLayout](const QString& iText, const QString& iHint, const bool iChecked) -> QCheckBox*
  {
    auto* const pCheckBox = new QCheckBox(iText, &dialog);
    pCheckBox->setChecked(iChecked);
    pLayout->addWidget(pCheckBox);

    auto* const pHint = new QLabel(iHint, &dialog);
    pHint->setTextFormat(Qt::RichText);
    pHint->setWordWrap(true);
    pHint->setTextInteractionFlags(Qt::TextSelectableByMouse); // allow copying the file path
    pHint->setContentsMargins(24, 0, 0, 8);
    pLayout->addWidget(pHint);
    return pCheckBox;
  };

  QCheckBox* const pCbWindowGeometry = add_check_box("Reset window sizes and positions",
    "All windows are placed with their default sizes and positions.",
    defaultOptions.resetWindowGeometry);

  QCheckBox* const pCbHomeLocation = add_check_box("Reset home location position",
    "The home coordinates (latitude and longitude) are cleared.",
    defaultOptions.resetHomeLocation);

  QCheckBox* const pCbAudioEffectsUserPresets = add_check_box("Clear audio effects user presets",
    "The saved audio effects user presets (User 1 ... User 6) are cleared.",
    defaultOptions.resetAudioEffectsUserPresets);

  QCheckBox* const pCbFftwWisdom = add_check_box("Delete the FFTW wisdom file",
    "The file <b>fftwf_wisdom.txt</b> in the cache folder is deleted and generated anew, so the next start takes a bit longer.",
    defaultOptions.deleteFftwWisdom);

  QCheckBox* const pCbSettings = add_check_box("Set default settings (except peak level, home location and user presets)",
    "All settings are set to their default values, this also includes the SDR device settings. "
    "The peak level delay, the home location and the audio effects user presets are kept (if not selected above). "
    "The TII database file is not touched.<br>"
    "This settings file will be reset (make a backup copy by hand if you may want to restore it):<br>"
    "<b>" + QDir::toNativeSeparators(settingsFileInfo.absoluteFilePath()).toHtmlEscaped() + "</b>",
    defaultOptions.resetSettings);

  QCheckBox* const pCbDatabase = add_check_box("Delete ensemble/service database (including favorites)",
    "The database file <b>" + mDbFileName.toHtmlEscaped() + "</b> is deleted and created anew, so all ensemble and service entries, "
    "the favorites and the notes of the device <b>and</b> the file mode are lost.<br>"
    "In contrast, <i>Reset database</i> in the Ensemble List only clears the scanned entries of the currently "
    "used mode (device or file) and keeps the favorites and notes.",
    defaultOptions.deleteDatabase);

  const QString cacheDir = get_app_cache_dir();
  QCheckBox* const pCbCache = add_check_box("Delete the cache folder",
    "The cache folder with the stored station logos, EPG data, map tiles and the FFTW wisdom file is deleted, "
    "the content is received, downloaded or generated anew when needed:<br>"
    "<b>" + QDir::toNativeSeparators(cacheDir).toHtmlEscaped() + "</b>",
    defaultOptions.deleteCache);
  pCbCache->setEnabled(!cacheDir.isEmpty());

  auto* const pFooter = new QLabel("<p>" PRJ_NAME " will restart afterwards.</p>", &dialog);
  pFooter->setTextFormat(Qt::RichText);
  pLayout->addWidget(pFooter);

  auto* const pButtonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  QPushButton* const pBtnOk = pButtonBox->button(QDialogButtonBox::Ok);
  pBtnOk->setText("Reset and restart");
  pBtnOk->setAutoDefault(false);
  pButtonBox->button(QDialogButtonBox::Cancel)->setDefault(true);
  pLayout->addWidget(pButtonBox);
  connect(pButtonBox, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(pButtonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

  // the OK button is only usable if at least one action is selected
  const std::array<QCheckBox*, 7> checkBoxes = { pCbWindowGeometry, pCbHomeLocation, pCbAudioEffectsUserPresets, pCbFftwWisdom, pCbSettings,
                                                 pCbDatabase, pCbCache };
  const auto update_ok_button = [pBtnOk, checkBoxes]()
  {
    pBtnOk->setEnabled(std::ranges::any_of(checkBoxes, [](const QCheckBox* const ipCb) { return ipCb->isChecked(); }));
  };
  for (QCheckBox* const pCb : checkBoxes)
  {
    connect(pCb, &QCheckBox::toggled, &dialog, update_ok_button);
  }
  update_ok_button();

  if (dialog.exec() != QDialog::Accepted)
  {
    return;
  }

  mSetToDefaultsOptions.resetWindowGeometry = pCbWindowGeometry->isChecked();
  mSetToDefaultsOptions.resetHomeLocation = pCbHomeLocation->isChecked();
  mSetToDefaultsOptions.resetAudioEffectsUserPresets = pCbAudioEffectsUserPresets->isChecked();
  mSetToDefaultsOptions.deleteFftwWisdom = pCbFftwWisdom->isChecked();
  mSetToDefaultsOptions.resetSettings = pCbSettings->isChecked();
  mSetToDefaultsOptions.deleteDatabase = pCbDatabase->isChecked();
  mSetToDefaultsOptions.deleteCache = pCbCache->isChecked();

  // the selected actions are done in main() after all components have written their last settings on shutdown
  _slot_terminate_process();
  QApplication::exit(cExitCodeSetToDefaults);
}

void DabRadio::_slot_handle_spectrum_button()
{
  if (mIsEtiMode)
  {
    return;
  }
  mpSpectrumViewer->setVisible(mpSpectrumViewer->is_hidden());
}

// When changing (or setting) a device, we do not want anybody to have the buttons on the GUI touched, so we just disconnect them and (re)connect them as soon as a device is operational
void DabRadio::_connect_dab_processor_signals()
{
  if (!mSignalSlotConn.empty()) // avoid registering twice
  {
    return;
  }

  mSignalSlotConn =
  {
    // DAB processor related connections
    connect(mpDabProcessor->get_fib_decoder(), &IFibDecoder::signal_fib_loaded_state, this, &DabRadio::_slot_fib_loaded_state, Qt::QueuedConnection),
    connect(mpDabProcessor.get(), &DabProcessor::signal_no_dip_sync_found, this, &DabRadio::_slot_no_dip_sync_found),
    connect(mpDabProcessor.get(), &DabProcessor::signal_dip_sync_found, this, &DabRadio::_slot_dip_sync_found),
    connect(mpSpectrumViewer.get(), &SpectrumViewer::signal_cmb_carrier_changed, mpDabProcessor.get(), &DabProcessor::slot_select_carrier_plot_type),
    connect(mpSpectrumViewer.get(), &SpectrumViewer::signal_cmb_iq_scope_changed, mpDabProcessor.get(), &DabProcessor::slot_select_iq_plot_type),
    connect(mpConfig->cbCoherentDemod, &QCheckBox::stateChangedSubst, mpDabProcessor.get(), [this]() { mpDabProcessor->slot_soft_bit_gen_type(_get_soft_bit_type()); })
  };
}

void DabRadio::_disconnect_dab_processor_signals()
{
  for (const auto& gc : mSignalSlotConn)
  {
    disconnect(gc);
  }
  mSignalSlotConn.clear();
}

void DabRadio::closeEvent(QCloseEvent* event)
{
  if (Settings::Config::cbCloseDirect.read().toBool())
  {
    _slot_terminate_process();
    event->accept();
    return;
  }

  const QMessageBox::StandardButton resultButton = QMessageBox::question(this, PRJ_NAME, "Quitting " PRJ_NAME "\n\nAre you really sure?\n\n(You can switch-off this message in the configuration settings)",
                                                                         QMessageBox::No | QMessageBox::Yes, QMessageBox::Yes);
  if (resultButton != QMessageBox::Yes)
  {
    event->ignore();
  }
  else
  {
    _slot_terminate_process();
    event->accept();
  }
}

void DabRadio::slot_announcement_changed()
{
  if (!mIsChannelRunning || mpDabProcessor == nullptr || mCurPrimaryAudioService.SId == 0)
  {
    return;
  }

  _update_audio_data_addon(mCurPrimaryAudioService.SId);
}

void DabRadio::slot_ews_available()
{
  if (!mIsChannelRunning)
  {
    return;
  }

  _set_status_info_status(mStatusInfo.EWS, true);
}

// Called from the service list handler when channel and service has changed
void DabRadio::_slot_service_changed(const QString& iFIdOrCh, const QString& /*iService*/, const u32 iSId)
{
  if (!mIsScanning)
  {
    emit signal_fid_or_ch_selected(iFIdOrCh, iSId);
  }
}

// Called from a FIB content list
void DabRadio::slot_handle_fib_content_selector(const u32 iSId)
{
  if (!mIsScanning)
  {
    emit signal_fid_or_ch_selected(mChannelDesc.get_fId_or_ch(), iSId);
  }
}

void DabRadio::_display_service_label(const QString& iServiceLabel, const u32 iSId) const
{
  ui->lblServiceName->setText(iServiceLabel);
  // the label could be shortened, so show the full label together with the SId (4 hex digits for audio, 8 for data services)
  const i32 sIdDigits = (iSId > 0xFFFF ? 8 : 4);
  const QString sIdStr = QSL("%1").arg(iSId, sIdDigits, 16, QChar('0'));
  ui->lblServiceName->setToolTip(QSL("<b>%1</b><br>SId: 0x%2").arg(iServiceLabel.trimmed().toHtmlEscaped(), sIdStr));
}

void DabRadio::_display_ensemble_name(const QString& iEnsName, const std::optional<u32> iEId) const
{
  ui->lblEnsName->set_full_text(iEnsName);
  QString toolTip = tr("<b>Name of the received ensemble</b>");
  if (iEId.has_value())
  {
    toolTip += QSL("<br>EId: 0x%1").arg(*iEId, 4, 16, QChar('0'));
  }
  ui->lblEnsName->setToolTip(toolTip);
}

void DabRadio::_write_sid_to_settings(const u32 iSId) const
{
  if (mIsFileMode)
  {
    Settings::Main::varPresetFSId.write(iSId);
  }
  else
  {
    Settings::Main::varPresetCSId.write(iSId);
  }
}

void DabRadio::_write_fid_or_Ch_to_settings(const QString& iFIdOrCh) const
{
  if (mIsFileMode)
  {
    Settings::Main::varPresetFId.write(iFIdOrCh);
  }
  else
  {
    Settings::Main::varPresetCh.write(iFIdOrCh);
  }
}

bool DabRadio::_start_primary_and_secondary_service(const u32 iSId, const bool iStartPrimaryAudioOnly)
{
  /*
   * This method can be called twice after all services are terminated and a new service is selected:
   * For a faster audio startup where only FIG 0/1 and FIG 0/2 are needed, iStartPrimaryAudioOnly == true.
   * In this case the packet data are not retrieved. This happens afterward with a second call to this method
   * with iStartPrimaryAudioOnly == false where all necessary FIB data are given.
   * Calling this with iStartPrimaryAudioOnly == true is not mandatory.
   */

  if (iSId == 0)
  {
    _write_warning_message("Choose a service from the service list");
    return false;
  }

  assert(mIsScanning == false); // while scan, no service handler should be started

  _clear_dl_form();
  _show_dl_form_page();

  // First try to setup a audio channel with this SId
  // TODO: Maybe we can skip this because SIds for primary packet data are always bigger than 0xFFFF?
  SAudioData ad;
  mpDabProcessor->get_fib_decoder()->get_data_for_audio_service(iSId, ad);

  if (ad.isDefined) // belongs SId to a audio service?
  {
    if (mCurPrimaryAudioService.SId == iSId)
    {
      if (iStartPrimaryAudioOnly)
      {
        qWarning(sLogDabRadio) << "Primary audio service" << Qt::hex << Qt::showbase << iSId << "already started";
      }
    }
    else if (!_create_primary_backend_audio_service(ad) && iStartPrimaryAudioOnly)
    {
      qCCritical(sLogDabRadio) << "Could not create primary audio service";
      return false;
    }

    mCurPrimaryAudioService.SId = iSId;
    mCurPrimaryAudioService.SubChId = ad.SubChId;
    mCurPrimaryAudioService.serviceLabel = ad.serviceLabel; // may not be initialized (empty) with iStartPrimaryAudioOnly == true
    mpAudioManager->set_service_label(ad.serviceLabel);
    mpEpgMotHandler->set_service_label(ad.serviceLabel);

    mpTechDataWidget->show_service_data(&ad); // may not show all data with iStartPrimaryAudioOnly == true but that is ok

    const bool isDabPlus = (ad.ASCTy == 0x3F);

    ui->tlRsCrcError->setEnabled(isDabPlus);
    ui->tlAacError->setEnabled(isDabPlus);

    _set_status_info_status(mStatusInfo.InpBitRate, (i32)ad.bitRate); // the (i32) is important for the template deduction
    _set_status_info_status(mStatusInfo.ProtLevel, getProtectionLevel(ad.shortForm, ad.protLevel));
    _set_status_info_status(mStatusInfo.AudioStandard, getAudioStandard(ad.ASCTy));

    if (mpEpgViewer != nullptr)
    {
      mpEpgViewer->set_current_service(iSId);
    }

    if (mpFibContentTable != nullptr)
    {
      mpFibContentTable->set_current_service(iSId);
    }

    // Now try to find and create the secondary service(s)
    if (!iStartPrimaryAudioOnly) // only if FIB data complete loaded
    {
      // Store primary channel to settings file
      _write_sid_to_settings(mCurPrimaryAudioService.SId);

      // Journaline and SPI (EPG) could also be carried in the X-PAD of the audio service (only signalled via FIG 0/13)
      bool journalineFound = false;
      bool spiFound = false;
      for (const auto& xua : mpDabProcessor->get_fib_decoder()->get_xpad_user_apps_of_audio_service(iSId))
      {
        if (!xua.DataGroupsUsed)
        {
          continue;
        }

        if (xua.UserAppType == 0x44a && !journalineFound)
        {
          qCInfo(sLogDabRadio) << "Journaline in X-PAD with AppTy" << xua.XPadAppTy << "and DSCTy" << xua.DSCTy;
          emit signal_xpad_data_group_app_type(EXPadDataGroupApp::Journaline, xua.XPadAppTy);
          journalineFound = true;
        }
        else if (xua.UserAppType == cUserAppTypeSpi && xua.DSCTy == cDSCTyMot && !spiFound)
        {
          qCInfo(sLogDabRadio) << "SPI (EPG) in X-PAD with AppTy" << xua.XPadAppTy;
          emit signal_xpad_data_group_app_type(EXPadDataGroupApp::Spi, xua.XPadAppTy);
          spiFound = true;
        }
      }

      std::vector<SPacketData> pdVec;
      mpDabProcessor->get_fib_decoder()->get_data_for_packet_service(iSId, pdVec);

      if (!pdVec.empty())
      {
        // TODO: considering further data packages?
        if (pdVec.size() > 1)
        {
          qCWarning(sLogDabRadio) << "More than one data packet for service, but ignored (1)";
        }

        const SPacketData& pd = pdVec[0];

        SDabService ds;
        ds.SId = pd.SId;
        ds.SubChId = pd.SubChId;
        ds.SCIdS = pd.SCIdS;

        const bool isRunningAsGlobal = std::ranges::any_of(mCurGlobalServiceVec, [&pd](const SPacketData& iPD)
        {
          return iPD.SubChId == pd.SubChId && iPD.PacketAddress == pd.PacketAddress;
        });

        if (isRunningAsGlobal)
        {
          qCDebug(sLogDabRadio) << "Secondary packet service is already running as global (EPG) service";
        }
        else if (!_create_secondary_backend_packet_service(pd))
        {
          qCCritical(sLogDabRadio) << "Could not create a secondary packet service";
          return false;
        }

        mCurSecondaryServiceVec.emplace_back(ds);
      }
    }
  }
  // Alternative to audio it could be a data service, but only with full-loaded FIB data
  else if (!iStartPrimaryAudioOnly)
  {
    std::vector<SPacketData> pdVec;
    mpDabProcessor->get_fib_decoder()->get_data_for_packet_service(iSId, pdVec);

    if (!pdVec.empty())
    {
      if (mCurPrimaryPacketService.SId == iSId)
      {
        qWarning(sLogDabRadio) << "Primary packet service" << iSId << "already started";
        return false;
      }

      const SPacketData& pd = pdVec[0];
      mCurPrimaryPacketService.SId = pd.SId;
      mCurPrimaryPacketService.SubChId = pd.SubChId;
      mCurPrimaryPacketService.serviceLabel = pd.serviceLabel;

      // TODO: considering further data packages?
      if (pdVec.size() > 1)
      {
        qCWarning(sLogDabRadio) << "More than one data packet for service, but ignored (2)";
      }

      if (!_create_primary_backend_packet_service(pd))
      {
        qCCritical(sLogDabRadio) << "Could not create primary packet service";
        return false;
      }
    }
    else
    {
      qWarning(sLogDabRadio) << "No packet data for service" << iSId;
    }
  }

  _display_service_label(mCurPrimaryAudioService.serviceLabel, mCurPrimaryAudioService.SId);
  _update_audio_data_addon(mCurPrimaryAudioService.SId);
  return true;
}

bool DabRadio::_create_primary_backend_audio_service(const SAudioData& iAD)
{
  if (!iAD.isDefined || iAD.bitRate == 0)
  {
    _write_warning_message("Insufficient data for this program (2)");
    return false;
  }

  if (!mpDabProcessor->is_service_running(iAD, EProcessFlag::Primary))
  {
    mpDabProcessor->set_audio_channel(iAD, mpAudioManager->get_audio_buffer_from_decoder(), EProcessFlag::Primary);
    mpAudioManager->reset_audio_fifo();
    mpAudioManager->set_audio_frame_type(iAD.ASCTy == 0x3F ? AudioManager::EAudioFrameType::AAC : AudioManager::EAudioFrameType::MP2);
  }
  else
  {
    qCritical() << "Primary audio service already started";
  }

  return true;
}

bool DabRadio::_create_secondary_backend_packet_service(const SPacketData& iPD) const
{
  if (!mpDabProcessor->is_service_running(iPD, EProcessFlag::Secondary))
  {
    mpDabProcessor->set_data_channel(iPD, mpDataBuffer, EProcessFlag::Secondary);
    qInfo().nospace() << "Adding " << iPD.serviceLabel.trimmed() << " (SubChId " << iPD.SubChId << ") as sub-service";
  }
  else
  {
    qDebug() << "Secondary packet service already started";
  }

  return true;
}

bool DabRadio::_create_primary_backend_packet_service(const SPacketData& iPD) const
{
  if (!iPD.isDefined || iPD.DSCTy == 0 || iPD.bitRate == 0)
  {
    _write_warning_message("Insufficient data for this program (3)");
    return false;
  }

  if (!mpDabProcessor->is_service_running(iPD, EProcessFlag::Primary))
  {
    mpDabProcessor->set_data_channel(iPD, mpDataBuffer, EProcessFlag::Primary);

    // Unfortunately, we can not support primary data services yet, but the work will go on...
    switch (iPD.DSCTy)
    {
    case 5:
      qCDebug(sLogDabRadio) << "Selected AppType" << iPD.appTypeVec[0];
      _write_warning_message("Primary 'Transparent Data Channel' (TCD) not supported");
      break;
    case 24:
      _write_warning_message("Primary 'MPEG-2 Transport Stream' not supported");
      break;
    case 60:
      _write_warning_message("Primary 'Multimedia Object Transfer' (MOT) not supported");
      break;
    case 44:
      _write_warning_message("Primary Journaline");
      break;
    default:
      _write_warning_message("Primary unimplemented protocol");
      break;
    }
  }
  else
  {
    qDebug() << "Primary packet service already started";
  }

  return true;
}

void DabRadio::_update_audio_data_addon(const u32 iSId)
{
  SAudioDataAddOns adao;
  mpDabProcessor->get_fib_decoder()->get_data_for_audio_service_addon(iSId, adao);
  mpTechDataWidget->show_service_data_addon(&adao);

  const bool isAnnouncement = (adao.activeAnnouncementFlags != 0);
  if (isAnnouncement != mStatusInfo.Announce.value)
  {
    qCInfo(sLogDabRadio).noquote() << "Announcement" << (isAnnouncement ? "starts:" : "stops") << get_announcement_types_str(adao.activeAnnouncementFlags);
  }
  _set_status_info_status(mStatusInfo.Announce, isAnnouncement);

  if (isAnnouncement) // replaces the programme type as long as the announcement is running
  {
    ui->lblProgType->setText(get_announcement_types_str(adao.activeAnnouncementFlags));
  }
  else
  {
    ui->lblProgType->setText(adao.programType.has_value() ? getProgramType(adao.programType.value()) : "(no info received)");
  }
  ui->lblProgType->setVisible(true);
  _update_now_playing();

  constexpr u16 cASuRoadTrafficFlash = 0x0002; // ASu flag b1
  _set_status_info_status(mStatusInfo.TP, adao.announcementSupportFlags.has_value() && (adao.announcementSupportFlags.value() & cASuRoadTrafficFlash) != 0);

  _set_alt_status_info(mStatusInfo, adao.fmInfo, adao.dabInfoVec);

  bool slsSignalled = false;
  for (const auto& xua : mpDabProcessor->get_fib_decoder()->get_xpad_user_apps_of_audio_service(iSId))
  {
    if (xua.UserAppType == cUserAppTypeSlideShow)
    {
      slsSignalled = true;
      break;
    }
  }
  _set_status_info_available(mStatusInfo.SLS, slsSignalled);
}

void DabRadio::_update_scan_statistics(const QString& iFIdOrCh, const SServiceId& sl)
{
  if (sl.isAudioChannel)
  {
    mScanResult.nrAudioServices++;
    if (mScanResult.lastFIdOrCh != iFIdOrCh)
    {
      mScanResult.lastFIdOrCh = iFIdOrCh;
      mScanResult.nrChannels++;
    }
  }
  else
  {
    mScanResult.nrNonAudioServices++;
  }
}

void DabRadio::_check_for_itu_code()
{
  if (mpDabProcessor == nullptr)
  {
    return;
  }

  // always fetch the ECC of the current ensemble, a stored value could still belong to the previous channel
  mChannelDesc.ecc_byte = mpDabProcessor->get_fib_decoder()->get_ecc();

  if (mChannelDesc.ecc_byte != 0 && mChannelDesc.Eid != 0)
  {
    mChannelDesc.itu_code_decoded = true;
    const u8 countryId = (mChannelDesc.Eid >> 12) & 0xF;
    const auto& itu = mpItuTables->find_ITU_entry(mChannelDesc.ecc_byte, countryId);
    // mChannelDesc.deferredData.countryName = QString("%1(%2)").arg(itu.Country).arg(itu.ITU_Code);
    // mChannelDesc.deferredData.countryName = QString("%1(%2)").arg(itu.ITU_Code).arg(itu.Country);
    mChannelDesc.deferredData.countryName = QSL("%1(%2/%3)").arg(itu.ITU_Code).arg(mChannelDesc.ecc_byte, 2, 16, QChar('0')).arg(countryId, 1, 16, QChar('0'));
    mEnsCountryName = itu.Country;
    mEnsFlagFileName = ItuTables::get_flag_file_name(itu.ISO_Code);
    _show_ensemble_details();
    mpServiceListHandler->set_ecc(mChannelDesc.get_fId_or_ch(), mChannelDesc.ecc_byte); // store the ECC in the ensemble entry (for later use, e.g. EPG)
    // qDebug() << "Ch/FId" << mChannelDesc.get_fId_or_ch() << Qt::hex << Qt::showbase << "with EId" << mChannelDesc.Eid <<  "has ECC byte"  << mChannelDesc.ecc_byte << "with country name" << mChannelDesc.deferredData.countryName.value();
  }
}

void DabRadio::_slot_fib_loaded_state(IFibDecoder::EFibLoadingState iFibLoadingState)
{
  qDebug() << "FIB data loading state" << (i32)iFibLoadingState;

  assert(iFibLoadingState >= IFibDecoder::EFibLoadingState::S1_FastAudioDataLoaded &&
         iFibLoadingState <= IFibDecoder::EFibLoadingState::S5_DeferredDataLoaded);

  if (!mIsChannelRunning || mNumPendingStarts > 0)
  {
    return;
  }

  // reopen the FIB window if it was open before the last channel stop or shutdown (S4 is emitted also on timeout, S5 is not guaranteed)
  if (iFibLoadingState == IFibDecoder::EFibLoadingState::S4_FullyPacketDataLoaded && !mIsScanning && mpFibContentTable == nullptr &&
      Settings::FibContentViewer::varUiVisible.read().toBool())
  {
    _slot_handle_content_button();
  }

  if (!mChannelDesc.itu_code_decoded)
  {
    _check_for_itu_code();
  }

  if (iFibLoadingState == IFibDecoder::EFibLoadingState::S5_DeferredDataLoaded)
  {
    qDebug() << "FIB data in state 5 are ignored (except of the audio service add-ons)";
    if (mCurPrimaryAudioService.SId != 0)
    {
      _update_audio_data_addon(mCurPrimaryAudioService.SId); // e.g. FIG 0/17 or FIG 0/18 received later
    }
    return;
  }

  const bool fibDataNeeded = mChannelDesc.check_ensemble_list_scan_level_should_be_achieved(EScanLevel::SL2_FibData); // true: FIB data until S4_FullyPacketDataLoaded needed

  // while scanning or ensemble list data gathering, we wait for the full packets
  if ((mIsScanning || fibDataNeeded) && iFibLoadingState < IFibDecoder::EFibLoadingState::S4_FullyPacketDataLoaded)
  {
    return;
  }

  mScanSecurityTimer.stop();

  if (iFibLoadingState == IFibDecoder::EFibLoadingState::S1_FastAudioDataLoaded)
  {
    if (mChannelDesc.get_sId_next() == 0)
    {
      qCCritical(sLogDabRadio) << "Fast audio select triggered, but no SId_next set";
      return;
    }

    qDebug() << "Fast audio select triggered -> necessary data for audio start available (except service label)";

    if (_start_primary_and_secondary_service(mChannelDesc.get_sId_next(), true))
    {
      mpServiceListHandler->set_selector(mChannelDesc.get_fId_or_ch(), mChannelDesc.get_sId_next());
    }
    return;
  }

  // mServiceList is mainly filled for audio in state S3_FullyAudioDataLoaded but for primary data services, also S4_FullyPacketDataLoaded should be evaluated
  mServiceList = mpDabProcessor->get_fib_decoder()->get_service_list();
  mpEpgManager->set_service_list(mServiceList);

  // In the service list we only collected audio services. But while scanning we run here also for packet data to update the scan statistics
  if (mIsScanning || fibDataNeeded || iFibLoadingState == IFibDecoder::EFibLoadingState::S3_FullyAudioDataLoaded)
  {
    ServiceListHandler::TSIdList sIdList;

    // Fill service list with wanted (via filter) content
    for (const auto& sl : mServiceList)
    {
      if (sl.isAudioChannel) // some kind obsolete but to get sure
      {
        sIdList << sl.SId;
        mpServiceListHandler->add_entry(mChannelDesc.get_fId_or_ch(), sl.serviceLabel, sl.SId);
      }

      if (mIsScanning)
      {
        _update_scan_statistics(mChannelDesc.get_fId_or_ch(), sl); // collect statistics while scanning for audio and packet data
      }
    }

    // Crosscheck service list if a not more existing service is stored there (while scan the list was already cleaned up before)
    if (!mIsScanning)
    {
      mpServiceListHandler->delete_not_existing_SId_at_channel(mChannelDesc.get_fId_or_ch(), sIdList);
    }
  }

  if (iFibLoadingState >= IFibDecoder::EFibLoadingState::S4_FullyPacketDataLoaded)
  {
    if (!mIsScanning) // ioChannelDesc.SId_next is invalid while scanning
    {
      _load_epg_cache(); // before the EPG services start, so the received objects replace the cached ones
      _start_epg_services();
      _unfreeze_epg_viewer(); // all services of the new ensemble are known now

      // u32 sId = mChannelDesc.get_sId_next();
      //
      // // If no SID is given, look in the service list for the first audio service
      // if (sId == 0)
      // {
      //   for (const auto & sl : mServiceList)
      //   {
      //     if (sl.isAudioChannel && sl.SId > 0)
      //     {
      //       // mChannelDesc.set_sId_next(sl.SId);
      //       sId = sl.SId;
      //       qDebug() << "No SId given -> choose first audio service for start:" << sId;
      //       break;
      //     }
      //   }
      // }

      if (mChannelDesc.get_sId_next() > 0)
      {
        if (_start_primary_and_secondary_service(mChannelDesc.get_sId_next(), false)) // TODO: audio service could already run here
        {
          mpServiceListHandler->set_selector(mChannelDesc.get_fId_or_ch(), mChannelDesc.get_sId_next());
        }

        // mChannelDesc.set_sId_next(0); // used, so make it invalid
      }

      mFileServicesStarted = true;
      _update_file_fast_mode();

      // _inform_ensemble_list(mChannelDesc.identInfoEL, mChannelDesc.get_fId_or_ch(), EInfoReason::NewFib); // triggers ensemble list update
    }
    else // while scanning
    {
      _show_dl_message(_get_scan_message(false));

      if (mIsDeepScan && !_is_deep_scan_reading_file())
      {
        _begin_deep_scan_of_file();
      }
    }

    if (mIsScanning || fibDataNeeded)
    {
      mEnsListRetriggerCnt = 0;
      mEnsListRetriggerTimer.start(1); // triggers _slot_ensemble_list_retrigger_timeout()  in the timeout slot
    }
  }
}

void DabRadio::_write_warning_message(const QString& iMsg) const
{
  _show_dl_message(iMsg, QSL("#ff9100"));
}

void DabRadio::_start_scanning(SChannelDescriptor& ioChannelDesc)
{
  mEnsListRetriggerTimer.stop();
  mScanSecurityTimer.stop();
  _stop_channel();
  mChannelDesc.clean_channel();

  mIsScanning.store(true);
  mpAudioManager->set_scanning(true);
  _update_file_fast_mode();

  mScanResult = {};
  _show_dl_message(_get_scan_message(false));

  if (mpDabProcessor != nullptr) mpDabProcessor->set_scan_mode(!mIsDeepScan); // avoid MSC activities (but these are needed for the deep scan)

  // the deep scan has to read the whole file
  ui->sliderFilePos->setEnabled(!mIsDeepScan);
  ui->btnFileFast->setEnabled(!mIsDeepScan);
  mpConfig->btnResetSync->setEnabled(!mIsDeepScan);

  ui->rbDevicePlayer->setEnabled(false);
  ui->rbFilePlayer->setEnabled(false);
  ui->cmbDeviceSelect->setEnabled(false);

  // Do not delete the whole service list here, only the entries of the scanned channels/files are renewed
  // (see _slot_file_or_channel_to_play()). The ensemble list filter may restrict the scan to a subset of entries.
  mpServiceListHandler->clear_selector();
  mScanSecurityTimer.start();
}

// _stop_scanning is called
// 1. when the scanbutton is touched during scanning
// 2. on user selection of a service or a channel select
// 3. on device selection
// 4. on handling a reset
void DabRadio::_stop_scanning(SChannelDescriptor& ioChannelDesc)
{
  if (mIsScanning)
  {
    if (mpDabProcessor != nullptr) mpDabProcessor->set_scan_mode(false);
    _show_dl_message(_get_scan_message(true));
    mEnsListRetriggerTimer.stop();
    mScanSecurityTimer.stop();
    ui->rbDevicePlayer->setEnabled(true);
    ui->rbFilePlayer->setEnabled(true);
    ui->cmbDeviceSelect->setEnabled(!mIsFileMode);
    // ioChannelDesc.set_device_channel(""); // trigger restart of channel after next service list click (TODO: ??)
    mDeepScanStartTimer.stop();
    mDeepScanEndTimer.stop();
    ui->sliderFilePos->setEnabled(true);
    ui->btnFileFast->setEnabled(true);
    mpConfig->btnResetSync->setEnabled(true);
    mIsDeepScan = false;
    mIsScanning.store(false);
    mpAudioManager->set_scanning(false);
    _update_file_fast_mode();
    _enable_ui_elements_for_safety(true);
    mpServiceListHandler->reload_from_db(); // the favorites are kept in an own table and are shown again after the scan
  }
}

// Starts the SPI (EPG) services of the ensemble in the background, they keep running when the selected service changes
void DabRadio::_start_epg_services()
{
  if (mIsScanning && !mIsDeepScan)
  {
    return;
  }

  for (const SPacketData& pd : mpDabProcessor->get_fib_decoder()->get_spi_packet_services())
  {
    if (!pd.isDefined || pd.bitRate == 0)
    {
      continue;
    }

    const bool isRunning = std::ranges::any_of(mCurGlobalServiceVec, [&pd](const SPacketData& iPD)
    {
      return iPD.SubChId == pd.SubChId && iPD.PacketAddress == pd.PacketAddress;
    });

    if (isRunning)
    {
      continue;
    }

    qCInfo(sLogDabRadio).nospace() << "Starting EPG service " << pd.serviceLabel.trimmed() << " (SId " << Qt::hex << pd.SId << Qt::dec
                                   << ", SubChId " << pd.SubChId << ", packet address " << pd.PacketAddress << ") in background";
    mpDabProcessor->set_data_channel(pd, mpDataBuffer, EProcessFlag::Global);
    mCurGlobalServiceVec.emplace_back(pd);
  }
}

// Gives the cached SPI (EPG) objects of the ensemble to the EpgManager and stores the received objects from now on for it.
// Played files are cached separately (identified by their FId), so their data do not mix up with the live reception.
void DabRadio::_load_epg_cache()
{
  const QString key = (mIsFileMode ? EpgCache::file_key(mChannelDesc.get_fId_or_ch())
                                   : EpgCache::live_key(mChannelDesc.ecc_byte, (u16)mChannelDesc.Eid));

  if (key.isEmpty() || mpEpgCache->is_open_for(key))
  {
    return;
  }

  const std::vector<SMotSpiObject> objects = mpEpgCache->open_ensemble(key);

  // the channel (or FId) is needed to show the EPG of this ensemble when another one is selected
  mpEpgCache->set_ensemble_info(mChannelDesc.get_fId_or_ch(), mChannelDesc.ensembleName);

  for (const auto& object : objects)
  {
    mpEpgManager->handle_spi_object(object);
  }

  qCInfo(sLogDabRadio).nospace() << "Loaded " << objects.size() << " cached EPG objects (" << key << ")";

  _update_other_ensembles_epg_state();
}

// While the new ensemble is loaded after a channel change (its services come in one after another), the EPG viewer is
// frozen (shown disabled and not updated), so its list does not change several times.
void DabRadio::_freeze_epg_viewer()
{
  mEpgViewerFreezeTimer.start();
  if (mpEpgViewer != nullptr)
  {
    mpEpgViewer->set_frozen(true);
  }
}

// Called when the FIB of the new ensemble is loaded or with the timeout (e.g. no signal)
void DabRadio::_unfreeze_epg_viewer()
{
  mEpgViewerFreezeTimer.stop();
  if (mpEpgViewer == nullptr)
  {
    return;
  }

  if (mpEpgViewer->isVisible())
  {
    _update_epg_viewer_ensembles();
  }
  mpEpgViewer->set_frozen(false);
}

// The EPG of the other ensembles received live or of the other played files (depending on the mode)
void DabRadio::_update_other_ensembles_epg_state()
{
  const std::vector<EpgCache::SEnsembleInfo> ensembles = (mIsFileMode ? mpEpgCache->get_file_ensembles() : mpEpgCache->get_live_ensembles());
  mHasOtherEnsemblesEpg = std::ranges::any_of(ensembles, [this](const EpgCache::SEnsembleInfo& iInfo) { return !mpEpgCache->is_open_for(iInfo.key); });
  _update_epg_button();
}

// While receiving live all ensembles of the service list are shown in the viewer, while playing files only the files with
// cached EPG. The cached objects of each other ensemble are decoded by an own EpgManager. The service labels are taken
// from the service list, as the FIC of these ensembles is not available.
void DabRadio::_update_epg_viewer_ensembles()
{
  if (mpEpgViewer == nullptr)
  {
    return;
  }

  std::vector<EpgViewer::SOtherEnsemble> others;

  if (!mIsFileMode)
  {
    const QDateTime nowUtc = QDateTime::currentDateTimeUtc();

    // channel -> cached ensemble (the objects are loaded already if the channel had to be found via the services)
    struct SCached
    {
      QString key;
      QString ensembleLabel;
      std::vector<SMotSpiObject> objects;
    };
    std::map<QString, SCached> cachedEnsembles;

    for (const EpgCache::SEnsembleInfo& info : mpEpgCache->get_live_ensembles())
    {
      if (mpEpgCache->is_open_for(info.key))
      {
        continue;
      }

      SCached cached{ .key = info.key, .ensembleLabel = info.ensembleLabel, .objects = {} };
      QString channel = info.channel;

      if (channel.isEmpty()) // cached by an older version without the channel, find it via the services of the ensemble
      {
        cached.objects = mpEpgCache->load_ensemble(info.key, nowUtc);
        EpgManager epgManager;
        for (const auto& object : cached.objects)
        {
          epgManager.handle_spi_object(object);
        }
        std::vector<u32> SIds = epgManager.get_service_ids(EpgManager::EData::Current);
        std::ranges::copy(epgManager.get_service_ids(EpgManager::EData::Outdated), std::back_inserter(SIds));
        channel = mpServiceListHandler->find_channel_of_SIds(std::span(SIds.data(), SIds.size()));
      }

      if (!channel.isEmpty())
      {
        cachedEnsembles.try_emplace(channel, std::move(cached)); // only one ensemble per channel
      }
    }

    const QString curChannel = mChannelDesc.get_fId_or_ch();

    for (const QString& channel : mpServiceListHandler->get_list_of_channels())
    {
      if (channel == curChannel)
      {
        continue;
      }

      auto pEpgManager = std::make_unique<EpgManager>();
      pEpgManager->set_service_list(mpServiceListHandler->get_services_in_channel(channel));
      QString ensembleLabel;
      const std::optional<bool> hasSpiPacketService = mpEnsembleList->has_spi_packet_service(channel);
      EpgViewer::EEpgService epgService = (!hasSpiPacketService.has_value() ? EpgViewer::EEpgService::Unknown
                                                                             : (*hasSpiPacketService ? EpgViewer::EEpgService::Available : EpgViewer::EEpgService::None));

      if (auto it = cachedEnsembles.find(channel); it != cachedEnsembles.end())
      {
        epgService = EpgViewer::EEpgService::Available; // e.g. also via the X-PAD of an audio service, which is not contained in the FIB data of the ensemble list
        SCached& cached = it->second;
        if (cached.objects.empty())
        {
          cached.objects = mpEpgCache->load_ensemble(cached.key, nowUtc);
        }
        for (const auto& object : cached.objects)
        {
          pEpgManager->handle_spi_object(object);
        }
        ensembleLabel = cached.ensembleLabel;
      }

      if (ensembleLabel.isEmpty())
      {
        ensembleLabel = mpEnsembleList->get_ensemble_name(channel);
      }

      others.push_back({ .channel = channel, .location = channel, .ensembleLabel = ensembleLabel, .epgService = epgService,
                         .ecc = mpServiceListHandler->get_ecc_of_channel(channel), .pEpgManager = std::move(pEpgManager) });
    }
  }
  else // only the played files with cached EPG are shown (their programmes are usually outdated)
  {
    const QDateTime nowUtc = QDateTime::currentDateTimeUtc();
    const QString curFId = mChannelDesc.get_fId_or_ch();

    for (const EpgCache::SEnsembleInfo& info : mpEpgCache->get_file_ensembles())
    {
      const QString& fId = info.channel;

      if (fId == curFId || mpEpgCache->is_open_for(info.key))
      {
        continue;
      }

      const std::vector<SServiceId> services = mpServiceListHandler->get_services_in_channel(fId);

      if (services.empty()) // the file is not in the service list (anymore), so its services cannot be selected
      {
        continue;
      }

      auto pEpgManager = std::make_unique<EpgManager>();
      pEpgManager->set_service_list(services);
      for (const auto& object : mpEpgCache->load_ensemble(info.key, nowUtc))
      {
        pEpgManager->handle_spi_object(object);
      }

      if (!pEpgManager->has_data() && !pEpgManager->has_outdated_data_only())
      {
        continue;
      }

      const QString ensembleLabel = (info.ensembleLabel.isEmpty() ? mpEnsembleList->get_ensemble_name(fId) : info.ensembleLabel);
      const QString fileName = mpEnsembleList->get_file_name(fId);
      others.push_back({ .channel = fId, .location = (fileName.isEmpty() ? fId : fileName), .ensembleLabel = ensembleLabel,
                         .epgService = EpgViewer::EEpgService::Available, .ecc = mpServiceListHandler->get_ecc_of_channel(fId),
                         .pEpgManager = std::move(pEpgManager) });
    }
  }

  qCInfo(sLogDabRadio) << "Loaded the EPG of" << others.size() << "other ensembles";

  // Whether the current ensemble carries an EPG service, via packet data or in the X-PAD of an audio service. This is only
  // known after the packet data of the FIB are loaded (then the EPG cache is opened, see _load_epg_cache()).
  const auto getCurrentEpgService = [this]() -> EpgViewer::EEpgService
  {
    if (mpEpgManager->has_data() || mpEpgManager->has_outdated_data_only() || !mCurGlobalServiceVec.empty())
    {
      return EpgViewer::EEpgService::Available;
    }

    if (!mpEpgCache->is_open() || mpDabProcessor == nullptr)
    {
      return EpgViewer::EEpgService::Unknown;
    }

    const IFibDecoder* const pFibDecoder = mpDabProcessor->get_fib_decoder();

    if (!pFibDecoder->get_spi_packet_services().empty())
    {
      return EpgViewer::EEpgService::Available;
    }

    for (const SServiceId& service : mServiceList)
    {
      if (!service.isAudioChannel)
      {
        continue;
      }

      const std::vector<SXPadUserApp> userApps = pFibDecoder->get_xpad_user_apps_of_audio_service(service.SId);
      const bool hasSpi = std::ranges::any_of(userApps, [](const SXPadUserApp& iUA)
      {
        return iUA.DataGroupsUsed && iUA.UserAppType == cUserAppTypeSpi && iUA.DSCTy == cDSCTyMot;
      });

      if (hasSpi)
      {
        return EpgViewer::EEpgService::Available;
      }
    }

    return EpgViewer::EEpgService::None;
  };

  // the label of the ensemble list until the ensemble name is received, so the ensemble keeps its position in the viewer
  const QString curLabel = (mChannelDesc.ensembleName.trimmed().isEmpty() ? mpEnsembleList->get_ensemble_name(mChannelDesc.get_fId_or_ch())
                                                                          : mChannelDesc.ensembleName);
  QString curLocation = mChannelDesc.get_fId_or_ch(); // the channel, or for played files the file name (like for the other files)

  if (mIsFileMode)
  {
    if (const QString fileName = QFileInfo(mChannelDesc.get_ident_info().absPath).fileName();
        !fileName.isEmpty())
    {
      curLocation = fileName;
    }
    else if (const QString dbFileName = mpEnsembleList->get_file_name(curLocation);
             !dbFileName.isEmpty())
    {
      curLocation = dbFileName;
    }
  }

  mpEpgViewer->set_show_all_services(!mIsFileMode); // the played files show only the services with programmes
  const u8 curEcc = (mChannelDesc.ecc_byte != 0 ? mChannelDesc.ecc_byte : mpServiceListHandler->get_ecc_of_channel(mChannelDesc.get_fId_or_ch()));
  mpEpgViewer->set_current_ensemble(mChannelDesc.get_fId_or_ch(), curLocation, curLabel, getCurrentEpgService(), curEcc);
  mpEpgViewer->set_other_ensembles(std::move(others));
}

void DabRadio::_slot_handle_epg_button()
{
  if (mpEpgViewer == nullptr)
  {
    mpEpgViewer.reset(new EpgViewer(mpEpgManager.get()));
    mpEpgViewer->set_logo_provider([this](const u8 iEcc, const u32 iSId) { return mpLogoCache->get(iEcc, iSId); });
    connect(mpEpgViewer.get(), &EpgViewer::signal_service_selected, this, [this](const u32 iSId)
    {
      // only audio services of the current ensemble can be selected
      const bool isAvailable = std::ranges::any_of(mServiceList, [iSId](const SServiceId& iS) { return iS.SId == iSId && iS.isAudioChannel; });
      if (isAvailable)
      {
        slot_handle_fib_content_selector(iSId);
      }
    });
    connect(mpEpgViewer.get(), &EpgViewer::signal_service_of_other_ensemble_selected, this, [this](const QString& iChannel, const u32 iSId)
    {
      _slot_service_changed(iChannel, QString(), iSId); // like a selection in the service list
    });
    WindowVisibilityWatcher::bind(mpEpgViewer.get(), ui->btnEpg); // the viewer is created on demand, so bind it here
    mpEpgViewer->set_frozen(mEpgViewerFreezeTimer.isActive());
  }
  else if (mpEpgViewer->isVisible()) // the button toggles the window like the other window buttons
  {
    mpEpgViewer->hide();
    return;
  }

  _update_epg_viewer_ensembles(); // the cache could have changed since the last opening

  mpEpgViewer->set_current_service(mCurPrimaryAudioService.SId);
  mpEpgViewer->show_and_raise();
}

void DabRadio::slot_handle_dc_avoidance_algorithm(bool iIsChecked)
{
  if (mpDabProcessor != nullptr) // the setting is applied also when the DAB processor is (re)created
  {
    mpDabProcessor->set_dc_avoidance_algorithm(!mIsFileMode && iIsChecked);
  }
}

void DabRadio::slot_handle_dc_and_iq_corr(const bool iDcCorr, const bool iIqCorr)
{
  if (mpDabProcessor != nullptr) // the setting is applied also when the DAB processor is (re)created
  {
    mpDabProcessor->set_dc_and_iq_correction(iDcCorr, iIqCorr);
  }
}


void DabRadio::slot_load_table()
{
  mpTiiManager->load_table();  // emits signal_tii_file_status which updates mChannelDesc.tiiFile
}

// ensure that we only get a handler if we have a start location (optional while playing a file, the position is estimated then)
void DabRadio::_slot_handle_map_button()
{
  if (!mIsFileMode && !_is_local_pos_valid())
  {
    QMessageBox::information(this, "Data missing", "Provide your coordinates first on the configuration window!");
    return;
  }

  if (mpMapViewer == nullptr)
  {
    _open_map_viewer();
  }
  else
  {
    slot_map_terminate();
  }
}

void DabRadio::_open_map_viewer()
{
  mpMapViewer.reset(new MapViewer(this, mLocalPos));
  mMaxDistance = -1;
  mpTiiManager->set_map_viewer(mpMapViewer.get());
  _set_map_button(EMapButtonState::On);
  Settings::MapViewer::varUiVisible.write(true);
}

// reopen the map if it was open at the last shutdown (silently skipped if the needed data are missing)
void DabRadio::_restore_map_viewer_from_config()
{
  if (mpMapViewer == nullptr && Settings::MapViewer::varUiVisible.read().toBool() && mChannelDesc.tiiFile && (mIsFileMode || _is_local_pos_valid()))
  {
    _open_map_viewer();
  }
}

bool DabRadio::_is_local_pos_valid() const
{
  return std::real(mLocalPos) != 0 && std::imag(mLocalPos) != 0;
}

void DabRadio::_adapt_map_viewer_to_play_mode(const bool iIsFileMode)
{
  if (mpMapViewer == nullptr)
  {
    return;
  }

  if (!iIsFileMode && !mpMapViewer->has_home()) // the map needs the home position while receiving from a device
  {
    slot_map_terminate();
    return;
  }

  mpMapViewer->reset();
}

void DabRadio::slot_map_terminate()
{
  mpTiiManager->set_map_viewer(nullptr);
  mpMapViewer.reset();
  _set_map_button(EMapButtonState::Off);

  if (!DabRadio::is_terminating()) // keep the state for the next start when the application is closed
  {
    Settings::MapViewer::varUiVisible.write(false);
  }
}

void DabRadio::_get_local_position_from_config(cf32& oLocalPos) const
{
  const f32 local_lat = Settings::Config::varLatitude.read().toFloat();
  const f32 local_lon = Settings::Config::varLongitude.read().toFloat();
  oLocalPos = cf32(local_lat, local_lon);
}

void DabRadio::_initialize_audio_output()
{
  AudioManager::SResourceConfig cfg;
  cfg.pAudioBufferFromDecoder = mpAudioBufferFromDecoder;
  cfg.pAudioBufferToOutput    = mpAudioBufferToOutput;
  cfg.pFrameBuffer            = mpFrameBuffer;
  cfg.pConfig                 = mpConfig.get();
  cfg.pTechDataWidget         = mpTechDataWidget.get();
  cfg.pLevelMeterLeft         = ui->levelMeterLeft;
  cfg.pLevelMeterRight        = ui->levelMeterRight;
  cfg.pLoudnessMeter          = ui->loudnessMeter;
  cfg.pSliderVolume           = ui->sliderVolume;
  cfg.pOpenFileDialog         = &mOpenFileDialog;
  cfg.pFrameDumpButton        = ui->btnDumpFrame;
  cfg.pAudioDumpButton        = ui->btnDumpAudio;

  mpAudioManager.reset(new AudioManager(cfg, this));

  connect(mpAudioManager.get(), &AudioManager::signal_audio_flags_used,          this, [this](bool sbr, bool ps, bool drc){ _set_status_info_status(mStatusInfo.SBR, sbr); _set_status_info_status(mStatusInfo.PS, ps); _set_status_info_status(mStatusInfo.Drc, drc); });
  connect(mpAudioManager.get(), &AudioManager::signal_output_sample_rate,        this, [this](u32 v){ _set_status_info_status(mStatusInfo.OutSampRate, v); });
  connect(mpAudioManager.get(), &AudioManager::signal_unmute_requested,          this, [this](){ _slot_update_mute_state(false); });
  connect(mpAudioManager.get(), &AudioManager::signal_audio_buffer_filled_state, this, &DabRadio::slot_show_audio_buffer_filled_state);
}

AudioPipeline* DabRadio::get_audio_pipeline() const
{
  return mpAudioManager ? mpAudioManager->get_audio_pipeline() : nullptr;
}

// MOT wrappers — backend classes (MotObject, PadHandler) reference DabRadio* directly
void DabRadio::slot_handle_mot_object(const QByteArray& iResult, const QString& iObjectName, const i32 iContentType, const bool iDirElement) const
{
  // qDebug() << "MOT progress: " << iResult.length() << iObjectName << iContentType << iDirElement;
  // SPI (EPG) objects in the X-PAD use an own X-PAD AppTy and are handled by a MotHandler of the PadHandler (like in a packet service)
  mpEpgMotHandler->handle_mot_object(iResult, iObjectName, iContentType, iDirElement);
}

void DabRadio::slot_handle_spi_object(const SMotSpiObject& iObject) const
{
  mpEpgManager->handle_spi_object(iObject);
  mpEpgCache->store(iObject);
}

void DabRadio::slot_trigger_mot_indicator() const
{
  mpEpgMotHandler->trigger_mot_indicator();
}

void DabRadio::_initialize_epg_mot_handler()
{
  EpgMotHandler::SResourceConfig cfg;
  cfg.pConfig           = mpConfig.get();
  cfg.pPictureLabel     = ui->lblPicture;
  cfg.pBtnOpenSlsFolder = ui->btnOpenSlsFolder;
  cfg.pBtnDlText        = ui->btnDlText;
  cfg.pOpenFileDialog   = &mOpenFileDialog;
  mpEpgMotHandler.reset(new EpgMotHandler(cfg, this));

  mpEpgMotHandler->slot_init_paths();

  connect(mpEpgMotHandler.get(), &EpgMotHandler::signal_mot_indicator, this, [this](bool b) { _set_status_info_status(mStatusInfo.SLS, b); });
}

void DabRadio::_initialize_epg()
{
  qRegisterMetaType<SMotSpiObject>();

  mpEpgManager.reset(new EpgManager(this));
  mpEpgCache = std::make_unique<EpgCache>(QDir(get_app_cache_dir()).filePath("epg_cache"));
  connect(mpEpgManager.get(), &EpgManager::signal_epg_available, this, [this](const bool iAvailable)
  {
    _update_epg_button();

    // no EPG data (e.g. after an ensemble change) -> close the viewer, it can be reopened with the button when new data arrive
    // (it is kept open if it shows the EPG of other ensembles)
    if (!iAvailable && mpEpgViewer != nullptr && mpEpgViewer->isVisible() && !mpEpgViewer->has_other_ensembles())
    {
      mpEpgViewer->hide();
    }
  });
  connect(mpEpgManager.get(), &EpgManager::signal_epg_changed, this, [this]()
  {
    _store_received_logos();
    mpEpgMotHandler->save_epg_xmltv(*mpEpgManager, mChannelDesc.ecc_byte, (u16)mChannelDesc.Eid);
    mpServiceListHandler->update_view(); // new logos or programmes
    _update_now_playing();

    auto& spiData = mStatusInfo.SpiData;
    _set_status_info_available(spiData[(usize)Spi::EContentKind::ProgrammeInformation], mpEpgManager->has_data());
    _set_status_info_available(spiData[(usize)Spi::EContentKind::ServiceInformation], mpEpgManager->has_service_information());
    _set_status_info_available(spiData[(usize)Spi::EContentKind::Logo], mpEpgManager->has_logos());

    if (mpEpgViewer != nullptr && mpEpgViewer->isVisible())
    {
      mpEpgViewer->slot_update();
    }
  });
}

// The filter chips above the service list, they can be combined ("All" resets them)
void DabRadio::_initialize_service_filter()
{
  const QString chipStyle = get_filter_chip_style_sheet();
  for (QPushButton* const pChip : { ui->btnFilterAll, ui->btnFilterFav, ui->btnFilterChannel, ui->btnTargetService })
  {
    pChip->setStyleSheet(chipStyle);
    pChip->setFocusPolicy(Qt::NoFocus);
  }
  ui->btnTargetService->setIconSize(QSize(14, 14));

  connect(ui->btnFilterFav, &QPushButton::toggled, this, [this](const bool iChecked)
  {
    mpServiceListHandler->set_favorites_only(iChecked);
    _update_service_filter_chips();
  });
  // the current channel filter is the setting of the ensemble list, it reports back via _slot_show_current_fid_or_ch_only()
  connect(ui->btnFilterChannel, &QPushButton::clicked, this, [this](const bool iChecked) { mpEnsembleList->set_show_current_fid_or_ch_only(iChecked); });
  connect(ui->btnFilterAll, &QPushButton::clicked, this, [this]()
  {
    ui->btnFilterFav->setChecked(false);
    mpEnsembleList->set_show_current_fid_or_ch_only(false);
    _update_service_filter_chips();
  });
  connect(mpServiceListHandler.get(), &ServiceListHandler::signal_list_reloaded, this, &DabRadio::_update_service_filter_chips);

  _update_service_filter_chips();
}

void DabRadio::_update_service_filter_chips() const
{
  const bool anyFilter = ui->btnFilterFav->isChecked() || ui->btnFilterChannel->isChecked();
  ui->btnFilterAll->setChecked(!anyFilter);
  ui->btnFilterAll->setText(QSL("All %1").arg(mpServiceListHandler->get_num_services()));
  ui->btnFilterFav->setText(QSL("★ %1").arg(mpServiceListHandler->get_num_favorites()));

  const QString& fIdOrCh = mChannelDesc.get_fId_or_ch();
  ui->btnFilterChannel->setText(mIsFileMode || fIdOrCh.isEmpty() ? QSL("Ch") : fIdOrCh);
}

// Stores the logos received via SPI in the persistent logo cache (for the service list). The SPI data can also contain
// the logos of services of other ensembles (e.g. of a regional multiplex), these are stored as well.
void DabRadio::_store_received_logos() const
{
  if (mChannelDesc.ecc_byte == 0)
  {
    return; // the logos are identified by ECC and SId, wait for the ECC
  }

  std::map<u32, u8> services = mpEpgManager->get_logo_services(); // SId -> ECC (0 if not known)

  // the services of the running ensemble get the ECC of the ensemble (as in the service list)
  for (const auto& service : mServiceList)
  {
    services[service.SId] = mChannelDesc.ecc_byte;
  }

  for (const auto& [SId, bearerEcc] : services)
  {
    u8 ecc = bearerEcc;

    if (ecc == 0)
    {
      if (SId > 0xFFFF)
      {
        ecc = (u8)(SId >> 24); // a 32 bit SId (data service) contains the ECC
      }
      else if (((SId >> 12) & 0xF) == ((mChannelDesc.Eid >> 12) & 0xF))
      {
        ecc = mChannelDesc.ecc_byte; // same country id as the running ensemble
      }
      else
      {
        continue; // the country of the service is unknown
      }
    }

    const QPixmap logo = mpEpgManager->get_logo(SId, LogoCache::cLogoSize);
    if (!logo.isNull())
    {
      if (mpLogoCache->store(ecc, SId, logo.toImage()))
      {
        qCInfo(sLogDabRadio).nospace() << "Stored new logo of SId " << Qt::hex << SId << " (ECC " << (u32)ecc << ")";
      }
    }
  }
}

// Shows the logo (or a placeholder with the first letter) and the current EPG programme of the played service
void DabRadio::_update_now_playing() const
{
  const u32 SId = mCurPrimaryAudioService.SId;
  const QString& serviceLabel = mCurPrimaryAudioService.serviceLabel;

  if (SId == 0 || !mIsChannelRunning.load())
  {
    return;
  }

  // logo: received in this ensemble, else from the cache
  constexpr i32 cLogoSize = LogoCache::cLogoSize; // the logo is shown 1:1 without further scaling
  QImage logo = mpEpgManager->get_logo(SId, LogoCache::cLogoSize).toImage();
  if (logo.isNull() && mChannelDesc.ecc_byte != 0)
  {
    logo = mpLogoCache->get(mChannelDesc.ecc_byte, SId);
  }

  QPixmap pixmap(cLogoSize, cLogoSize);
  pixmap.fill(Qt::transparent);
  {
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    if (!logo.isNull())
    {
      painter.drawImage(0, 0, LogoCache::to_square(logo));
    }
    else // placeholder like in the service list
    {
      QFont font = ui->lblServiceLogo->font();
      font.setPointSize(20);
      draw_logo_placeholder(painter, QRect(0, 0, cLogoSize, cLogoSize), serviceLabel, font, 6);
    }
  }
  ui->lblServiceLogo->setPixmap(pixmap);

  // current programme with the progress, the next programme in the tool tip
  const std::optional<Spi::SProgramme> programme = mpEpgManager->get_current_programme(SId);

  if (!programme.has_value())
  {
    ui->lblEpgNow->setStyleSheet(QSL("QLabel { color: #6c727c; }"));
    ui->lblEpgNow->setText(QSL("No programme information"));
    ui->lblEpgNow->setToolTip("");
    ui->lblEpgRemaining->setText("");
    ui->progEpg->setValue(0);
    return;
  }

  const i32 ltoSec = mpEpgManager->get_lto_minutes() * 60;
  const QDateTime now = mpEpgManager->get_current_time();
  QString nowText = programme->names.best();
  QString remainText;
  i32 progress = 0;

  if (programme->startTime.isValid())
  {
    nowText = programme->startTime.toOffsetFromUtc(ltoSec).toString("HH:mm") + QSL("  ") + nowText;

    if (programme->durationSec > 0)
    {
      const qint64 elapsedSec = programme->startTime.secsTo(now);
      const qint64 remainMin = (programme->durationSec - elapsedSec + 59) / 60;
      remainText = QSL("%1 min left").arg(std::max<qint64>(remainMin, 0));
      progress = (i32)std::clamp<qint64>(elapsedSec * 1000 / programme->durationSec, 0, 1000);
    }
  }

  QString toolTip = QSL("<b>%1</b>").arg(programme->names.best().toHtmlEscaped());
  if (!programme->shortDescription.isEmpty())
  {
    toolTip += QSL("<br>") + programme->shortDescription.toHtmlEscaped();
  }

  // the next programme
  for (const auto& p : mpEpgManager->get_programmes(SId))
  {
    if (p.startTime.isValid() && p.startTime > now)
    {
      toolTip += "<br><br>" + tr("Next: %1  %2").arg(p.startTime.toOffsetFromUtc(ltoSec).toString("HH:mm"), p.names.best().toHtmlEscaped());
      break;
    }
  }

  ui->lblEpgNow->setStyleSheet(QSL("QLabel { color: #e4e6ea; }"));
  ui->lblEpgNow->setText(nowText);
  ui->lblEpgNow->setToolTip(toolTip);
  ui->lblEpgRemaining->setText(remainText);
  ui->progEpg->setValue(progress);
}

// Text of the current programme of a service of the running ensemble (from the EPG), e.g. "News · until 22:00"
QString DabRadio::_get_current_programme_text(const u32 iSId) const
{
  const std::optional<Spi::SProgramme> programme = mpEpgManager->get_current_programme(iSId);

  if (!programme.has_value())
  {
    return {};
  }

  QString text = programme->names.best();

  if (programme->startTime.isValid() && programme->durationSec > 0)
  {
    const QDateTime endLocal = programme->startTime.addSecs(programme->durationSec).toOffsetFromUtc(mpEpgManager->get_lto_minutes() * 60);
    text += QSL(" · until ") + endLocal.toString("HH:mm");
  }
  return text;
}

void DabRadio::_initialize_tii_manager()
{
  TiiManager::SResourceConfig cfg;
  cfg.pConfig        = mpConfig.get();
  cfg.pLblTii        = ui->lblTii;
  cfg.pLblTiiDetails = ui->lblTiiDetails;
  cfg.pParentWidget  = this;
  mpTiiManager.reset(new TiiManager(cfg, this));

  const bool ok = mpTiiManager->init_tii_file();
  mChannelDesc.tiiFile = ok;

  // the error text replaces the button tool tip, so keep the original one to restore it when the file gets valid again
  connect(mpTiiManager.get(), &TiiManager::signal_tii_file_status, this, [this, mapToolTip = ui->btnMap->toolTip()](bool valid, const QString& toolTip) {
    mChannelDesc.tiiFile = valid;
    ui->btnMap->setEnabled(valid && !mIsEtiMode);
    ui->btnMap->setToolTip(valid ? mapToolTip : toolTip);
  });
}

void DabRadio::_initialize_and_start_timers()
{
  // The displaytimer is there to show the number of seconds running and handle - if available - the tii data
  mDisplayTimer.setInterval(cDisplayTimeoutMs);
  connect(&mDisplayTimer, &QTimer::timeout, this, &DabRadio::_slot_update_time_display);
  mDisplayTimer.start(cDisplayTimeoutMs);

  // the EPG viewer is frozen after a channel change until the FIB is loaded, at the latest until this timeout
  mEpgViewerFreezeTimer.setSingleShot(true);
  mEpgViewerFreezeTimer.setInterval(cEpgViewerFreezeTimeoutMs);
  connect(&mEpgViewerFreezeTimer, &QTimer::timeout, this, &DabRadio::_unfreeze_epg_viewer);

  // timer for scanning
  mScanSecurityTimer.setSingleShot(true);
  mScanSecurityTimer.setInterval(cScanningTimeoutMs);
  connect(&mScanSecurityTimer, &QTimer::timeout, this, &DabRadio::_slot_scanning_security_timeout);

  constexpr i32 cDeepScanIdleCheckMs = 125; // interval to check whether the data read before the jump to the file begin are processed
  mDeepScanStartTimer.setSingleShot(true);
  mDeepScanStartTimer.setInterval(cDeepScanIdleCheckMs);
  connect(&mDeepScanStartTimer, &QTimer::timeout, this, &DabRadio::_slot_start_deep_scan_collecting);

  constexpr i32 cDeepScanEndDelayMs = 100;
  mDeepScanEndTimer.setSingleShot(true);
  mDeepScanEndTimer.setInterval(cDeepScanEndDelayMs);
  connect(&mDeepScanEndTimer, &QTimer::timeout, this, &DabRadio::_slot_finish_deep_scan_of_file);

  // mEnsembleList.FibTimeoutTimer.setSingleShot(true);
  mEnsListRetriggerTimer.setSingleShot(true);
  connect(&mEnsListRetriggerTimer, &QTimer::timeout, this, &DabRadio::_slot_ensemble_list_retrigger_timeout);

  mClockResetTimer.setSingleShot(true);
  connect(&mClockResetTimer, &QTimer::timeout, [this](){ _set_clock_text(); });
}

void DabRadio::slot_check_for_update()
{
  _check_on_github_for_update(true);
}

void DabRadio::_slot_check_for_update()
{
  if (!Settings::Config::cbCheckForUpdates.read().toBool())
  {
    qCDebug(sLogDabRadio) << "Update check is switched off";
    return;
  }

  const QDateTime lastUpdateCheckDate = Settings::Main::varUpdateCheckTime.read().toDateTime();

  if (lastUpdateCheckDate.isValid()) // if no entry is set in the settings this would be invalid
  {
    const i32 diffDaysToLastCheck = (i32)lastUpdateCheckDate.daysTo(QDateTime::currentDateTime());
    const i32 diffDaysWanted = Settings::Config::sbUpdateCheckDays.read().toInt();

    if (diffDaysToLastCheck < diffDaysWanted)
    {
      qCDebug(sLogDabRadio) << "Checking for update remaining days:" << diffDaysWanted - diffDaysToLastCheck;
      return;
    }
  }

  _check_on_github_for_update(false);
}

void DabRadio::_check_on_github_for_update(const bool iShowStatus)
{
  UpdateChecker* updateChecker = new UpdateChecker(this);

  if (iShowStatus)
  {
    mpConfig->btnCheckForUpdate->setEnabled(false);
    mpConfig->lblUpdateStatus->setStyleSheet("");
    mpConfig->lblUpdateStatus->setText("Checking for update on GitHub...");
    mpConfig->lblUpdateStatus->setVisible(true);
  }

  auto show_status = [this, iShowStatus](const QString& iText, const QString& iColor)
  {
    if (!iShowStatus) return;
    mpConfig->lblUpdateStatus->setStyleSheet("color: " + iColor + ";");
    mpConfig->lblUpdateStatus->setText(iText);
    mpConfig->btnCheckForUpdate->setEnabled(true);
  };

  auto update_checker = [this, updateChecker, show_status](const bool result)
  {
    updateChecker->deleteLater();

    if (result)
    {
      const AppVersion verNew(updateChecker->version());
      const AppVersion verCur(PRJ_VERS);

      if (!verCur.isValid())
      {
        const QString text = "The current application version assignment is invalid";
        qCCritical(sLogDabRadio).noquote() << text;
        show_status(text, "#E04040");
        return;
      }

      if (verNew.isValid())
      {
        Settings::Main::varUpdateCheckTime.write(QDateTime::currentDateTime());

        if (verNew > verCur)
        {
          qCInfo(sLogDabRadio, "New application version found: %s", updateChecker->version().toUtf8().data());
          show_status("New version " + verNew.toString() + " is available (current is " + verCur.toString() + ")", "#40C040");

          const i32 diffDaysWanted = Settings::Config::sbUpdateCheckDays.read().toInt();
          const auto dialog = new UpdateDialog(updateChecker->version(), updateChecker->releaseNotes(),
                                               Qt::WindowTitleHint | Qt::WindowCloseButtonHint, diffDaysWanted, this);
          connect(dialog, &UpdateDialog::finished, dialog, &QObject::deleteLater);
          dialog->open();
        }
        else if (verNew == verCur)
        {
          const QString text = "This DABstar version " + verCur.toString() + " is up to date";
          qCInfo(sLogDabRadio).noquote() << text;
          show_status(text, "#40C040");
        }
        else
        {
          const QString text = "The latest version on GitHub is " + verNew.toString() + ", but this version is assigned as " + verCur.toString() + "! -> skip update";
          qCWarning(sLogDabRadio).noquote() << text;
          show_status(text, "#E0A030");
        }
      }
      else
      {
        const QString text = "Update check failed! Invalid version information on GitHub.";
        qCWarning(sLogDabRadio).noquote() << text;
        show_status(text, "#E04040");
      }
    }
    else
    {
      const QString text = "Update check failed! Maybe a network issue to Github?";
      qCWarning(sLogDabRadio).noquote() << text;
      show_status(text, "#E04040");
    }
  };

  connect(updateChecker, &UpdateChecker::finished, this, update_checker);

  updateChecker->check();
}

void DabRadio::_initialize_signal_slot_connections()
{
  // DabRadio UI connections
  assert(ui != nullptr);
  connect(ui->btnFib, &QPushButton::clicked, this, &DabRadio::_slot_handle_content_button);
  connect(ui->btnTechDetails, &QPushButton::clicked, this, &DabRadio::_slot_handle_tech_detail_button);
  connect(ui->btnSpectrumScope, &QPushButton::clicked, this, &DabRadio::_slot_handle_spectrum_button);
  connect(ui->btnDeviceWidget, &QPushButton::clicked, this, &DabRadio::_slot_handle_device_widget_button);
  connect(ui->btnTargetService, &QPushButton::clicked, this, &DabRadio::_slot_handle_target_service_button);
  connect(ui->btnMuteAudio, &QPushButton::clicked, this, &DabRadio::_slot_handle_mute_button);
  connect(ui->btnTii, &QPushButton::clicked, mpTiiManager.get(), &TiiManager::slot_handle_tii_button);
  connect(ui->btnCir, &QPushButton::clicked, this, &DabRadio::_slot_handle_cir_button);
  connect(ui->btnOpenSlsFolder, &QPushButton::clicked, this, &DabRadio::_slot_handle_open_sls_folder_button);
  connect(ui->btnToggleMeterMode, &QPushButton::clicked, this, &DabRadio::_slot_toggle_level_meter_mode);
  connect(ui->btnAudioLeveling, &QPushButton::clicked, this, &DabRadio::_slot_handle_audio_leveling_button);
  connect(ui->btnAudioEffects, &QPushButton::clicked, this, &DabRadio::_slot_handle_audio_effects_button);
  ui->btnAudioEffects->setContextMenuPolicy(Qt::CustomContextMenu);
  connect(ui->btnAudioEffects, &QPushButton::customContextMenuRequested, this, &DabRadio::_slot_show_audio_effects_preset_menu);
  connect(ui->btnCoherent, &QPushButton::clicked, this, &DabRadio::_slot_handle_coherent_button);

  // configuration UI connections
  assert(mpConfig != nullptr);
  connect(mpConfig.get(), &Configuration::signal_handle_dc_and_iq_corr, this, &DabRadio::slot_handle_dc_and_iq_corr);
  connect(mpConfig->cbAudioLeveling, &QCheckBox::toggled, this, &DabRadio::_slot_update_audio_leveling_button);
  connect(mpConfig->cbAudioEffects, &QCheckBox::toggled, this, &DabRadio::_slot_update_audio_effects_button);
  connect(mpConfig->cbTestTone, &QPushButton::clicked, mpAudioManager.get(), &AudioManager::slot_set_test_tone);
  connect(mpConfig->sbPeakLevelDelay, &QSpinBox::valueChanged, mpAudioManager.get(), &AudioManager::slot_update_peak_level_delay);
  connect(mpConfig->btnResetSync, &QPushButton::clicked, this, &DabRadio::_slot_handle_reset_button);
  connect(mpConfig->btnSetToDefaults, &QPushButton::clicked, this, &DabRadio::_slot_handle_set_to_defaults_button);
  connect(ui->btnDumpRaw, &QPushButton::clicked, this, &DabRadio::_slot_handle_source_dump_button);
  connect(ui->btnDumpEti, &QPushButton::clicked, this, &DabRadio::_slot_handle_eti_button);
  connect(mpConfig->btnLoadTiiTable, &QPushButton::clicked, this, &DabRadio::slot_load_table);
  connect(mpConfig->cmbSoundOutput, qOverload<i32>(&QComboBox::activated), this, &DabRadio::slot_set_stream_selector);
  connect(mpConfig.get(), &Configuration::signal_coordinates_changed, this, [this]() { _get_local_position_from_config(mLocalPos); mpTiiManager->set_local_pos(mLocalPos); });
  connect(mpConfig->cbUseDcAvoidance, &QCheckBox::clicked, this, &DabRadio::slot_handle_dc_avoidance_algorithm);
  connect(mpConfig->sbTiiThreshold, &QSpinBox::valueChanged, mpTiiManager.get(), &TiiManager::slot_handle_tii_threshold);
  connect(mpConfig->cbTiiCollisions, &QCheckBox::clicked, mpTiiManager.get(), &TiiManager::slot_handle_tii_collisions);
  connect(mpConfig->sbTiiSubId, &QSpinBox::valueChanged, mpTiiManager.get(), &TiiManager::slot_handle_tii_subid);
  connect(mpConfig->cbSaveSlides, &QCheckBox::toggled, mpEpgMotHandler.get(), &EpgMotHandler::slot_handle_slide_saving);
  connect(mpConfig->cbSaveSlidesFlatLink, &QCheckBox::clicked, mpEpgMotHandler.get(), &EpgMotHandler::slot_check_flat_links);
  connect(mpConfig->cbSaveEpgXmltv, &QCheckBox::clicked, this, [this](bool)
  {
    mpEpgMotHandler->save_epg_xmltv(*mpEpgManager, mChannelDesc.ecc_byte, (u16)mChannelDesc.Eid); // write the current data directly if switched on
  });
  connect(ui->btnDlText, &QPushButton::clicked, mpEpgMotHandler.get(), &EpgMotHandler::slot_handle_dl_text_button);
  connect(mpConfig.get(), &Configuration::signal_data_base_path_changed, mpEpgMotHandler.get(), &EpgMotHandler::slot_init_paths);
  connect(mpConfig->btnCheckForUpdate, &QPushButton::clicked, this, &DabRadio::slot_check_for_update);
  connect(mpConfig->cbUseStrongestPeak, &QCheckBox::stateChangedSubst, mpTiiManager.get(), &TiiManager::slot_use_strongest_peak);

  // Tech data connections
  assert(mpTechDataWidget != nullptr);

  // Service list connections
  assert(mpServiceListHandler != nullptr);
  connect(mpServiceListHandler.get(), &ServiceListHandler::signal_selection_changed, this, &DabRadio::_slot_service_changed);
  connect(ui->ledFilterInServiceList, &QLineEdit::textChanged, mpServiceListHandler.get(), &ServiceListHandler::set_filter_text);
}

