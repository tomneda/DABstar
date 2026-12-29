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

#include "ensemble_list.h"
#include "dabradio.h"
#include "ui_ensemble_list.h"
#include "setting_helper.h"
#include "ensemble_list_db_handler.h"
#include "band_handler.h"
#include "gui_helpers.h"
#include "window_visibility_watcher.h"
#include "file_drop_filter.h"
#include "qt_compat.h"
#include "openfiledialog.h"
#include <QDir>
#include <QDirIterator>
#include <QCryptographicHash>
#include <QFileInfo>
#include <QFile>
#include <QFileDialog>
#include <QMenu>
#include <QMessageBox>
#include <algorithm>
#include <ranges>

constexpr f32 cRefLuminance = 0.40f;


EnsembleList::EnsembleList(const DabDatabase& iDabDatabase)
  : ui(new Ui_ensembleList)
  , mBandHandler("", &Settings::Storage::instance())
{
  ui->setupUi(&mFrame);
  mFrame.setWindowTitle(PRJ_NAME " - " + mFrame.windowTitle());
  mFrame.setWindowFlag(Qt::Tool, true);
  mFrame.hide();

  Settings::EnsembleList::posAndSizeChMode.read_widget_geometry(&mFrame);

  Settings::EnsembleList::ledPathToScan.register_widget_and_update_ui_from_setting(ui->ledPathToScan, QDir::homePath());

  ui->teScanResult->setAcceptRichText(true);

  _setup_ui_regarding_list_mode();

  const QColor fg("white");
  for (const EScanType scanType : { EScanType::Auto, EScanType::Deep })
  {
    _set_scan_button_inactive(scanType);
    // reserve the width of the longest text shown while scanning, so the button does not change its size while the progress counts up
    QPushButton* const pButton = _get_scan_button(scanType);
    const QString text = pButton->text();
    pButton->setText(QSL("Stop scan 100%"));
    pButton->setMinimumWidth(pButton->sizeHint().width());
    pButton->setText(text);
  }
  ui->btnResetDataBase->setStyleSheet(get_bg_style_sheet(cBgColorBtnResetDataBase, fg));
  ui->btnPathToScan->setStyleSheet(get_bg_style_sheet(0x4A7898, fg));
  ui->btnAddFilesInPath->setStyleSheet(get_bg_style_sheet(0x408870, fg));
  ui->btnAddSingleFile->setStyleSheet(get_bg_style_sheet(0x3A7A60, fg));
  _setup_filter_chip(ui->cbShowELNewEntries, QColor(cBgColorNewEntries).lighter(170), QColor(cBgColorNewEntries).lighter(130));
  _setup_filter_chip(ui->cbShowELValidSignals, QColor(cBgColorUnselected).lighter(170), QColor(cBgColorUnselected).lighter(130));
  _setup_filter_chip(ui->cbShowELNoSignals, QColor(cBgColorFailed).lighter(170), QColor(cBgColorFailed).lighter(130));
  _setup_filter_chip(ui->cbShowSLCurChOnly, QColor(0x3d5f8a), QColor(0x3a3f48)); // same colors as the filter chips above the service list

  mpDbHandler.reset(new EnsembleListDbHandler(iDabDatabase, ui->tblEnsembleList));
  connect(mpDbHandler.get(), &EnsembleListDbHandler::signal_entry_stats_changed, this, &EnsembleList::_slot_entry_stats_changed);
  mpDbHandler->set_data_mode(EnsembleListDbHandler::EDataMode::Device);
  mListMode = EListMode::PlayFromDevice;

  mBandHandler.setupChannels(nullptr, BandHandler::EBand::BAND_III);
  const QString skipFileName = Settings::Config::varSkipFile.read().toString();
  mBandHandler.setup_skipList(skipFileName);

  auto* watcher = new WindowVisibilityWatcher(&mFrame, this);
  connect(watcher, &WindowVisibilityWatcher::signal_visibility_changed, [](bool visible) {
    if (!DabRadio::is_terminating())
    {
      Settings::EnsembleList::varUiVisible.write(visible);
    }
  });
  const auto* const pFileDropFilter = new FileDropFilter(&mFrame);
  connect(pFileDropFilter, &FileDropFilter::signal_paths_dropped, this, &EnsembleList::signal_paths_dropped);
  connect(ui->btnResetDataBase, &QPushButton::clicked, this, &EnsembleList::_slot_handle_reset_data_base_button);
  connect(ui->btnRemoveFilesWithoutSignal, &QPushButton::clicked, this, &EnsembleList::_slot_handle_remove_invalid_entries_button);
  connect(ui->btnPathToScan, &QPushButton::clicked, this, &EnsembleList::_slot_handle_path_with_files_to_add_button);
  connect(ui->btnAddFilesInPath, &QPushButton::clicked, this, &EnsembleList::_slot_handle_add_files_in_path);
  connect(ui->btnAddSingleFile, &QPushButton::clicked, this, &EnsembleList::_slot_handle_add_single_file);
  connect(ui->btnScanStart, &QPushButton::clicked, this, [this]() { _slot_handle_scan_button(EScanType::Auto); });
  connect(ui->btnDeepScan, &QPushButton::clicked, this, [this]() { _slot_handle_scan_button(EScanType::Deep); });
  connect(ui->tblEnsembleList, &QTableView::clicked, this, &EnsembleList::_slot_handle_table_click);
  ui->tblEnsembleList->setContextMenuPolicy(Qt::CustomContextMenu);
  connect(ui->tblEnsembleList, &QTableView::customContextMenuRequested, this, &EnsembleList::_slot_show_table_context_menu);
  connect(ui->cbShowSLCurChOnly, &QCheckBox::stateChangedSubst, this, &EnsembleList::_slot_handle_show_current_fid_or_ch_only);
  connect(ui->cbShowELNewEntries, &QCheckBox::stateChangedSubst, this, &EnsembleList::_slot_handle_ensemble_list_filter, Qt::DirectConnection);
  connect(ui->cbShowELValidSignals, &QCheckBox::stateChangedSubst, this, &EnsembleList::_slot_handle_ensemble_list_filter, Qt::DirectConnection);
  connect(ui->cbShowELNoSignals, &QCheckBox::stateChangedSubst, this, &EnsembleList::_slot_handle_ensemble_list_filter, Qt::DirectConnection);
  connect(ui->ledFilterInList, &QLineEdit::textChanged, this, &EnsembleList::_slot_handle_filter_text_changed);
  connect(ui->btnTargetEntry, &QPushButton::clicked, this, &EnsembleList::_slot_handle_target_entry_button);
  connect(ui->ledNote, &QLineEdit::textEdited, this, &EnsembleList::_slot_handle_note_changed); // only user edits (also the clear button), not setText()
  connect(ui->ledNote, &QLineEdit::editingFinished, this, &EnsembleList::_flush_note);
  connect(&mNoteSaveTimer, &QTimer::timeout, this, &EnsembleList::_flush_note);
  connect(mpDbHandler.get(), &EnsembleListDbHandler::signal_current_entry_changed, this, &EnsembleList::_slot_current_entry_changed);
  connect(mpDbHandler.get(), &EnsembleListDbHandler::signal_favorite_clicked, this, &EnsembleList::_slot_favorite_clicked_in_list);

  mNoteSaveTimer.setSingleShot(true);
  mNoteSaveTimer.setInterval(cNoteSaveDelayMs);
  ui->ledNote->setMaxLength(cNoteMaxLength);
  ui->ledNote->setPlaceholderText(QSL("Personal note for the current entry (max. %1 characters)…").arg(cNoteMaxLength));
  // same style as the target button above the service list
  ui->btnTargetEntry->setStyleSheet(QSL("QPushButton { background-color: #2a2e36; border: 1px solid #3a3f48; border-radius: 9px; padding: 1px 8px; min-height: 16px; }"
                                        "QPushButton:hover { border-color: #6c9bd2; }"));
  ui->btnTargetEntry->setFocusPolicy(Qt::NoFocus);
  ui->btnTargetEntry->setIconSize(QSize(14, 14));
  ui->containerUserData->setEnabled(false); // until an entry is selected

  Settings::EnsembleList::cbShowELNoSignals.register_widget_and_update_ui_from_setting(ui->cbShowELNoSignals, 2);
  Settings::EnsembleList::cbShowELNewEntries.register_widget_and_update_ui_from_setting(ui->cbShowELNewEntries, 2);
  Settings::EnsembleList::cbShowELValidSignals.register_widget_and_update_ui_from_setting(ui->cbShowELValidSignals, 2);
  Settings::EnsembleList::spMinFileSizeMB.register_widget_and_update_ui_from_setting(ui->sbMinFileSizeMB, 100);
  Settings::EnsembleList::spMinFileSizeEtiMB.register_widget_and_update_ui_from_setting(ui->sbMinFileSizeEtiMB, 10);

  // the size hint of the spin boxes contains quite some unused space, the minimum size hint fits the text (prefix, max. value, suffix) well
  for (QSpinBox* const pSpinBox : { ui->sbMinFileSizeMB, ui->sbMinFileSizeEtiMB })
  {
    pSpinBox->ensurePolished();
    pSpinBox->setFixedWidth(pSpinBox->minimumSizeHint().width());
  }

  _slot_handle_ensemble_list_filter();
  _slot_handle_filter_text_changed(ui->ledFilterInList->text());

  if (_get_nr_rows_in_table() == 0) // init device database if not existing
  {
    _slot_handle_reset_data_base_button();
  }

  if (Settings::EnsembleList::varUiVisible.read().toBool())
  {
    mFrame.show();
  }
}

