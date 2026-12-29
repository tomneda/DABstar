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
#include "epg_mot_handler.h"
#include "configuration.h"
#include "epg_manager.h"
#include "epg_xmltv.h"
#include "mot_file_type.h"
#include "mot_content_types.h"
#include "setting_helper.h"
#include "slide_store.h"
#include "gui_helpers.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QLoggingCategory>
#include <QMessageBox>
#include <QApplication>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>

Q_LOGGING_CATEGORY(sLogEpgMot, "EpgMot", QtInfoMsg)

namespace
{
// replaces invalid file path characters (and white spaces)
QString to_path_element(const QString& iName)
{
  static const QRegularExpression regex(R"([<>:\"/\\|?*\s])");
  return iName.trimmed().replace(regex, "-");
}
}

EpgMotHandler::EpgMotHandler(const SResourceConfig& iCfg, QObject* ipParent)
  : QObject(ipParent)
  , mpConfig(iCfg.pConfig)
  , mpPictureLabel(iCfg.pPictureLabel)
  , mpBtnOpenSlsFolder(iCfg.pBtnOpenSlsFolder)
  , mpBtnDlText(iCfg.pBtnDlText)
  , mpOpenFileDialog(iCfg.pOpenFileDialog)
{
  assert(mpConfig != nullptr);
  assert(mpPictureLabel != nullptr);
  assert(mpBtnOpenSlsFolder != nullptr);
  assert(mpBtnDlText != nullptr);
  assert(mpOpenFileDialog != nullptr);

  set_dl_text_button_emphasized(false);

  mTimerMotReceived.setInterval(100);
  mTimerMotReceived.setSingleShot(true);
  connect(&mTimerMotReceived, &QTimer::timeout, this, &EpgMotHandler::_slot_mot_timer_timeout);
}

EpgMotHandler::~EpgMotHandler()
{
  close_dl_text_file();
}

void EpgMotHandler::slot_init_paths()
{
  const QString basePath = Settings::Config::varDataBasePath7.read().toString();
  mSlsPath = basePath + "SLS/";
  mMotPath = basePath + "MOT/";
  mXmltvPath = basePath + "XMLTV/";
}

void EpgMotHandler::set_channel_info(const QString& iFIdOrChDescr, const QString& iEnsembleName)
{
  mCurFIdOrChDescr = iFIdOrChDescr;
  mCurEnsembleName = iEnsembleName;
}

void EpgMotHandler::on_stop_services()
{
  mSlsPathLast.clear();
}

void EpgMotHandler::show_pause_slide() const
{
  // const bool showSecondSlide = (QDateTime::currentDateTime().time().second() / 10 & 0x1) == 0;
  // const char * const picFile = (showSecondSlide ? ":res/logo/dabinvlogo.png" : ":res/logo/dabstar320x240.png");
  const char* const picFile = ":res/logo/dabstar320x240.png";

  QPixmap p;
  if (p.load(picFile, "png"))
  {
    _write_picture(p);
  }
}

void EpgMotHandler::close_dl_text_file()
{
  if (mpDlTextFile != nullptr)
  {
    fclose(mpDlTextFile);
    mpDlTextFile = nullptr;
  }
  set_dl_text_button_emphasized(false);
}

void EpgMotHandler::set_dl_text_button_emphasized(const bool iEmphasized) const
{
  mpBtnDlText->setStyleSheet(iEmphasized ? get_active_dump_style_sheet() : get_bg_style_sheet(0x8A5878));
  mpBtnDlText->setFixedSize(QSize(32, 32));
}

QString EpgMotHandler::get_sls_folder() const
{
  return (mSlsPathLast.isEmpty() ? mSlsPath : QFileInfo(mSlsPathLast).absolutePath());
}

