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
#include "openfiledialog.h"
#include <QObject>
#include <QTimer>
#include <QString>
#include <QByteArray>
#include <QScopedPointer>
#include <vector>

class Configuration;
class EpgManager;
class QLabel;
class QPushButton;
class QPixmap;

class EpgMotHandler : public QObject
{
  Q_OBJECT

public:
  struct SResourceConfig
  {
    Configuration* pConfig;
    QLabel* pPictureLabel;
    QPushButton* pBtnOpenSlsFolder;
    QPushButton* pBtnDlText;
    OpenFileDialog* pOpenFileDialog;
  };

  explicit EpgMotHandler(const SResourceConfig& iCfg, QObject* ipParent = nullptr);
  ~EpgMotHandler() override;

  // State update methods called by DabRadio when channel/service state changes
  void set_channel_info(const QString& iFIdOrChDescr, const QString& iEnsembleName);
  void set_service_label(const QString& iLabel) { mCurServiceLabel = iLabel; }
  void set_channel_running(bool iIsRunning) { mIsChannelRunning = iIsRunning; }

  // Called from DabRadio::_stop_services() to clear per-service/channel state
  void on_stop_services();

  void show_pause_slide() const;
  void close_dl_text_file();
  void set_dl_text_button_emphasized(bool iEmphasized) const;

  // Called from DabRadio::_slot_handle_open_sls_folder_button
  QString get_sls_folder() const;
  QString get_last_saved_sls_path() const { return mSlsPathLast; }
  // Called from DabRadio::slot_show_label for DL text file writing
  FILE* get_dl_text_file() const { return mpDlTextFile; }

  // Called from DabRadio wrappers (not slots — invoked directly)
  void handle_mot_object(const QByteArray& iResult, const QString& iObjectName, i32 iContentType, bool iDirElement);
  void save_collected_mot_object(const QByteArray& iData, i32 iContentType, const QString& iServiceLabel) const; // only saves the object (if selected in the configuration), without showing it
  void save_epg_xmltv(const EpgManager& iEpgManager, u8 iEcc, u16 iEId); // saves the EPG of the ensemble as XMLTV file, if selected in the configuration
  void trigger_mot_indicator();

private:
  // Non-owned resources (from config, valid for lifetime of EpgMotHandler)
  Configuration* const mpConfig;
  QLabel* const mpPictureLabel;
  QPushButton* const mpBtnOpenSlsFolder;
  QPushButton* const mpBtnDlText;
  OpenFileDialog* const mpOpenFileDialog;

  // Owned objects
  QTimer mTimerMotReceived;

  // Path state (read from settings in init_paths())
  QString mXmltvPath;
  QString mSlsPath;
  QString mMotPath;

  // Per-channel/-service state
  QString mSlsPathLast;
  QString mCurFIdOrChDescr;
  QString mCurEnsembleName;
  QString mCurServiceLabel;
  QString mXmltvPathLast;       // path and hash of the last written XMLTV file, to write it only if it has changed
  QByteArray mXmltvHashLast;
  bool mIsChannelRunning = false;

  // File handles
  FILE* mpDlTextFile = nullptr;

  void _save_mot_file(const QByteArray& iData, i32 iContentType, const QString& iServiceLabel) const;
  QString _save_slide(const QByteArray& iData, const QString& iFileExt, const QString& iServiceLabel) const; // returns the path (native separators), empty if not saved
  [[nodiscard]] static const char* _get_picture_type(i32 iContentType); // file extension, nullptr if unknown
  void _show_mot_image(const QByteArray& iData, i32 iContentType, const QString& iPictureName, i32 iDirs);
  void _write_picture(const QPixmap& iPixMap) const;
  QString _check_and_create_dir(const QString& iPath) const;
  void _create_directory(const QString& iDirOrPath, bool iContainsFileName) const;
  QString _generate_unique_file_name_from_hash(const QString& iFileExt, const QByteArray& iData, const QString& iServiceLabel) const; // <ensemble>_<service>_<hash>.<ext>

public slots:
  void slot_init_paths(); // Called once after construction to load paths from settings
  void slot_handle_slide_saving(bool iSaveSlides); // Connected from configuration checkbox
  void slot_check_flat_links(bool iChecked); // Connected from configuration checkbox (clicked by user)
  void slot_handle_dl_text_button(); // Connected from btnDlText

private slots:
  void _slot_mot_timer_timeout();

signals:
  void signal_mot_indicator(bool);   // DabRadio connects: _set_status_info_status(mStatusInfo.SLS, b)
};