EnsembleList::~EnsembleList()
{
  _flush_note();
  mBandHandler.saveSettings();
  mBandHandler.hide();

  _write_pos_and_size();
  delete ui;
}

void EnsembleList::_add_channel_entries_to_db() const
{
  const auto channelList = mBandHandler.get_channel_entry_list();

  for (const auto& entry : channelList)
  {
    if (!entry.skip)
    {
      EnsembleListDB::SDbEntryData ed{};
      ed.key.fIdOrCh = entry.channel;
      mpDbHandler->insert_or_update_entry(ed, EnsembleListDB::EDbDataType::InsertKeyAndS0WsData); // this will overwrite existing entries in the DB
    }
  }

  _log_to_result_display(ELogType::INFOACK, QSL("Added %1 channels to list").arg(_get_nr_rows_in_table()));
}

i32 EnsembleList::_get_nr_rows_in_table() const
{
  return ui->tblEnsembleList->model()->rowCount();
}

void EnsembleList::set_list_mode(const EListMode iListMode)
{
  if (mListMode == iListMode)
  {
    return;
  }

  if (mListMode != EListMode::Invalid)
  {
    _write_pos_and_size(); // save geometry for the outgoing mode before switching
  }

  mListMode = iListMode;
  EnsembleListDbHandler::EDataMode dataMode;

  switch (mListMode)
  {
  case EListMode::PlayFromFiles:  dataMode = EnsembleListDbHandler::EDataMode::Files;  break;
  case EListMode::PlayFromDevice: dataMode = EnsembleListDbHandler::EDataMode::Device; break;
  default: qFatal("Invalid list mode");
  }

  mpDbHandler->set_data_mode(dataMode);

  _read_pos_and_size(); // restore geometry for the incoming mode
  _setup_ui_regarding_list_mode();
}

void EnsembleList::_read_pos_and_size()
{
  switch (mListMode)
  {
  case EListMode::PlayFromFiles:   Settings::EnsembleList::posAndSizeFMode.read_widget_geometry(&mFrame);   break;
  case EListMode::PlayFromDevice:  Settings::EnsembleList::posAndSizeChMode.read_widget_geometry(&mFrame);  break;
  default: break;
  }
}

void EnsembleList::_write_pos_and_size()
{
  switch (mListMode)
  {
  case EListMode::PlayFromFiles:   Settings::EnsembleList::posAndSizeFMode.write_widget_geometry(&mFrame);   break;
  case EListMode::PlayFromDevice:  Settings::EnsembleList::posAndSizeChMode.write_widget_geometry(&mFrame);  break;
  default: break;
  }
}

void EnsembleList::hide()
{
  mFrame.hide();
  if (!DabRadio::is_terminating())
  {
    Settings::EnsembleList::varUiVisible.write(false);
  }
}