void EpgMotHandler::handle_mot_object(const QByteArray& iResult, const QString& iObjectName, const i32 iContentType, bool /*iDirElement*/)
{
  qCDebug(sLogEpgMot) << "ObjectName" << iObjectName << "ContentType" << iContentType;

  switch (getContentBaseType((MOTContentType)iContentType))
  {
  case MOTBaseTypeGeneralData: break;
  case MOTBaseTypeText:        _save_mot_file(iResult, iContentType, mCurServiceLabel); break;
  case MOTBaseTypeImage:       _show_mot_image(iResult, iContentType, iObjectName, 0); break;
  case MOTBaseTypeAudio: break;
  case MOTBaseTypeVideo: break;
  case MOTBaseTypeTransport:   _save_mot_file(iResult, iContentType, mCurServiceLabel); break;
  case MOTBaseTypeSystem: break;
  case MOTBaseTypeApplication: break; // SPI (EPG) objects are handled by the EpgManager
  case MOTBaseTypeProprietary: break;
  }
}

void EpgMotHandler::slot_handle_slide_saving(const bool iSaveSlides)
{
  mpBtnOpenSlsFolder->setEnabled(iSaveSlides);
}

void EpgMotHandler::slot_check_flat_links(const bool iChecked)
{
  if (!iChecked || mSlsPath.isEmpty())
  {
    return;
  }

  QApplication::setOverrideCursor(Qt::WaitCursor);
  const std::vector<SlideStore::SPaths> missing = SlideStore::find_missing_flat_links(mSlsPath);
  QApplication::restoreOverrideCursor();

  if (missing.empty())
  {
    return;
  }

  const QString flatDir = QDir::toNativeSeparators(mSlsPath + "flat_hardlinked/");
  const QString question = QSL("%1 slide(s) stored in\n%2\nhave no entry in\n%3\n\nCreate the missing entries now?")
                             .arg(missing.size())
                             .arg(QDir::toNativeSeparators(mSlsPath + "by_ensemble_service/"), flatDir);

  if (QMessageBox::question(mpConfig, PRJ_NAME, question, QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) != QMessageBox::Yes)
  {
    return;
  }

  QApplication::setOverrideCursor(Qt::WaitCursor);
  const i32 existing = SlideStore::create_flat_links(missing);
  QApplication::restoreOverrideCursor();

  qCInfo(sLogEpgMot) << existing << "of" << missing.size() << "missing entries are now available in" << flatDir;

  if (existing != static_cast<i32>(missing.size()))
  {
    QMessageBox::warning(mpConfig, PRJ_NAME, QSL("Only %1 of %2 entries could be created in\n%3").arg(existing).arg(missing.size()).arg(flatDir));
  }
}

void EpgMotHandler::trigger_mot_indicator()
{
  if (!mTimerMotReceived.isActive())
  {
    emit signal_mot_indicator(true);
  }
  mTimerMotReceived.start();
}

void EpgMotHandler::slot_handle_dl_text_button()
{
  if (mpDlTextFile != nullptr)
  {
    close_dl_text_file();
    return;
  }

  const QString fileName = mpOpenFileDialog->get_dl_text_file_name();
  mpDlTextFile = OpenFileDialog::open_file(fileName, "w+");

  if (mpDlTextFile == nullptr)
  {
    return;
  }

  set_dl_text_button_emphasized(true);
}

void EpgMotHandler::_slot_mot_timer_timeout()
{
  emit signal_mot_indicator(false);
}

