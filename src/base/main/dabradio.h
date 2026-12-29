/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C) 2013, 2014, 2015, 2016, 2017
 *    Jan van Katwijk (J.vanKatwijk@gmail.com)
 *    Lazy Chair Computing
 *
 *    This file is part of the Qt-DAB (formerly SDR-J, JSDR).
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
#pragma once

#include "dab_constants.h"
#include "dab_processor.h"
#include "ringbuffer.h"
#include "band_handler.h"
#include "process_params.h"
#include "dl_cache.h"
#include "content_table.h"
#include "openfiledialog.h"
#include "device_selector_if.h"
#include "epg_mot_handler.h"
#include "mot_spi_object.h"
#include "spi_types.h"
#include "tii_manager.h"
#include "ensemble_list.h"
#include "dab_channel_desc.h"
#include "traffic_light.h"
#include "dl_plus.h"
#include <QDateTime>
#ifdef  DATA_STREAMER
  #include "tcp_server.h"
#endif
#include <array>
#include <map>
#include <memory>
#include <optional>
#include <QStringList>
#include <QVector>
#include <QByteArray>
#include <QLabel>
#include <QTimer>
#include <sndfile.h>

class Ui_DabRadio;
class SpectrumViewer;
class CirViewer;
class Configuration;
class QSettings;
class Qt_Audio;
class EpgManager;
class DeepScanCollector;
class EpgCache;
class EpgViewer;
class ServiceListHandler;
class LogoCache;
class TechData;
class MapViewer;
class IndicatorButton;
class EnsembleList;
class DabDatabase;
class ItuTables;
class AudioManager;
class AudioPipeline;
class MotSlideProgress;
class WindowVisibilityWatcher;
struct SIdentInfoEL;
struct SScanResultEL;

struct SDabService
{
  // Basic data (enough for audio playback)
  u32 SId = 0;
  i32 SubChId = 0;

  // Extended data (needs more data from the FIB which could take a bit longer to be received)
  i32 SCIdS = 0;
  QString serviceLabel;
};

struct STheTime
{
  i32 year;
  i32 month;
  i32 day;
  i32 hour;
  i32 minute;
  i32 second; // == -1: no seconds known
};

// selected actions of the "Set Defaults..." dialog, they are executed in main() after the shutdown before the restart
struct SSetToDefaultsOptions
{
  bool resetWindowGeometry = false;
  bool resetHomeLocation = false;
  bool resetAudioEffectsUserPresets = false;
  bool deleteFftwWisdom = true;
  bool resetSettings = true;
  bool deleteDatabase = false;
  bool deleteCache = false;
};

class DabRadio : public QWidget
{
Q_OBJECT
public:
  DabRadio(QSettings* ipSettings, const DabDatabase& iDabDatabase, i32 iDataPort, QWidget* iParent);
  ~DabRadio() override;

  static constexpr i32 cExitCodeSetToDefaults = 0x5E7D; // application exit code to request a reset of all settings and a restart

  [[nodiscard]] const SSetToDefaultsOptions& get_set_to_defaults_options() const { return mSetToDefaultsOptions; }

  [[nodiscard]] static bool is_terminating() { return sIsTerminating || (qApp != nullptr && qApp->closingDown()); }

  AudioPipeline* get_audio_pipeline() const;

  // the JRN button opens the latest registered Journaline viewer
  void register_journaline_viewer(QWidget* ipViewerWidget);
  void unregister_journaline_viewer(const QWidget* ipViewerWidget);
  void set_journaline_data_received(const QWidget* ipViewerWidget);

  enum EAudioFlags : u32
  {
    AFL_NONE     = 0x0,
    AFL_SBR_USED    = 0x1,
    AFL_PS_USED     = 0x2,
    AFL_DRC_PRESENT = 0x4  // DRC (Dynamic Range Control) data are present in the audio stream
  };

private:
  static constexpr i32 cDisplayTimeoutMs     = 1000;
  static constexpr i32 cDeferredDataCheckMs     = 1000; // interval to check whether all data for the ensemble list are received
  static constexpr i32 cDeferredDataCheckFastMs = 100;  // same, while a file is read with maximum speed
  static constexpr i32 cMinDeferredDataChecksFast = 3;
  static constexpr i32 cDeferredDataMaxWaitMs   = 5000; // give up then
  static constexpr i32 cScanningTimeoutMs    = 6000; // max. waiting time for signal and FIB audio data while scanning
  static constexpr i32 cClockResetTimeoutMs  = 5000;
  static constexpr i32 cEpgViewerFreezeTimeoutMs = 10000; // max. time the EPG viewer is frozen after a channel change (if the FIB is not loaded)
  static constexpr i32 cDataActivityMs       = 100;  // shown time of the SPI, DL+ and Journaline data receiving indicators (like SLS)