void EnsembleList::show()
{
  mFrame.show();
  if (!DabRadio::is_terminating())
  {
    Settings::EnsembleList::varUiVisible.write(true);
  }
}

void EnsembleList::init_after_connect()
{
  emit signal_show_current_fid_or_ch_only(ui->cbShowSLCurChOnly->isChecked());
}

void EnsembleList::set_show_current_fid_or_ch_only(const bool iShowOnly)
{
  ui->cbShowSLCurChOnly->setChecked(iShowOnly); // stores the setting and emits signal_show_current_fid_or_ch_only() via the check box handler
}

void EnsembleList::set_device_available(const bool iIsAvailable)
{
  if (mIsDeviceAvailable == iIsAvailable)
  {
    return;
  }

  mIsDeviceAvailable = iIsAvailable;
  _update_scan_button_state();
}

void EnsembleList::_update_scan_button_state() const
{
  // in file mode each file is its own source, so the scan is always possible there
  const bool isScanPossible = mIsScanning || mListMode == EListMode::PlayFromFiles || mIsDeviceAvailable;
  // while a scan is running only its own button is usable (to stop it)
  ui->btnScanStart->setEnabled(isScanPossible && (!mIsScanning || mScanType == EScanType::Auto));
  ui->btnDeepScan->setEnabled(isScanPossible && (!mIsScanning || mScanType == EScanType::Deep));

  if (!isScanPossible)
  {
    _log_to_result_display(ELogType::WARN, "Select an SDR device in the main window first to start an auto scan");
  }
}

void EnsembleList::_log_to_result_display(const ELogType iLogType, const QString& iMessage, const i32 iAddIndent /*= 0*/) const
{
  QString indentStr;

  for (i32 i = 0; i < iAddIndent + mIndentGlobal; i++)
  {
    indentStr += "&nbsp;&nbsp;&nbsp;&nbsp;";
  }

  QString color;
  QString preMsg;

  switch (iLogType)
  {
  case ELogType::WARN:
    color = "orange";
    preMsg = "WARNING: ";
    break;
  case ELogType::ERROR2:
    color = "lightcoral";
    preMsg = "ERROR: ";
    break;
  case ELogType::INFONEUT:
    color = "lightyellow";
    preMsg = "";
    break;
  case ELogType::INFOACK:
    color = "lightblue";
    preMsg = "";
    break;
  case ELogType::INFONACK:
    color = "lightcoral";
    preMsg = "";
    break;
  }

  ui->teScanResult->append(QSL("<span style='color:%1;'>%2%3%4</span>").arg(color).arg(indentStr).arg(preMsg).arg(iMessage.toHtmlEscaped()));
  ui->teScanResult->moveCursor(QTextCursor::End);
}

void EnsembleList::_setup_ui_regarding_list_mode() const
{
  const bool isFileMode = (mListMode == EListMode::PlayFromFiles);
  ui->containerFilePath->setVisible(isFileMode);
  ui->btnRemoveFilesWithoutSignal->setVisible(isFileMode);
  ui->btnDeepScan->setVisible(isFileMode);
  ui->teScanResult->clear();
  _update_remove_invalid_files_button_state();
  _update_scan_button_state();

  if (isFileMode)
  {
    ui->cbShowSLCurChOnly->setCheckState(Settings::EnsembleList::varShowSLCurChOnlyFMode.read().toBool() ? Qt::CheckState::Checked : Qt::CheckState::Unchecked);
  }
  else
  {
    ui->cbShowSLCurChOnly->setCheckState(Settings::EnsembleList::varShowSLCurChOnlyChMode.read().toBool() ? Qt::CheckState::Checked : Qt::CheckState::Unchecked);
  }
}

void EnsembleList::_setup_ui_regarding_scan_mode(bool iScanMode) const
{
  // iScanMode is also true with a single click on the ensemble list until the scan is finished
  ui->containerFilePath->setEnabled(!iScanMode);
  ui->containerUserData->setEnabled(!iScanMode && mUserDataKey.is_valid());
  ui->btnResetDataBase->setEnabled(!iScanMode);
  ui->tblEnsembleList->setEnabled(!iScanMode);
}

QString EnsembleList::_add_file_to_file_scan_list(const QString& iFileName, const i64 iMinFileSizeSample, const i64 iMinFileSizeEti) const
{
  ui->cbShowELNewEntries->setCheckState(Qt::CheckState::Checked);

  const QFileInfo fileInfo(iFileName);
  const i64 fileSize = fileInfo.size();

  // The file size should be at least 4 MB. ETI files have a much lower data rate than sample files, so they have their own minimum file size.
  // The file type is only checked if the size is between both limits.
  bool isTooSmall = (fileSize < std::min(iMinFileSizeSample, iMinFileSizeEti));

  if (!isTooSmall && fileSize < std::max(iMinFileSizeSample, iMinFileSizeEti))
  {
    const bool isEti = (OpenFileDialog::get_file_type(iFileName) == OpenFileDialog::EFileType::ETI_NI);
    isTooSmall = (fileSize < (isEti ? iMinFileSizeEti : iMinFileSizeSample));
  }

  if (isTooSmall || fileSize < cMinFileSize)
  {
    _log_to_result_display(ELogType::WARN, "File " + fileInfo.fileName() + " skipped as too small with " + QString::number(fileSize / (1024.0 * 1024.0), 'f', 3) + " MB");
    return {};
  }

  QFile file(iFileName);

  if (file.open(QIODevice::ReadOnly))
  {
    file.seek(3LL * 1024LL * 1024LL); // the file size should be at least 4 MB, create the hash from this place to get more sure about the uniqueness of the sample data
    const QByteArray buffer = file.read(64LL * 1024LL);
    const QByteArray sha1 = QCryptographicHash::hash(buffer, QCryptographicHash::Sha1);
    const QString fId = sha1.left(4).toHex();

    // check if the hash already exists
    if (!mpDbHandler->is_entry_existing(fId))
    {
      EnsembleListDB::SDbEntryData ed{};
      ed.key.fIdOrCh = fId;
      ed.S0Ws.fileName = fileInfo.fileName();
      ed.S0Ws.filePath = fileInfo.path();
      ed.S0Ws.fileLengthMB = (i32)(std::round((double)fileInfo.size() / (1024.0 * 1024.0)));

      mpDbHandler->insert_or_update_entry(ed, EnsembleListDB::EDbDataType::InsertKeyAndS0WsData);

      _log_to_result_display(ELogType::INFOACK, QSL("File '%1' added to list").arg(fileInfo.fileName()));
    }
    else
    {
      _log_to_result_display(ELogType::INFONACK, QSL("File '%1' skipped as already in list").arg(fileInfo.fileName()));
    }
    file.close();
    return fId;
  }
  else
  {
    _log_to_result_display(ELogType::ERROR2, QSL("Could not open file '%1'").arg(fileInfo.fileName()));
  }

  return {};
}