// Writes one XMLTV file per ensemble into the EPG folder. Besides the ensemble name, the file name contains the ECC and EId
// for the live reception (ensemble names are not unique) or the FId for played files.
// The file is only written if its content has changed.
void EpgMotHandler::save_epg_xmltv(const EpgManager& iEpgManager, const u8 iEcc, const u16 iEId)
{
  if (mXmltvPath.isEmpty() || !mpConfig->cbSaveEpgXmltv->isChecked() || !iEpgManager.has_data())
  {
    return;
  }

  const QString ensembleName = to_path_element(mCurEnsembleName);

  if (ensembleName.isEmpty())
  {
    return;
  }

  std::vector<EpgXmltv::SChannel> channels;

  for (const u32 SId : iEpgManager.get_service_ids())
  {
    EpgXmltv::SChannel channel;
    channel.id = EpgXmltv::channel_id(iEcc, SId);
    channel.displayNames.push_back(iEpgManager.get_service_label(SId));

    if (const EpgManager::SService* const pService = iEpgManager.get_service(SId); pService != nullptr)
    {
      const QString name = pService->names.best();
      if (!name.isEmpty() && name != channel.displayNames.front())
      {
        channel.displayNames.push_back(name);
      }
    }

    channel.programmes = iEpgManager.get_programmes(SId);
    channels.emplace_back(std::move(channel));
  }

  const QByteArray data = EpgXmltv::create(channels, mCurEnsembleName.trimmed());
  const QByteArray hash = QCryptographicHash::hash(data, QCryptographicHash::Sha1);
  const bool isFile = mCurFIdOrChDescr.startsWith("FId_");

  if (!isFile && iEId == 0)
  {
    return;
  }

  const QString fileName = ensembleName + "_"
                         + (isFile ? mCurFIdOrChDescr : QSL("%1_%2").arg(iEcc, 2, 16, QChar('0')).arg(iEId, 4, 16, QChar('0')))
                         + ".xml";
  const QString path = mXmltvPath + fileName; // keep '/' for file operations, native separators only for output

  if (path == mXmltvPathLast && hash == mXmltvHashLast)
  {
    return;
  }

  _create_directory(path, true);
  QSaveFile file(path);

  if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
  {
    qCCritical(sLogEpgMot, "save_epg_xmltv(): cannot write file %s", QDir::toNativeSeparators(path).toUtf8().data());
    return;
  }

  qCDebug(sLogEpgMot, "save_epg_xmltv(): written file %s", QDir::toNativeSeparators(path).toUtf8().data());
  mXmltvPathLast = path;
  mXmltvHashLast = hash;
}

// Saves MOT objects which are no pictures by content type (text and MOT transport objects) into the MOT folder,
// if selected in the configuration. The files are stored flat, their names contain the ensemble and the service.
// The file extension is taken from the content if possible.
void EpgMotHandler::_save_mot_file(const QByteArray& iData, const i32 iContentType, const QString& iServiceLabel) const
{
  if (mMotPath.isEmpty() || !mpConfig->cbSaveMotObjects->isChecked() || iData.isEmpty())
  {
    return;
  }

  const QString path = mMotPath + _generate_unique_file_name_from_hash(get_mot_file_extension(iData, iContentType), iData, iServiceLabel); // keep '/' for file operations
  _create_directory(path, true);

  if (QFile::exists(path))
  {
    qCDebug(sLogEpgMot, "_save_mot_file(): file %s already exists", QDir::toNativeSeparators(path).toUtf8().data());
    return;
  }

  QFile file(path);
  if (!file.open(QIODevice::WriteOnly))
  {
    qCCritical(sLogEpgMot, "_save_mot_file(): cannot write file %s", QDir::toNativeSeparators(path).toUtf8().data());
    return;
  }

  qCDebug(sLogEpgMot, "_save_mot_file(): going to write MOT file %s", QDir::toNativeSeparators(path).toUtf8().data());
  file.write(iData);
}

void EpgMotHandler::_show_mot_image(const QByteArray& iData, const i32 iContentType, const QString& iPictureName, const i32 iDirs)
{
  if (!mIsChannelRunning || iPictureName.isEmpty())
  {
    return;
  }

  const char* const type = _get_picture_type(iContentType);

  if (type == nullptr)
  {
    return;
  }

  qCDebug(sLogEpgMot, "show_MOTlabel %s, contentType 0x%x, dirs %d, type %s", iPictureName.toLocal8Bit().constData(), iContentType, iDirs, type);

  if (const QString pict = _save_slide(iData, type, mCurServiceLabel);
      !pict.isEmpty())
  {
    mSlsPathLast = pict;
  }

  {
    QPixmap p;
    p.loadFromData(iData, type);
    _write_picture(p);
  }
}