  inline static bool sIsTerminating = false;

  SSetToDefaultsOptions mSetToDefaultsOptions; // selected in the "Set Defaults..." dialog
  const QString mDbFileName; // only for information in the "Set Defaults..." dialog

  template<typename T>
  struct StatusInfoElem
  {
    T value{};
    QColor colorOn;
    QColor colorOff;
    bool available = false; // only for bool: if available (signalled), the light is steady on and goes off on activity (router LED style)
    QLabel* pLbl = nullptr;
  };

  struct StatusInfo
  {
    StatusInfoElem<bool> Stereo;
    StatusInfoElem<bool> SLS;         // available: slideshow signalled in FIG 0/13 (steady on), value: MOT data are received (light goes off if available, else on)
    StatusInfoElem<bool> TP;          // service supports road traffic announcements (FIG 0/18)
    StatusInfoElem<bool> SBR;
    StatusInfoElem<bool> PS;
    StatusInfoElem<bool> Drc;         // DRC data are present in the audio stream (not applied yet)
    StatusInfoElem<bool> DlPlus;      // available: DL+ tags received for the current service, value: DL+ data are received
    StatusInfoElem<bool> Journaline;  // available: Journaline data received for the current service, value: new data are received
    StatusInfoElem<bool> Alt;         // service is transmitted on FM (FIG 0/6 and FIG 0/21) or in other DAB ensembles (FIG 0/24 and FIG 0/21) too
    StatusInfoElem<bool> Announce;
    StatusInfoElem<bool> EWS;         // ensemble related, so it is only reset on channel stop
    std::array<StatusInfoElem<bool>, Spi::cNumContentKinds> SpiData; // index Spi::EContentKind, ensemble related; available: data decoded, value: data are received
    StatusInfoElem<i32>  InpBitRate;  // tricky: bit rates must be of type i32
    StatusInfoElem<u32>  OutSampRate; // tricky: sample rates must be of type u32
    StatusInfoElem<const char*> ProtLevel;
    StatusInfoElem<const char*> AudioStandard;
  };

  struct SScanResult
  {
    u32 nrChannels = 0;
    u32 nrAudioServices = 0;
    u32 nrNonAudioServices = 0;
    QString lastFIdOrCh;
  };

  struct SDumpStatus
  {
    bool etiDumpActive = false;
    bool rawDumpActive = false;
    SNDFILE* pRawDumper = nullptr;
  };

  Ui_DabRadio* const ui;

  RingBuffer<cf32>* const mpSpectrumBuffer;
  RingBuffer<cf32>* const mpIqBuffer;
  RingBuffer<f32>* const mpCarrBuffer;
  RingBuffer<f32>* const mpResponseBuffer;
  RingBuffer<u8>* const mpFrameBuffer;
  RingBuffer<u8>* const mpDataBuffer;
  RingBuffer<i16>* const mpAudioBufferFromDecoder;
  RingBuffer<i16>* const mpAudioBufferToOutput;
  RingBuffer<i16>* const mpTechDataBuffer;
  RingBuffer<cf32>* const mpCirBuffer;

  const QString mVersionStr{PRJ_VERS};

