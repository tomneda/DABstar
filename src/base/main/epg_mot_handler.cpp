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
#include "gui_helpers.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QLoggingCategory>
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
  , mpBtnOpenPicFolder(iCfg.pBtnOpenPicFolder)
  , mpBtnDlText(iCfg.pBtnDlText)
  , mpOpenFileDialog(iCfg.pOpenFileDialog)
{
  assert(mpConfig != nullptr);
  assert(mpPictureLabel != nullptr);
  assert(mpBtnOpenPicFolder != nullptr);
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
  const QString basePath = Settings::Config::varDataBasePath5.read().toString();
  mPicPath = basePath + "PIC/";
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
  mMotPicPathLast.clear();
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

QString EpgMotHandler::get_pic_folder() const
{
  return (mMotPicPathLast.isEmpty() ? mPicPath : QFileInfo(mMotPicPathLast).absolutePath());
}

void EpgMotHandler::handle_mot_object(const QByteArray& iResult, const QString& iObjectName, const i32 iContentType, bool /*iDirElement*/)
{
  qCDebug(sLogEpgMot) << "ObjectName" << iObjectName << "ContentType" << iContentType;

  switch (getContentBaseType((MOTContentType)iContentType))
  {
  case MOTBaseTypeGeneralData: break;
  case MOTBaseTypeText:        _save_mot_file(iResult, iContentType); break;
  case MOTBaseTypeImage:       _show_mot_image(iResult, iContentType, iObjectName, 0); break;
  case MOTBaseTypeAudio: break;
  case MOTBaseTypeVideo: break;
  case MOTBaseTypeTransport:   _save_mot_file(iResult, iContentType); break;
  case MOTBaseTypeSystem: break;
  case MOTBaseTypeApplication: break; // SPI (EPG) objects are handled by the EpgManager
  case MOTBaseTypeProprietary: break;
  }
}

void EpgMotHandler::slot_handle_mot_saving_selector(const i32 iIdx)
{
  mpBtnOpenPicFolder->setEnabled(iIdx > 0);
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
  mpDlTextFile = fopen(fileName.toUtf8().data(), "w+");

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
  const QString path = QDir::toNativeSeparators(mXmltvPath + fileName);

  if (path == mXmltvPathLast && hash == mXmltvHashLast)
  {
    return;
  }

  _create_directory(path, true);
  QSaveFile file(path);

  if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
  {
    qCCritical(sLogEpgMot, "save_epg_xmltv(): cannot write file %s", path.toUtf8().data());
    return;
  }

  qCDebug(sLogEpgMot, "save_epg_xmltv(): written file %s", path.toUtf8().data());
  mXmltvPathLast = path;
  mXmltvHashLast = hash;
}

// Saves MOT objects which are no pictures by content type (text and MOT transport objects) into the MOT folder,
// if selected in the configuration. The files are stored flat, their names contain the ensemble and the service.
// The file extension is taken from the content if possible.
void EpgMotHandler::_save_mot_file(const QByteArray& iData, const i32 iContentType) const
{
  if (mMotPath.isEmpty() || !mpConfig->cbSaveMotObjects->isChecked() || iData.isEmpty())
  {
    return;
  }

  const QString path = QDir::toNativeSeparators(_generate_unique_file_path_from_hash(mMotPath, get_mot_file_extension(iData, iContentType), iData, 0));

  if (QFile::exists(path))
  {
    qCDebug(sLogEpgMot, "_save_mot_file(): file %s already exists", path.toUtf8().data());
    return;
  }

  QFile file(path);
  if (!file.open(QIODevice::WriteOnly))
  {
    qCCritical(sLogEpgMot, "_save_mot_file(): cannot write file %s", path.toUtf8().data());
    return;
  }

  qCDebug(sLogEpgMot, "_save_mot_file(): going to write MOT file %s", path.toUtf8().data());
  file.write(iData);
}

void EpgMotHandler::_show_mot_image(const QByteArray& iData, const i32 iContentType, const QString& iPictureName, const i32 iDirs)
{
  if (!mIsChannelRunning || iPictureName.isEmpty())
  {
    return;
  }

  const char* type;

  switch (static_cast<MOTContentType>(iContentType))
  {
  case MOTCTImageGIF:  type = "gif"; break;
  case MOTCTImageJFIF: type = "jpg"; break;
  case MOTCTImageBMP:  type = "bmp"; break;
  case MOTCTImagePNG:  type = "png"; break;
  default:
    qWarning() << "Unknown content type 0x" << QString::number(iContentType, 16) << "for picture";
    return;
  }

  qCDebug(sLogEpgMot, "show_MOTlabel %s, contentType 0x%x, dirs %d, type %s", iPictureName.toLocal8Bit().constData(), iContentType, iDirs, type);

  const bool saveMotObject = mpConfig->cmbMotObjectSaving5->currentIndex() > 0;

  if (saveMotObject && !mPicPath.isEmpty() && !mCurServiceLabel.isEmpty())
  {
    const i32 dirLevel = mpConfig->cmbMotObjectSaving5->currentIndex() - 1;
    QString pict = _generate_unique_file_path_from_hash(mPicPath, type, iData, dirLevel);
    pict = QDir::toNativeSeparators(pict);

    if (!QFile::exists(pict))
    {
      QFile file(pict);
      if (!file.open(QIODevice::WriteOnly))
      {
        qCCritical(sLogEpgMot) << "Cannot write file" << pict;
      }
      else
      {
        qCInfo(sLogEpgMot) << "Write picture to" << pict;
        file.write(iData);
      }
    }
    else if (pict != mMotPicPathLast) // show this message only once because some services transfers only one picture all day long
    {
      qCInfo(sLogEpgMot) << "File" << pict << "already exists";
    }
    mMotPicPathLast = pict;
  }

  {
    QPixmap p;
    p.loadFromData(iData, type);
    _write_picture(p);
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
  const QString temp = iContainsFileName ? iDirOrPath.left(iDirOrPath.lastIndexOf(QChar('/'))) : iDirOrPath;

  if (!QDir(temp).exists())
  {
    QDir().mkpath(temp);
  }
}

QString EpgMotHandler::_generate_unique_file_path_from_hash(const QString& iBasePath, const QString& iFileExt, const QByteArray& iData, const i32 iDirLevel) const
{
  QString filename = QCryptographicHash::hash(iData, QCryptographicHash::Sha1).toHex().left(8);
  if (!iFileExt.isEmpty()) filename += "." + iFileExt;
  return _generate_file_path(iBasePath, filename, iDirLevel);
}

QString EpgMotHandler::_generate_file_path(const QString& iBasePath, const QString& iFileName, const i32 iDirLevel) const
{
  const QString pathEnsemble = to_path_element(mCurEnsembleName);
  const QString pathService = to_path_element(mCurServiceLabel);
  const QString filename = pathEnsemble + "_" + pathService + "_" + iFileName;

  QString path = iBasePath;
  if (iDirLevel >= 1) path += pathEnsemble + "/";
  if (iDirLevel >= 2) path += pathService + "/";
  path += filename;

  _create_directory(path, true);

  return path;
}