const char* EpgMotHandler::_get_picture_type(const i32 iContentType)
{
  switch (static_cast<MOTContentType>(iContentType))
  {
  case MOTCTImageGIF:  return "gif";
  case MOTCTImageJFIF: return "jpg";
  case MOTCTImageBMP:  return "bmp";
  case MOTCTImagePNG:  return "png";
  default:
    qWarning() << "Unknown content type 0x" << QString::number(iContentType, 16) << "for picture";
    return nullptr;
  }
}

QString EpgMotHandler::_save_slide(const QByteArray& iData, const QString& iFileExt, const QString& iServiceLabel) const
{
  if (!mpConfig->cbSaveSlides->isChecked() || mSlsPath.isEmpty() || iServiceLabel.isEmpty())
  {
    return {};
  }

  const SlideStore::SPaths paths = SlideStore::get_paths(mSlsPath, to_path_element(mCurEnsembleName), to_path_element(iServiceLabel),
                                                         _generate_unique_file_name_from_hash(iFileExt, iData, iServiceLabel));
  const QString pict = QDir::toNativeSeparators(paths.byEnsembleService);

  switch (SlideStore::store(paths, iData, mpConfig->cbSaveSlidesFlatLink->isChecked()))
  {
  case SlideStore::EResult::Written:
    qCInfo(sLogEpgMot) << "Write picture to" << pict;
    break;
  case SlideStore::EResult::AlreadyStored:
    if (pict != mSlsPathLast) // show this message only once because some services transfers only one picture all day long
    {
      qCInfo(sLogEpgMot) << "File" << pict << "already exists";
    }
    break;
  case SlideStore::EResult::Failed:
    qCCritical(sLogEpgMot) << "Cannot write file" << pict;
    break;
  }

  return pict;
}

void EpgMotHandler::save_collected_mot_object(const QByteArray& iData, const i32 iContentType, const QString& iServiceLabel) const
{
  switch (getContentBaseType(static_cast<MOTContentType>(iContentType)))
  {
  case MOTBaseTypeImage:
    if (const char* const type = _get_picture_type(iContentType); type != nullptr)
    {
      (void)_save_slide(iData, type, iServiceLabel);
    }
    break;
  case MOTBaseTypeText:
  case MOTBaseTypeTransport:
    _save_mot_file(iData, iContentType, iServiceLabel);
    break;
  default:
    break;
  }
}

void EpgMotHandler::_write_picture(const QPixmap& iPixMap) const
{
  constexpr i32 w = 320;
  constexpr i32 h = 240;

  // typical the MOT size is 320 : 240 , so only scale for other sizes
  if (iPixMap.width() != w || iPixMap.height() != h)
  {
    mpPictureLabel->setPixmap(iPixMap.scaled(w, h, Qt::KeepAspectRatio, Qt::SmoothTransformation));
  }
  else
  {
    mpPictureLabel->setPixmap(iPixMap);
  }

  mpPictureLabel->setAlignment(Qt::AlignCenter);
  mpPictureLabel->show();
}

QString EpgMotHandler::_check_and_create_dir(const QString& iPath) const
{
  if (iPath.isEmpty())
  {
    return iPath;
  }

  QString dir = iPath;

  if (!dir.endsWith(QChar('/')))
  {
    dir += QChar('/');
  }

  _create_directory(dir, false);

  return dir;
}

void EpgMotHandler::_create_directory(const QString& iDirOrPath, const bool iContainsFileName) const
{
  // QFileInfo handles both '/' and '\\' (Windows) as separator
  const QString temp = iContainsFileName ? QFileInfo(iDirOrPath).absolutePath() : iDirOrPath;

  if (!QDir(temp).exists())
  {
    QDir().mkpath(temp);
  }
}

QString EpgMotHandler::_generate_unique_file_name_from_hash(const QString& iFileExt, const QByteArray& iData, const QString& iServiceLabel) const
{
  QString filename = to_path_element(mCurEnsembleName) + "_" + to_path_element(iServiceLabel) + "_"
                   + QCryptographicHash::hash(iData, QCryptographicHash::Sha1).toHex().left(8);
  if (!iFileExt.isEmpty())
  {
    filename += "." + iFileExt;
  }
  return filename;
}