  QScopedPointer<SpectrumViewer> mpSpectrumViewer;
  QScopedPointer<CirViewer> mpCirViewer;
  QScopedPointer<MapViewer> mpMapViewer;
  QScopedPointer<FibContentTable> mpFibContentTable;
  QScopedPointer<TechData> mpTechDataWidget;
  QScopedPointer<Configuration> mpConfig;
  QScopedPointer<ItuTables> mpItuTables;
  QScopedPointer<DabProcessor> mpDabProcessor;
  QScopedPointer<EpgManager> mpEpgManager;
  std::unique_ptr<DeepScanCollector> mpDeepScanCollector; // only existing while a file is read by a deep scan, must be deleted after stopping the services
  std::unique_ptr<EpgCache> mpEpgCache; // received SPI (EPG) objects of all ensembles
  QScopedPointer<EpgViewer> mpEpgViewer;
  QScopedPointer<ServiceListHandler> mpServiceListHandler;
  std::unique_ptr<LogoCache> mpLogoCache; // station logos of all services (received via SPI)
  QScopedPointer<EnsembleList> mpEnsembleList;
  QScopedPointer<AudioManager> mpAudioManager;
  QScopedPointer<EpgMotHandler> mpEpgMotHandler;
  QScopedPointer<TiiManager> mpTiiManager;
  QScopedPointer<MotSlideProgress> mpMotSlideProgress;
  std::unique_ptr<IDeviceHandler> mpInputDevice;
  WindowVisibilityWatcher* mpDeviceWindowWatcher = nullptr;
  WindowVisibilityWatcher* mpFibWindowWatcher = nullptr;
  WindowVisibilityWatcher* mpJournalineWindowWatcher = nullptr;

  // Counters and indices
  i32 mMaxDistance = -1;
  u32 mResetRingBufferCnt = 0;
  i32 mEnsListRetriggerCnt = 0;
  usize mPreviousIdleTime = 0;
  usize mPreviousTotalTime = 0;

  // File handles
  FILE* mpFicDumpPointer = nullptr;

  static constexpr u32 cRawDumpColor = 0x4A7898;
  static constexpr u32 cEtiDumpColor = 0x9A6A3A;
  static constexpr u32 cEpgColor = 0xB89028;
  static constexpr u32 cEpgOutdatedColor = 0xC03030;
  static constexpr u32 cJournalineColor = 0xFF7D6A; // used for the JRN button and the JRN indicator

  // Dump timers
  uint32_t mRawDumpTimer = 0;
  uint32_t mEtiDumpTimer = 0;

  // QTimer objects
  QTimer mDisplayTimer;
  QTimer mDeepScanStartTimer; // waits after the jump to the file begin
  QTimer mDeepScanEndTimer;   // waits for the last results after the file end
  QTimer mScanSecurityTimer;
  QTimer mClockResetTimer;
  QTimer mEnsListRetriggerTimer; // if some data still missing (e.g., DateTime and EnsembleName to give more time)
  QTimer mEpgViewerFreezeTimer;  // the EPG viewer is frozen while it is active, see _freeze_epg_viewer()
  std::array<QTimer, Spi::cNumContentKinds> mSpiActivityTimers; // index Spi::EContentKind, switch off the SPI receiving indicators
  QTimer mDlPlusActivityTimer; // switches off the DL+ receiving indicator
  QTimer mJournalineActivityTimer; // switches off the Journaline receiving indicator

  // Booleans
  bool mIsFileMode = false;
  bool mIsEtiMode = false;                // the input device delivers ETI frames, so no sample related displays are possible
  bool mSuppressVisibilityStore = false;  // windows are hidden/shown temporarily, do not store this in the settings
  bool mFibTableClosedByApp = false;      // FIB window is closed due to a channel stop, do not store this in the settings
  struct SEtiHiddenWindows { bool spectrum = false; bool cir = false; bool tii = false; bool map = false; } mEtiHiddenWindows;
  i32 mFileSliderMovementPos = -1;
  bool mFilePaused = false;
  bool mFileServicesStarted = false; // the fast file playback is only allowed if the services of the file are known and started
  i32 mWindowBaseHeight = 0; // fixed window height without the file player bar
  QString mFileTotalTimeText;
  bool mUsingFileDevice = false;
  bool mMutingActive = false;
  bool mHasOtherEnsemblesEpg = false;     // the EPG cache contains programmes of other ensembles received live

  // Atomic booleans
  std::atomic<bool> mIsChannelRunning{false};
  std::atomic<bool> mIsScanning{false};
  bool mIsDeepScan = false; // the running scan is a deep scan (only valid with mIsScanning)

  // Complex types
  cf32 mLocalPos{};

  // Enums
  enum class EServiceListSrc { DEVICE_PLAYER, FILE_PLAYER };
  EServiceListSrc mEnsListServiceListSrc = EServiceListSrc::DEVICE_PLAYER;
  enum class EDipSyncState { NotSetYet, DipFound, DipNotFound };
  EDipSyncState mDipSyncState = EDipSyncState::NotSetYet;
  enum class ELevelMeterMode : u8 { AudioLevel = 0, SnrMer = 1 };
  ELevelMeterMode mLevelMeterMode = ELevelMeterMode::AudioLevel;
  enum class EFileEndAction { Stop = 0, Loop = 1, AutoNextService = 2 }; // same order as in cmbFileEndAction