void EnsembleList::slot_select_fid_or_ch(const QString& iFIdOrCh, const u32 iSId)
{
  i32 rowIdx = mpDbHandler->set_selector(iFIdOrCh); // mark the current processed line

  auto consider_filter = [&](QCheckBox* const ipCb)
  {
    if (rowIdx < 0 && !ipCb->isChecked())
    {
      ipCb->setCheckState(Qt::CheckState::Checked); // this calls immediately the filter update
      rowIdx = mpDbHandler->set_selector(iFIdOrCh); // mark the current processed line
      if (rowIdx < 0) ipCb->setCheckState(Qt::CheckState::Unchecked); // still not found? Reset Filter. This calls immediately the filter update
    }
  };

  auto consider_filters = [&]()
  {
    // If rowIdx is < 0 then maybe the current filter inhibits showing this row, so open the filter step by step
    consider_filter(ui->cbShowELValidSignals);
    consider_filter(ui->cbShowELNewEntries);
    consider_filter(ui->cbShowELNoSignals);
  };

  consider_filters();

  // still not found? Maybe the filter text inhibits showing this row, so clear it and retry
  if (rowIdx < 0 && !ui->ledFilterInList->text().isEmpty())
  {
    ui->ledFilterInList->clear(); // this calls immediately the filter text update
    rowIdx = mpDbHandler->set_selector(iFIdOrCh);
    consider_filters();
  }

  if (rowIdx >= 0)
  {
    _signal_fid_or_ch_from_table_index(rowIdx, iSId);
  }
  else
  {
    _log_to_result_display(ELogType::ERROR2, QSL("'%1' not found in ensemble list").arg(iFIdOrCh));
  }
}

void EnsembleList::slot_decoded_data_status(const SScanResultEL& iResult)
{
  assert(mListMode != EListMode::Invalid);

  if (mIsScanning && mScanType == EScanType::Auto)
  {
    assert(iResult.nrPackets > 0);
    assert(iResult.curPacketIdx < iResult.nrPackets);
    _show_scan_progress_in_button((iResult.curPacketIdx + 1) * 100 / iResult.nrPackets);
  }

  const EnsembleListDB::SDbEntryData& ed = static_cast<const EnsembleListDB::SDbEntryData&>(iResult);

  switch (iResult.infoReason)
  {
  case EInfoReason::InvalidFileOrDevice:
    if (mListMode == EListMode::PlayFromFiles)
    {
      _log_to_result_display(ELogType::INFONACK,  "Invalid file: " + iResult.S0Ws.fileName + "  (in path: " + iResult.S0Ws.filePath + ")", 1);
      mpDbHandler->insert_or_update_entry(ed, EnsembleListDB::EDbDataType::UpdateSL1Failed);
      mCountScanFailed++;
    }
    else if (mIsScanning)
    {
      _stop_scan_process();
      _set_el_filter_check_states_active(); // nothing was scanned, so keep all (also the not scanned) entries visible
      _log_to_result_display(ELogType::ERROR2, "The scan was premature finished as there is no device selected yet");
      return;
    }

    break;

  case EInfoReason::NewFib:
    _log_to_result_display(ELogType::INFOACK, _list_mode_str("Valid signal detected from channel " + iResult.key.fIdOrCh,
                                                             "Valid signal detected from file: " + iResult.S0Ws.fileName), 1);
    mpDbHandler->insert_or_update_entry(ed, EnsembleListDB::EDbDataType::UpdateSL2FibData);
    if (mIsScanning)
    {
      qDebug() << "Scanning is active, waiting for deferred data";
      return; // we wait for state EInfoReason::DeferredData
    }
    // mCountScanOk++;
    break;

  case EInfoReason::DeferredData:
  {
    _log_to_result_display(ELogType::INFOACK, _list_mode_str("Get extended info from channel " + iResult.key.fIdOrCh,
                                                             "Get extended info from file: " + iResult.S0Ws.fileName), 1);
    mpDbHandler->insert_or_update_entry(ed, EnsembleListDB::EDbDataType::UpdateSL3MedRunData);
    if (mIsScanning && mScanType == EScanType::Deep)
    {
      return; // we wait for state EInfoReason::DeepScanData
    }
    mCountScanOk++;
    break;
  }

  case EInfoReason::DeepScanData:
    _log_to_result_display(ELogType::INFOACK, QSL("File completely read: %1 slides, %2 logos, %3 EPG programmes")
                                              .arg(iResult.S4DeepScan.numSlides).arg(iResult.S4DeepScan.numLogos).arg(iResult.S4DeepScan.numProgrammes), 1);
    mpDbHandler->insert_or_update_entry(ed, EnsembleListDB::EDbDataType::UpdateSL4DeepScanData);
    mCountScanOk++;
    break;

  case EInfoReason::NewSId:
    _log_to_result_display(ELogType::INFOACK, "New SId selected: " + iResult.S0Ws.sIdPlayed, 1);
    if (iResult.S0Ws.get_sid_played() > 0)
    {
      mpDbHandler->insert_or_update_entry(ed, EnsembleListDB::EDbDataType::UpdateLastPlayedSId);
    }
    break;

  case EInfoReason::NoNullSymbDet:
  case EInfoReason::WeakSignalDet:
    if (iResult.key.fIdOrCh != mFIdOrChLast) // avoid showing message several times
    {
      mFIdOrChLast = iResult.key.fIdOrCh;
      const QString resStr = (iResult.infoReason == EInfoReason::NoNullSymbDet ? "No signal detected" : "A weak signal detected but not able to decode");
      _log_to_result_display(ELogType::INFONACK, resStr + _list_mode_str(" from channel " + iResult.key.fIdOrCh, " from file " + iResult.S0Ws.fileName), 1);
    }
    mpDbHandler->insert_or_update_entry(ed, EnsembleListDB::EDbDataType::UpdateSL1Failed);
    mCountScanFailed++;
    break;
  }

  if (mIsScanning)
  {
    const i32 rowCount = mIdentInfoListForScan.size();
    mCurrScanIdx++;

    if (mCurrScanIdx < rowCount)
    {
      if (mScanType == EScanType::Deep)
      {
        set_deep_scan_file_progress(0);
      }
      _signal_ident_info(mIdentInfoListForScan[mCurrScanIdx]);
    }
    else
    {
      _stop_scan_process();
    }
  }
  else
  {
    if (!mFIdOrChClickOnList.isEmpty() && mFIdOrChClickOnList == ed.key.fIdOrCh && ed.S0Ws.get_sid_played() > 0)
    {
      qDebug() << "Call slot_select_fid_or_ch() again with SId" << ed.S0Ws.sIdPlayed;
      // use the FId/channel (not a row index) as the table may have been refilled/resorted meanwhile (e.g. by adding files)
      slot_select_fid_or_ch(mFIdOrChClickOnList, ed.S0Ws.get_sid_played());
    }
    _setup_ui_regarding_scan_mode(false);
  }
}

