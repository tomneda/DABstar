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
#include "ensemble_list_db.h"
#include "band_handler.h"
#include "glob_enums.h"
#include <optional>
#include <QFrame>
#include <QTimer>

class Ui_ensembleList;
class QCheckBox;
class QPushButton;
class QColor;
class EnsembleListDbHandler;

// the data structure must be defined outside the EnsembleList class to pre-declare them in DabRadio.h (no nested declaration possible)
struct SScanResultEL : EnsembleListDB::SDbEntryData
{
  EInfoReason infoReason = EInfoReason::NoNullSymbDet;
  i32 curPacketIdx = 0;
  i32 nrPackets = 0;
};

struct SIdentInfoEL
{
  QString fIdOrCh;
  QString absPath;
  u32 sIdToPlay = 0;
  i32 curPacketIdx = 0;
  i32 nrPackets = 0;
  EScanLevel curScanLevel = EScanLevel::SL0_Init; // the current reach level level
  EScanLevel scanLevelToAchieve = EScanLevel::SL0_Init; // the target reach scan level (if same like curScanLevel, do not rescan new data back, except reReadScanLevel is true)
  bool reReadScanLevel = false;
};

class EnsembleList : public QObject
{
  Q_OBJECT

public:
  EnsembleList(const DabDatabase& iDabDatabase);
  ~EnsembleList() override;

  enum class EListMode { Invalid, PlayFromDevice, PlayFromFiles };
  void set_list_mode(EListMode iListMode);
  EListMode get_list_mode() const { return mListMode; }
  const BandHandler& get_band_handler() { return mBandHandler; }

  bool is_hidden() const { return mFrame.isHidden(); }
  [[nodiscard]] QWidget* get_widget() { return &mFrame; }
  void hide();
  void show();
  void setVisible(bool iVisible) { if (iVisible) show(); else hide(); }
  void init_after_connect();
  void set_show_current_fid_or_ch_only(bool iShowOnly); // like the check box, e.g. from the filter chips of the service list
  void set_device_available(bool iIsAvailable); // only relevant in device mode, the auto scan is possible only with a selected device
  void set_deep_scan_file_progress(i32 iPerMill); // progress within the currently read file
  bool add_paths_and_play_first(const QStringList& iPaths);
  [[nodiscard]] QString get_ensemble_name(const QString& iFIdOrCh) const; // empty if not known
  [[nodiscard]] QString get_file_name(const QString& iFId) const;           // file mode only, empty if not known
  [[nodiscard]] std::optional<bool> has_spi_packet_service(const QString& iFIdOrCh) const; // from the FIB data of the last reception, empty if not known // file mode only, files like "Add a single file and play...", folders like "Add files in path", returns true if a file is played

private:
  static constexpr u32 cBgColorAutoScanInactive = 0x4858C8;
  static constexpr u32 cBgColorDeepScanInactive = 0x3A6EA8;
  static constexpr u32 cBgColorAutoScanActive   = 0xFF4648;
  static constexpr u32 cBgColorBtnResetDataBase = 0xC50F09;

  static constexpr i64 cMinFileSize = 4LL * 1024LL * 1024LL;
  static constexpr i32 cNoteSaveDelayMs = 500;
  static constexpr i32 cNoteMaxLength = 128; // max. number of characters of the user note (the ensemble list shows less, see EnsembleListFilterProxy::cNoteMaxDisplayChars)

  Ui_ensembleList* const ui;
  QFrame mFrame;
  QScopedPointer<EnsembleListDbHandler> mpDbHandler;
  EListMode mListMode = EListMode::Invalid;
  i32 mCountScanOk = 0;
  i32 mCountScanFailed = 0;
  i32 mIndentGlobal = 0;
  i32 mCurrScanIdx = 0;
  i32 mScanPercentLast = -1; // last shown scan progress in the scan button (-1 if not shown yet)
  QVector<SIdentInfoEL> mIdentInfoListForScan;
  std::atomic<bool> mIsScanning = false;
  EScanType mScanType = EScanType::Auto; // type of the running scan
  QString mFIdOrChLast;
  BandHandler mBandHandler;
  EnsembleListDB::SDataFilter mDataFilter{};
  QString mFIdOrChClickOnList; // FId/channel clicked without known SId, waits for the first SId to replay (not empty if active)
  bool mIsDeviceAvailable = false;
  EnsembleListDB::SUserDataKey mUserDataKey; // key of the entry whose note is shown (invalid if none)
  bool mNoteChanged = false; // the note was edited but not stored yet
  QTimer mNoteSaveTimer;