  // Structures
  StatusInfo mStatusInfo{};
  QString mEnsChannelInfo; // channel (or file) shown in the ensemble header
  QString mEnsChannelToolTip; // frequency of the channel, shown as tool tip of the ensemble details (the text has no space for it)
  QString mEnsCountryName; // country shown in the ensemble header
  QString mEnsFlagFileName; // resource path of the country flag shown in the ensemble header, empty if not known
  i32 mServiceListMinute = -1; // the service list is repainted every minute (the current programmes change)
  SChannelDescriptor mChannelDesc{mIsFileMode};
  QDateTime mRecordStartUtc; // start time of the played file, calculated from the first received DAB time
  i32 mNumPendingStarts = 0; // > 0: results of the former channel or file could still be queued
  bool mIsFileAtBegin = false; // the file reader was not started yet since the file was opened
  bool mIsPlayTimeValid = false; // the file is read continuously from its beginning, necessary to calculate mRecordStartUtc
  SDabService mCurPrimaryAudioService{};
  SDabService mCurPrimaryPacketService{};
  STheTime mLocalTime{};
  STheTime mUTC{};
  SDumpStatus mDumpStatus{};
  SScanResult mScanResult{};

  // Vectors
  std::vector<SDabService> mCurSecondaryServiceVec;
  std::vector<SPacketData> mCurGlobalServiceVec; // running background services (SPI/EPG)
  std::vector<SServiceId> mServiceList;
  std::vector<QMetaObject::Connection> mSignalSlotConn;

  // Structures instances
  DynLinkCache mDynLabelCache{10};
  QString mDlText;              // current dynamic label text
  SDlPlusInfo mDlPlusInfo;      // current DL Plus information
  QTimer mDlExtraTimer;         // shows the further DL Plus information one after another
  usize mDlExtraIdx = 0;
  OpenFileDialog mOpenFileDialog;
  ProcessParams mProcessParams;
  std::unique_ptr<IDeviceSelector> mpDeviceSelector;

#ifdef DATA_STREAMER
  tcpServer* dataStreamer = nullptr;
#endif

  // DAB Processor Management
  void _connect_dab_processor_signals();
  void _disconnect_dab_processor_signals();
  void _create_and_init_dab_processor();
  void _delete_dab_processor();
  void _clean_up_dab_processor_and_input_device();
  void _create_new_input_device_and_dab_processor(const QString& iDeviceNameOrFileName);

  // Service Management
  bool _create_primary_backend_audio_service(const SAudioData& iAD);
  bool _create_primary_backend_packet_service(const SPacketData& iPD) const;
  bool _create_secondary_backend_packet_service(const SPacketData& iPD) const;
  bool _start_primary_and_secondary_service(u32 iSId, bool iStartPrimaryAudioOnly);
  void _stop_services(bool iStopAlsoGlobServices);

  // Channel and Playback Control
  void _start_channel(const QString& iFIdOrCh, u32 iSId);
  void _stop_channel();
  void _start_playing(const QString& iFIdOrCh, u32 iSId, bool iSameFIdOrCh);

  // Scanning Operations
  void _start_scanning(SChannelDescriptor& ioChannelDesc);
  void _stop_scanning(SChannelDescriptor& ioChannelDesc);
  void _update_scan_statistics(const QString& iFIdOrCh, const SServiceId& sl);
  void _check_for_itu_code();
  QString _get_scan_message(bool iEndMsg) const;
  void _begin_deep_scan_of_file();
  i64 mDeepScanLastFibCount = -1; // to recognize whether the decoder has processed all data
  i32 mDeepScanIdleCnt = 0;
  QString _get_record_start_str() const;
  [[nodiscard]] bool _is_quick_file_scan() const { return mIsFileMode && mIsScanning && !mIsDeepScan; }
  QString _get_record_length_str() const;
  std::map<u32, SServiceId> _get_unique_services() const; // key is the SId
  bool _is_deep_scan_reading_file() const { return mpDeepScanCollector != nullptr || mDeepScanStartTimer.isActive(); }
  void _collect_deep_scan_data_and_emit_to_ensemble_list(const SChannelDescriptor& iChannelDesc) const;