void EnsembleList::_stop_scan_process()
{
  // set filter to a reasonable state after scan
  ui->cbShowELValidSignals->setCheckState(Qt::CheckState::Checked);
  if (mScanType == EScanType::Auto) // a stopped deep scan is usually continued later, so keep the not scanned files visible
  {
    ui->cbShowELNoSignals->setCheckState(Qt::CheckState::Unchecked);
    ui->cbShowELNewEntries->setCheckState(Qt::CheckState::Unchecked);
  }

  mIndentGlobal = 0;
  mIsScanning = false;
  mScanPercentLast = -1;
  _set_scan_button_inactive(mScanType);
  _update_scan_button_state();
  ui->cbShowELNoSignals->setEnabled(true);
  mIdentInfoListForScan.clear();

  _setup_ui_regarding_scan_mode(false);

  _log_to_result_display(ELogType::INFONEUT, QSL("Scan stopped: %1 valid ensemble of %2 searched %3 found")
                                             .arg(mCountScanOk).arg(mCountScanOk + mCountScanFailed)
                                             .arg(_list_mode_str("channels", "files")));

  mpDbHandler->set_sorting_to_FId_or_Ch(true); // restore storting to point before scan

  emit signal_start_stop_scan(false, mScanType);
}

QPushButton* EnsembleList::_get_scan_button(const EScanType iScanType) const
{
  return (iScanType == EScanType::Deep ? ui->btnDeepScan : ui->btnScanStart);
}

void EnsembleList::_set_scan_button_inactive(const EScanType iScanType) const
{
  const bool isDeepScan = (iScanType == EScanType::Deep);
  _get_scan_button(iScanType)->setText(isDeepScan ? QSL("Deep scan") : QSL("Auto scan"));
  _get_scan_button(iScanType)->setStyleSheet(get_bg_style_sheet(isDeepScan ? cBgColorDeepScanInactive : cBgColorAutoScanInactive, Qt::white));
}

// A file can need some minutes, so the progress within the file is considered, too
void EnsembleList::set_deep_scan_file_progress(const i32 iPerMill)
{
  if (mIsScanning && mScanType == EScanType::Deep && !mIdentInfoListForScan.isEmpty())
  {
    _show_scan_progress_in_button((mCurrScanIdx * 1000 + iPerMill) / (10 * (i32)mIdentInfoListForScan.size()));
  }
}

void EnsembleList::_show_scan_progress_in_button(const i32 iPercent)
{
  if (iPercent == mScanPercentLast)
  {
    return; // avoid needless style sheet updates
  }

  mScanPercentLast = iPercent;
  QPushButton* const pButton = _get_scan_button(mScanType);
  pButton->setText(QSL("Stop scan %1%").arg(iPercent));
  pButton->setStyleSheet(get_progress_bg_style_sheet(cBgColorAutoScanActive, (f32)iPercent / 100.0f, Qt::white));
}

void EnsembleList::_slot_handle_scan_button(const EScanType iScanType)
{
  mIndentGlobal = 0;

  if (mIsScanning)
  {
    _stop_scan_process();
    return;
  }

  if (_fill_scan_list(iScanType))
  {
    _start_scan_process(iScanType);
  }
}