  enum class ELogType { WARN, ERROR2, INFONEUT, INFOACK, INFONACK }; // ERROR is not working on Windows -> renamed to ERROR2
  void _log_to_result_display(ELogType iLogType, const QString& iMessage, i32 iAddIndent = 0) const;
  void _read_pos_and_size();
  void _write_pos_and_size();
  void _setup_ui_regarding_list_mode() const;
  void _setup_ui_regarding_scan_mode(bool iScanMode) const;
  QString _add_file_to_file_scan_list(const QString& iFileName, i64 iMinFileSizeSample, i64 iMinFileSizeEti) const;
  QString _add_files_in_folder(const QString& iPath) const; // recursive, returns the FId of the first valid file
  void _signal_fid_or_ch_from_table_index(i32 iRowIdx, u32 iSId = 0);
  void _add_channel_entries_to_db() const;
  QString _get_fid_or_ch_from_table_index(i32 iRowIdx) const;
  const QString& _list_mode_str(const QString& iTextDeviceMode, const QString& iTextFileMode) const;
  void _set_el_filter_check_states_active() const;
  [[nodiscard]] i32 _get_nr_rows_in_table() const;
  bool _get_ident_info_from_row_idx(SIdentInfoEL& oIdentInfo, i32 iRowIdx);
  void _signal_ident_info(const SIdentInfoEL& iIdentInfo);
  void _update_remove_invalid_files_button_state() const;
  void _update_scan_button_state() const;
  void _start_scan_process(EScanType iScanType);
  bool _fill_scan_list(EScanType iScanType, const QString& iOnlyFIdOrCh = {}); // returns false if there is nothing to scan
  void _stop_scan_process();
  [[nodiscard]] QPushButton* _get_scan_button(EScanType iScanType) const;
  void _set_scan_button_inactive(EScanType iScanType) const;
  void _show_scan_progress_in_button(i32 iPercent);
  void _flush_note();
  static void _setup_filter_chip(QCheckBox* ipCheckBox, const QColor& iCheckedColor, const QColor& iBorderColor);

public slots:
  void slot_select_fid_or_ch(const QString& iFIdOrCh, u32 iSId);   // trigger this will sent signal_file_or_channel_to_play back to DabRadio
  void slot_decoded_data_status(const SScanResultEL& iResult); // this will fill up the database if valid

private slots:
  void _slot_handle_scan_button(EScanType iScanType);
  void _slot_handle_reset_data_base_button();
  void _slot_handle_remove_invalid_entries_button();
  void _slot_handle_path_with_files_to_add_button();
  void _slot_handle_add_files_in_path();
  void _slot_handle_add_single_file();
  void _slot_handle_ensemble_list_filter(int iState = 0);
  void _slot_handle_filter_text_changed(const QString& iText);
  void _slot_handle_show_current_fid_or_ch_only(int iState);
  void _slot_handle_table_click(const QModelIndex& index);
  void _slot_show_table_context_menu(const QPoint& iPos);
  void _slot_handle_target_entry_button() const;
  void _slot_favorite_clicked_in_list(const EnsembleListDB::SUserDataKey& iKey, bool iNewIsFav);
  void _slot_handle_note_changed();
  void _slot_current_entry_changed(const EnsembleListDB::SUserDataKey& iKey);
  void _slot_entry_stats_changed(i32 iNrShown, const EnsembleListDB::SEntryCounts& iCounts);

signals:
  void signal_start_stop_scan(bool oIsScanning, EScanType oScanType);
  void signal_file_or_channel_to_play(const SIdentInfoEL& oIdentInfo); // starts playing (also while scan), provide a file or channel name, called with slot_select_FId_or_Ch or by a click in the table
  void signal_delete_unused_fid_or_ch(QStringList oFIds);
  void signal_entries_deleted(); // the services of deleted entries are deleted automatically, too
  void signal_show_current_fid_or_ch_only(bool oShow);
  void signal_paths_dropped(const QStringList& oPaths); // local files or folders were dragged onto the ensemble list window
};

 // Q_DECLARE_METATYPE(FilePlayer::SScanResult)