  // Dumping and Recording
  void _start_eti_handler(const SChannelDescriptor& iChannelDesc, SDumpStatus& ioDumpStatus);
  void _stop_eti_handler(SDumpStatus& ioDumpStatus) const;
  void _start_source_dumping(const SChannelDescriptor& iChannelDesc, SDumpStatus& ioDumpStatus);
  void _stop_source_dumping(SDumpStatus& ioDumpStatus) const;
  void _set_dump_button_emphasized(IndicatorButton* ipButton, bool iEmphasized, u32 iBaseColor) const;

  // Time and Date Handling
  void _get_ymd_from_mod_julian_date(i32& oYear, i32& oMonth, i32& oDay, const i32 iMJD) const;
  i32 _get_local_time(i32& oLocalHour, i32& oLocalMinute, i32 iUtcHour, i32 iUtcMinute, i32 iLtoMinutes) const;
  QString _conv_to_time_str(i32 iYear, i32 iMonth, i32 iDay, i32 iHours, i32 iMinutes, i32 iSeconds, bool iIsUtc) const;
  QString _seconds_to_timestring(u32 iTimer) const;

  // UI Display and Status Updates
  template <typename T> void _add_status_label_elem(StatusInfoElem<T>& ioElem, const u32 iColor, const QString& iName, const QString& iToolTip, QGridLayout* iopLayout, const i32 iRow, const i32 iCol);
  template <typename T> QLabel* _create_status_label_elem(StatusInfoElem<T>& ioElem, u32 iColor, const QString& iName, const QString& iToolTip);
  template <typename T> void _set_status_info_status(StatusInfoElem<T>& iElem, const T iValue) const;
  void _set_status_info_available(StatusInfoElem<bool>& ioElem, bool iAvailable) const;
  void _apply_status_info_color(const StatusInfoElem<bool>& iElem) const;
  void _clean_screen(StatusInfo& ioStatusInfo);
  void _reset_status_info(StatusInfo& ioStatusInfo) const;
  void _reset_spi_status_info();
  void _reset_journaline_status();
  void _show_ensemble_details() const;
  void _initialize_service_filter();
  void _update_service_filter_chips() const;
  void _store_received_logos() const;
  void _update_now_playing() const; // logo and current EPG programme of the "now playing" card
  [[nodiscard]] QString _get_current_programme_text(u32 iSId) const;
  void _display_service_label(const QString& iServiceLabel, u32 iSId) const;
  void _display_ensemble_name(const QString& iEnsName, std::optional<u32> iEId) const;
  void _write_warning_message(const QString& iMsg) const;
  static TrafficLight::EStage _fic_to_traffic_light_stage(i32 iSuccessPercent);
  static TrafficLight::EStage _rs_crc_to_traffic_light_stage(bool iRsError, bool iCrcError);
  static TrafficLight::EStage _error_to_traffic_light_stage(i32 iErrorCount);

  // UI Controls and Styling
  void _set_level_meter_mode(ELevelMeterMode iMode, bool iStoreSetting = true);
  void _update_epg_button() const;
  enum class EMapButtonState { Off, On };
  void _set_map_button(EMapButtonState iMapButtonState) const;
  [[nodiscard]] bool _is_local_pos_valid() const;
  void _adapt_map_viewer_to_play_mode(bool iIsFileMode);
  void _open_map_viewer();
  void _restore_map_viewer_from_config();
  void _close_fib_content_table();
  void _set_clock_text(const QString& iText = QString());
  void _enable_ui_elements_for_safety(bool iEnable) const;
  void _enable_dab_processor_dependent_buttons() const;
  void _adapt_gui_for_device_or_file_play(bool iPlayingDevice) const;
  void _adapt_gui_for_eti_mode(bool iEtiMode);
  void _cleanup_ui() const;
  void _set_mot_progress(i32 iMotStart, i32 iMotEnd) const;

  // Settings and Configuration
  void _write_sid_to_settings(u32 iSId) const;
  void _write_fid_or_Ch_to_settings(const QString& iFIdOrCh) const;
  void _get_local_position_from_config(cf32& oLocalPos) const;
  void _show_or_hide_windows_from_config();