// As the ensemble list will change while scan, it is necessary to make a copy of the entries which should be scanned.
// With iOnlyFIdOrCh only this entry is scanned, also if this was already done before.
bool EnsembleList::_fill_scan_list(const EScanType iScanType, const QString& iOnlyFIdOrCh)
{
  const i32 nrRows = _get_nr_rows_in_table();

  mIdentInfoListForScan.clear();

  if (nrRows == 0)
  {
    _log_to_result_display(ELogType::WARN, "No entries in the list");
    return false;
  }

  // files which were already completely read are skipped
  const auto is_done = [this](const i32 iRowIdx)
  {
    return mpDbHandler->get_entry(_get_fid_or_ch_from_table_index(iRowIdx)).S0Ws.scanLevel >= (i32)EScanLevel::SL4_DeepScan;
  };

  const auto is_wanted = [this, &iOnlyFIdOrCh](const i32 iRowIdx)
  {
    return iOnlyFIdOrCh.isEmpty() || _get_fid_or_ch_from_table_index(iRowIdx) == iOnlyFIdOrCh;
  };

  if (std::ranges::none_of(std::views::iota(0, nrRows), is_wanted))
  {
    return false; // the entry is not in the list anymore
  }

  bool skipDone = (iScanType == EScanType::Deep && iOnlyFIdOrCh.isEmpty());

  if (skipDone && std::ranges::all_of(std::views::iota(0, nrRows), is_done))
  {
    const QString question = QSL("A deep scan was already done for all %1 files shown in the list.\n\nScan them again?").arg(nrRows);

    if (QMessageBox::question(&mFrame, PRJ_NAME, question, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
    {
      return false;
    }
    skipDone = false;
  }

  mpDbHandler->set_selector(""); // deselect current marked row
  mpDbHandler->set_sorting_to_FId_or_Ch(false); // needed as DB content may change while scan, so sorting could be changed while scan

  mIdentInfoListForScan.reserve(nrRows);

  for (i32 rowIdx = 0; rowIdx < nrRows; rowIdx++)
  {
    if (SIdentInfoEL ii;
        is_wanted(rowIdx) && !(skipDone && is_done(rowIdx)) && _get_ident_info_from_row_idx(ii, rowIdx))
    {
      mIdentInfoListForScan.push_back(ii);
    }
  }

  for (i32 idx = 0; idx < (i32)mIdentInfoListForScan.size(); ++idx)
  {
    mIdentInfoListForScan[idx].curPacketIdx = idx;
    mIdentInfoListForScan[idx].nrPackets = (i32)mIdentInfoListForScan.size();
  }

  return true;
}

void EnsembleList::_start_scan_process(const EScanType iScanType)
{
  mScanType = iScanType;
  mIsScanning = true;

  _setup_ui_regarding_scan_mode(true);
  _update_scan_button_state();
  mScanPercentLast = -1;
  _show_scan_progress_in_button(0);

  assert(mListMode != EListMode::Invalid);

  ui->teScanResult->clear();

  mCurrScanIdx = 0;
  mCountScanOk = 0;
  mCountScanFailed = 0;

  emit signal_start_stop_scan(true, iScanType);

  _log_to_result_display(ELogType::INFONEUT, _list_mode_str("Start scanning device channels ...", QString(iScanType == EScanType::Deep ? "Start deep scan of files ..." : "Start scanning files ...")) + " (this may take a while, please wait ...)");

  if (iScanType == EScanType::Deep && !Settings::Config::cbSaveSlides.read().toBool())
  {
    _log_to_result_display(ELogType::WARN, "The slides are only counted, as saving slides is switched off in the configuration");
  }

  mIndentGlobal++;

  _signal_ident_info(mIdentInfoListForScan[0]);
}

void EnsembleList::_set_el_filter_check_states_active() const
{
  ui->cbShowELNoSignals->setCheckState(Qt::CheckState::Checked);
  ui->cbShowELValidSignals->setCheckState(Qt::CheckState::Checked);
  ui->cbShowELNewEntries->setCheckState(Qt::CheckState::Checked);
}

void EnsembleList::_slot_handle_reset_data_base_button()
{
  _set_el_filter_check_states_active();
  mpDbHandler->delete_table();
  mpDbHandler->create_new_table();
  emit signal_delete_unused_fid_or_ch(QStringList()); // clear all entries in the service list, too
  emit signal_entries_deleted();
  _log_to_result_display(ELogType::INFONEUT, "Database cleared");

  if (mListMode == EListMode::PlayFromDevice)
  {
    _add_channel_entries_to_db();
  }
}

void EnsembleList::_slot_handle_remove_invalid_entries_button()
{
  (void)mpDbHandler->delete_invalid_entries();
  emit signal_entries_deleted();
}

void EnsembleList::_slot_handle_path_with_files_to_add_button()
{
  const QString currentPath = ui->ledPathToScan->text();
  const bool useNativeFileDialog = Settings::Config::cbUseNativeFileDialog.read().toBool();
  const QString selectedPath = QFileDialog::getExistingDirectory(&mFrame, "Select Directory to add", currentPath,
                                                                 QFileDialog::ShowDirsOnly | (useNativeFileDialog ? QFileDialog::Options() : QFileDialog::DontUseNativeDialog));

  if (!selectedPath.isEmpty())
  {
    ui->ledPathToScan->setText(selectedPath);
  }
}

void EnsembleList::_slot_handle_add_files_in_path()
{
  (void)_add_files_in_folder(ui->ledPathToScan->text());
}

QString EnsembleList::_add_files_in_folder(const QString& iPath) const
{
  // check if iPath exists
  const QFileInfo fileInfo(iPath);
  if (!fileInfo.exists() || !fileInfo.isDir())
  {
    _log_to_result_display(ELogType::ERROR2, QSL("Path '%1' does not exist or is not a directory").arg(iPath));
    return {};
  }

  QDirIterator it(iPath, QDir::Files, QDirIterator::Subdirectories);

  const i64 minFileSizeSample = std::max((i64)ui->sbMinFileSizeMB->value() * 1024 * 1024, cMinFileSize);
  const i64 minFileSizeEti = std::max((i64)ui->sbMinFileSizeEtiMB->value() * 1024 * 1024, cMinFileSize);
  i32 fileCount = 0;
  QString firstFId;

  _log_to_result_display(ELogType::INFOACK, QSL("Adding files of '%1' to list (may take a while) ...").arg(QDir::toNativeSeparators(iPath)));

  while (it.hasNext())
  {
    const QString filePath = it.next();
    const QString fId = _add_file_to_file_scan_list(filePath, minFileSizeSample, minFileSizeEti);
    if (firstFId.isEmpty())
    {
      firstFId = fId;
    }
    constexpr i32 cMaxFileCount = 10000; // plausibility check to not throttle the system
    if (fileCount++ > cMaxFileCount)
    {
      _log_to_result_display(ELogType::ERROR2, QSL("File folder contains more than %1 files. Is the correct base directory chosen?").arg(cMaxFileCount));
      return firstFId;
    }
  }
  _log_to_result_display(ELogType::INFOACK, QSL("Added %1 files to list").arg(fileCount));
  return firstFId;
}

void EnsembleList::_slot_handle_add_single_file()
{
  const QString currentPath = ui->ledPathToScan->text();
  const bool useNativeFileDialog = Settings::Config::cbUseNativeFileDialog.read().toBool();
  const QString selectedFileName = QFileDialog::getOpenFileName(&mFrame, "Select file to add", currentPath, "", nullptr,
                                                                (useNativeFileDialog ? QFileDialog::Options() : QFileDialog::DontUseNativeDialog));

  if (!selectedFileName.isEmpty())
  {
    (void)add_paths_and_play_first({ selectedFileName });
  }
}

bool EnsembleList::add_paths_and_play_first(const QStringList& iPaths)
{
  assert(mListMode == EListMode::PlayFromFiles);

  if (mIsScanning)
  {
    _log_to_result_display(ELogType::WARN, QSL("Files cannot be added while scanning"));
    return false;
  }

  QString fidToPlay;

  for (const QString& path : iPaths)
  {
    const QString fid = (QFileInfo(path).isDir() ? _add_files_in_folder(path) : _add_file_to_file_scan_list(path, cMinFileSize, cMinFileSize));

    if (fidToPlay.isEmpty())
    {
      fidToPlay = fid;
    }
  }

  if (fidToPlay.isEmpty())
  {
    return false;
  }

  // start the first valid file immediately
  ui->cbShowSLCurChOnly->setChecked(true);
  slot_select_fid_or_ch(fidToPlay, 0); // opens the filter if the new ("Not scanned") entry is hidden
  return true;
}

void EnsembleList::_update_remove_invalid_files_button_state() const
{
  if (mListMode == EListMode::PlayFromFiles)
  {
    if (ui->cbShowELNoSignals->isChecked())
    {
      ui->btnRemoveFilesWithoutSignal->setEnabled(true);
      ui->btnRemoveFilesWithoutSignal->setStyleSheet(get_bg_style_sheet(cBgColorFailed, "white", cRefLuminance));
    }
    else
    {
      ui->btnRemoveFilesWithoutSignal->setEnabled(false);
      ui->btnRemoveFilesWithoutSignal->setStyleSheet(get_bg_style_sheet(cBgColorFailed, "white", cRefLuminance));
    }
  }
}

void EnsembleList::_slot_handle_ensemble_list_filter(const int /*iState*/)
{
  // To work correctly, this slot must be called directly from the UI thread
  assert(QThread::currentThread() == thread());
  
  mDataFilter.showNoSignalEntries = ui->cbShowELNoSignals->isChecked();
  mDataFilter.showScannedEntries = ui->cbShowELValidSignals->isChecked();
  mDataFilter.showNotScannedEntries = ui->cbShowELNewEntries->isChecked();
  // qDebug() << "Filter changed: NoSignal=" << mDataFilter.showNoSignalEntries << ", Scanned=" << mDataFilter.showScannedEntries << ", NotScanned=" << mDataFilter.showNotScannedEntries;

  mpDbHandler->set_data_filter(mDataFilter);

  _update_remove_invalid_files_button_state();
}

void EnsembleList::_slot_handle_filter_text_changed(const QString& iText)
{
  mpDbHandler->set_filter_text(iText);
}

void EnsembleList::_slot_handle_show_current_fid_or_ch_only(const int iState)
{
  if (mListMode == EListMode::PlayFromFiles)
  {
    Settings::EnsembleList::varShowSLCurChOnlyFMode.write(ui->cbShowSLCurChOnly->isChecked());
  }
  else
  {
    Settings::EnsembleList::varShowSLCurChOnlyChMode.write(ui->cbShowSLCurChOnly->isChecked());
  }

  emit signal_show_current_fid_or_ch_only(iState == Qt::CheckState::Checked);
}

bool EnsembleList::_get_ident_info_from_row_idx(SIdentInfoEL& oIdentInfo, const i32 iRowIdx)
{
  oIdentInfo.curPacketIdx = iRowIdx;
  oIdentInfo.nrPackets = _get_nr_rows_in_table();
  oIdentInfo.fIdOrCh = _get_fid_or_ch_from_table_index(iRowIdx);

  if (oIdentInfo.nrPackets == 0)
  {
    assert(mListMode == EListMode::PlayFromFiles);
    _log_to_result_display(ELogType::WARN, QSL("No entries in the list, please add one or more files to the list"));
    if (mIsScanning) _stop_scan_process();
    return false;
  }

  const EnsembleListDB::SDbEntryData dbEntry = mpDbHandler->get_entry(oIdentInfo.fIdOrCh);
  oIdentInfo.sIdToPlay = dbEntry.S0Ws.get_sid_played();
  oIdentInfo.curScanLevel = static_cast<EScanLevel>(dbEntry.S0Ws.scanLevel);
  oIdentInfo.scanLevelToAchieve = EScanLevel::SL2_FibData; // TODO:
  oIdentInfo.reReadScanLevel = true; // refresh the entry with each playing, a higher scan level is kept in the database
  oIdentInfo.absPath = dbEntry.S0Ws.get_path(); // only useful in file list mode
  return true;
}

void EnsembleList::_signal_ident_info(const SIdentInfoEL& iIdentInfo)
{
  const QString entryOfStr = (mIsScanning ? QSL(" (%1 of %2)").arg(iIdentInfo.curPacketIdx+1).arg(iIdentInfo.nrPackets) : QString());
  const QString scanOrPlayStr = QString(mIsScanning ? "Scanning " : "Playing ");

  _log_to_result_display(ELogType::INFONEUT, scanOrPlayStr + _list_mode_str(QSL("channel: %1").arg(iIdentInfo.fIdOrCh),
                                                                            QSL("file: %1").arg(iIdentInfo.absPath)) + entryOfStr);

  emit signal_file_or_channel_to_play(iIdentInfo);
}

void EnsembleList::_signal_fid_or_ch_from_table_index(const i32 iRowIdx, const u32 iSId /*= 0*/)
{
  SIdentInfoEL ii;
  if (!_get_ident_info_from_row_idx(ii, iRowIdx))
  {
    return;
  }

  if (iSId > 0)
  {
    ii.sIdToPlay = iSId;
  }

  mFIdOrChClickOnList = (ii.sIdToPlay == 0 && !mIsScanning ? ii.fIdOrCh : QString()); // triggers a reload with the first SId

  _signal_ident_info(ii);
}

QString EnsembleList::_get_fid_or_ch_from_table_index(const i32 iRowIdx) const
{
  const QAbstractItemModel* pModel = ui->tblEnsembleList->model();
  return pModel->data(pModel->index(iRowIdx, (mListMode == EListMode::PlayFromFiles ? EnsembleListDB::CI_FId : EnsembleListDB::CI_CH))).toString();
}

const QString& EnsembleList::_list_mode_str(const QString& iTextDeviceMode, const QString& iTextFileMode) const
{
  return (mListMode == EListMode::PlayFromFiles ? iTextFileMode : iTextDeviceMode);
}

void EnsembleList::_slot_handle_table_click(const QModelIndex& index)
{
  // a click onto the star only toggles the favorite state (see _slot_favorite_clicked_in_list())
  if (!index.isValid() || index.column() == EnsembleListDB::CI_Fav)
  {
    return;
  }

  mIndentGlobal = 0;
  mFIdOrChLast.clear();

  _setup_ui_regarding_scan_mode(true);

  QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);

  _signal_fid_or_ch_from_table_index(index.row());
}

void EnsembleList::_slot_show_table_context_menu(const QPoint& iPos)
{
  const QModelIndex index = ui->tblEnsembleList->indexAt(iPos);

  if (!index.isValid() || mIsScanning || mListMode != EListMode::PlayFromFiles)
  {
    return;
  }

  const QString fId = _get_fid_or_ch_from_table_index(index.row()); // the rows could change while the menu is open

  QMenu menu(&mFrame);
  const QAction* const pActDeepScan = menu.addAction("Deep scan this file");

  if (menu.exec(ui->tblEnsembleList->viewport()->mapToGlobal(iPos)) != pActDeepScan || mIsScanning || mListMode != EListMode::PlayFromFiles)
  {
    return;
  }

  mIndentGlobal = 0;

  if (_fill_scan_list(EScanType::Deep, fId))
  {
    _start_scan_process(EScanType::Deep);
  }
}

void EnsembleList::_flush_note()
{
  mNoteSaveTimer.stop();

  if (!mNoteChanged)
  {
    return;
  }

  mNoteChanged = false;
  mpDbHandler->set_note(mUserDataKey, ui->ledNote->text()); // store always to the entry the note was edited for
}

void EnsembleList::_slot_handle_note_changed()
{
  mNoteChanged = true;
  mNoteSaveTimer.start(); // restarts the timer, so the note is stored after typing stops
}

void EnsembleList::_slot_handle_target_entry_button() const
{
  mpDbHandler->jump_entries(0); // scroll the current entry to the center of the list
}

void EnsembleList::_slot_favorite_clicked_in_list(const EnsembleListDB::SUserDataKey& iKey, const bool iNewIsFav)
{
  if (mIsScanning) // like the note, which is disabled while scanning
  {
    return;
  }

  _flush_note();
  mpDbHandler->set_favorite(iKey, iNewIsFav, true);
}

void EnsembleList::_slot_current_entry_changed(const EnsembleListDB::SUserDataKey& iKey)
{
  _flush_note(); // store a pending note to the previous entry (or previous ensemble on this channel)

  mUserDataKey = iKey;
  const EnsembleListDB::SUserData userData = mpDbHandler->get_user_data(iKey); // empty if the key is invalid

  ui->ledNote->setText(userData.note); // no QSignalBlocker here, it would suppress the update of the clear button visibility
  ui->ledNote->setCursorPosition(0);

  ui->containerUserData->setEnabled(!mIsScanning && iKey.is_valid());
}

void EnsembleList::_slot_entry_stats_changed(const i32 iNrShown, const EnsembleListDB::SEntryCounts& iCounts)
{
  ui->lblEntryStats->setText(QSL("Shown: %1 / %2").arg(iNrShown).arg(iCounts.total));
  // the filter chips show the number of entries they would filter (regardless of the other filters and the filter text)
  ui->cbShowELNewEntries->setText(QSL("New %1").arg(iCounts.notScanned));
  ui->cbShowELValidSignals->setText(QSL("Valid %1").arg(iCounts.valid));
  ui->cbShowELNoSignals->setText(QSL("No signal %1").arg(iCounts.noSignal));
}

// The filters are check boxes (stored in the settings) styled like the filter chips above the service list.
// The ensemble list filter chips use the (brightened) background color of the rows they show when checked, the border hints this color also in the unchecked state.
void EnsembleList::_setup_filter_chip(QCheckBox* const ipCheckBox, const QColor& iCheckedColor, const QColor& iBorderColor)
{
  const QString checkedColor = iCheckedColor.name();
  const QString borderColor = iBorderColor.name();
  ipCheckBox->setStyleSheet(QSL("QCheckBox { background-color: #2a2e36; color: #a0a6b0; border: 1px solid %2; border-radius: 9px; padding: 1px 8px; min-height: 16px; spacing: 0px; }"
                                "QCheckBox::indicator { width: 0px; height: 0px; }"
                                "QCheckBox:checked { background-color: %1; color: white; border-color: %1; }"
                                "QCheckBox:hover { border-color: #6c9bd2; }"
                                "QCheckBox:disabled { color: #606670; border-color: #3a3f48; }").arg(checkedColor, borderColor));
  ipCheckBox->setFocusPolicy(Qt::NoFocus);
}

QString EnsembleList::get_ensemble_name(const QString& iFIdOrCh) const
{
  return mpDbHandler->get_entry(iFIdOrCh).S2MedRun.ensembleName.trimmed();
}

QString EnsembleList::get_file_name(const QString& iFId) const
{
  return mpDbHandler->get_entry(iFId).S0Ws.fileName;
}

// The DSCTy and AppType of the packet data services are stored like "5[1098]|60[7]" ("-" if there are none), SPI is
// carried via MOT. SPI in the X-PAD of an audio service is not contained.
std::optional<bool> EnsembleList::has_spi_packet_service(const QString& iFIdOrCh) const
{
  const QString dscTyAppTy = mpDbHandler->get_entry(iFIdOrCh).S1Fib.dscTyAppTy.trimmed();

  if (dscTyAppTy.isEmpty())
  {
    return std::nullopt;
  }

  const QString spiEntry = QSL("%1[%2]").arg(cDSCTyMot).arg(cUserAppTypeSpi);
  return dscTyAppTy.split('|').contains(spiEntry);
}