  // Ensemble and Service List
  void _collect_fib_data_and_emit_to_ensemble_list(const SChannelDescriptor& iChannelDesc) const;
  bool _collect_deferred_data_and_emit_to_ensemble_list(const SChannelDescriptor& iChannelDesc, bool iForceSend) const;
  void _inform_ensemble_list(const SIdentInfoEL& iIdentInfoEL, EInfoReason iInfoReason);

  void _update_audio_data_addon(u32 iSId);
  void _set_alt_status_info(StatusInfo& ioStatusInfo, const SFmInfo& iFmInfo, const std::vector<SDabInfo>& iDabInfoVec) const;

  // Utility Functions
  ESoftBitType _get_soft_bit_type() const;
  void _check_on_github_for_update(bool iShowStatus);

  void _initialize_traffic_lights() const;
  void _initialize_signal_slot_connections();
  void _initialize_ensemble_list();
  void _initialize_indicator_buttons();
  void _initialize_ui_elements();
  void _initialize_clock_label() const;
  void _initialize_ensemble_labels() const;
  void _initialize_file_player_bar();
  void _setup_file_player_bar(const QString& iFileName);
  void _enable_file_player_controls(bool iEnable) const;
  void _set_file_paused(bool iPaused);
  void _update_file_fast_mode();
  void _handle_file_end();
  void _show_file_player_bar(bool iShow);
  void _initialize_status_info();
  void _initialize_dynamic_label();
  void _clear_dl_form();
  void _show_dl_form_page() const;
  void _show_dl_message(const QString& iMsg, const QString& iColor = {}) const;
  void _update_dl_form();
  void _show_next_dl_extra();
  void _initialize_audio_output();
  void _initialize_epg_mot_handler();
  void _initialize_tii_manager();
  void _initialize_epg();
  void _start_epg_services();
  void _load_epg_cache();
  void _update_other_ensembles_epg_state();
  void _update_epg_viewer_ensembles(); // loads the cached EPG of the other ensembles into the viewer
  void _freeze_epg_viewer();
  void _unfreeze_epg_viewer();
  void _initialize_version_and_copyright_info();
  void _show_copyright_window();
  void _initialize_and_start_timers();
  void _initialize_device_selector(SChannelDescriptor& ioChannelDesc) const;
  void _set_service_list_src(EServiceListSrc iServiceListSrc, bool iPlayPreset);

protected:
  bool eventFilter(QObject* ipObj, QEvent* ipEvent) override;

public slots:
  // Ensemble and Service Information
  void slot_name_of_ensemble(i32 iEId, const QString& iEnsName, const QString& iEnsNameShort);
  void slot_show_label(const QString& iLabel);
  void slot_show_dl_plus(const SDlPlusInfo& iInfo);
  void slot_change_in_configuration();
  void slot_handle_fib_content_selector(u32 iSId);
  void slot_load_table();

  // Error and Status Display
  void slot_show_frame_errors(i32 iFrameErrors);
  void slot_show_aac_errors(i32 iAacErrors);
  void slot_show_fic_status(i32 iSuccessPercent, f32 iBER) const;
  void slot_show_rs_corrections(i32 iRsError, i32 iCrcError);
  void slot_show_rs_errors(i32 iRsErrors) const;
  void slot_show_iterative_decoding(i32 iNumCodewords, i32 iUncorrBefore, i32 iUncorrAfter) const;
  void slot_show_audio_buffer_filled_state(i32 iPercent, i32 iQualFillState, i32 iCorrDir) const;

  // Signal Quality and Measurements
  void slot_show_correlation(f32 iThreshold, const QVector<i32>& iV);
  void slot_show_spectrum(i32 iAmount) const;
  void slot_show_cir() const;
  void slot_show_iq(i32, f32) const;
  void slot_show_lcd_data(const OfdmDecoder::SLcdData& iQD);
  void slot_show_tii(const std::vector<STiiResult>& iTr);
  void slot_show_clock_error(f32 e) const;
  void slot_set_and_show_freq_corr_rf_Hz(i32 iFreqCorrRF);
  void slot_show_freq_corr_bb_Hz(i32 iFreqCorrBB);

  // Audio
  void slot_set_stereo(bool iStereo);
  void slot_set_stream_selector(i32 iIndex);
  void slot_show_digital_peak_and_rms_level(f32 iLevelPeak, f32 iLevelRms) const;

  // MOT (Multimedia Object Transfer) — thin wrappers delegating to mpEpgMotHandler
  void slot_pad_mot_progress(i32 iPercent) const;
  void slot_handle_mot_object(const QByteArray& iResult, const QString& iObjectName, i32 iContentType, bool iDirElement) const;
  void slot_handle_spi_object(const SMotSpiObject& iObject) const;
  void slot_spi_data_received(Spi::EContentKind iKind);
  void slot_trigger_mot_indicator() const;

  // Data Services
  void slot_send_datagram(i32 iLength);
  void slot_handle_tdc_data(i32 iFrameType, i32 iLength);

  // Time and Announcements
  void slot_fib_time(const IFibDecoder::SUtcTimeSet& fibTimeInfo);
  void slot_announcement_changed();
  void slot_ews_available();

  // Configuration and Settings
  void slot_handle_dc_avoidance_algorithm(bool);
  void slot_handle_dc_and_iq_corr(bool iDcCorr, bool iIqCorr);

  // Network and Updates
  void slot_map_terminate();
  void slot_check_for_update();

protected slots:
  void closeEvent(QCloseEvent* event) override;

private slots:
  // Button Handlers - UI Navigation
  void _slot_handle_epg_button();
  void _slot_handle_content_button();
  void _slot_handle_journaline_button() const;
  void _slot_handle_tech_detail_button();
  void _slot_handle_reset_button();
  void _slot_handle_set_to_defaults_button();
  void _slot_handle_spectrum_button();
  void _slot_handle_cir_button();
  void _slot_handle_open_sls_folder_button() const;
  void _slot_handle_device_widget_button() const;
  void _slot_handle_config_button();
  void _slot_handle_map_button();
  void _slot_handle_ensemble_list_button() const;

  // Button Handlers - Dumping and Recording
  void _slot_handle_eti_button();
  void _slot_handle_source_dump_button();

  // Button Handlers - Service Navigation
  void _slot_handle_next_service_button();
  void _slot_handle_target_service_button();
  void _slot_handle_file_looped();

  // File Player Bar
  void _slot_file_progress(i32 iPerMill, f32 iElapsed_s);
  void _slot_file_slider_pressed();
  void _slot_file_slider_released();
  void _slot_file_slider_moved(i32 iPerMill);
  void _slot_handle_file_play_pause_button();
  void _slot_handle_file_fast_button(bool iChecked);

  // Button Handlers - Audio Control
  void _slot_handle_mute_button();

  // Service and Channel Management
  void _slot_device_selected(const QString&);
  void _slot_device_connected();
  void _slot_service_changed(const QString& iFIdOrCh, const QString& iService, u32 iSId);
  void _slot_file_or_channel_to_play(const SIdentInfoEL& iIdentInfo);
  void _slot_start_stop_scan(bool iIsScanning, EScanType iScanType);
  void _slot_start_deep_scan_collecting();
  void _slot_finish_deep_scan_of_file();
  void _slot_service_list_src_change(int iIdClicked);
  void _slot_handle_dropped_paths(const QStringList& iPaths);
  void _slot_show_current_fid_or_ch_only(bool iShowOnlyCurrentFIdOrCh) const;

  // State Updates and Timers
  void _slot_update_mute_state(bool iMute);
  void _slot_fib_loaded_state(IFibDecoder::EFibLoadingState iFibLoadingState);
  void _slot_update_time_display();
  void _slot_scanning_security_timeout();
  void _slot_no_dip_sync_found();
  void _slot_dip_sync_found();
  void _slot_ensemble_list_retrigger_timeout();

  // UI Styling and Display
  void _slot_set_static_button_style();
  void _slot_toggle_level_meter_mode();
  void _slot_handle_audio_leveling_button();
  void _slot_update_audio_leveling_button(bool iEnabled);
  void _slot_handle_audio_effects_button();
  void _slot_update_audio_effects_button(bool iEnabled);
  void _slot_show_audio_effects_preset_menu(const QPoint& iPos);
  void _slot_handle_coherent_button();
  void _slot_update_coherent_ui() const;

  // Application Control
  void _slot_terminate_process();
  void _slot_check_for_update();

signals:
  void signal_dab_processor_started();
  void signal_fib_data_status(const SScanResultEL&) const;
  void signal_fid_or_ch_selected(const QString& oFIdOrCh, u32 oSId);
  void signal_xpad_data_group_app_type(EXPadDataGroupApp oApp, i16 oXPadAppTy);
};
