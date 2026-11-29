/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C)  2015, 2016, 2017, 2018, 2019, 2020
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

#include "openfiledialog.h"
#include "setting_helper.h"
#include "dab_constants.h"
#include <QDebug>
#include <QFileDialog>
#include <QDateTime>
#include <QDir>
#include <vector>

OpenFileDialog::OpenFileDialog(QSettings* ipSetting) :
  mpSettings(ipSetting)
{
}

FILE* OpenFileDialog::open_file(const QString& iFileName, const QString& iFileMode)
{
#ifdef _WIN32
  // fopen() interprets the name in the ANSI code page, so non-ASCII names ("umlauts") need the wide char version.
  // Do not try fopen() first: in write mode it would create a file with a garbled name instead of failing.
  return _wfopen(reinterpret_cast<const wchar_t*>(iFileName.utf16()), reinterpret_cast<const wchar_t*>(iFileMode.utf16()));
#else
  return fopen(iFileName.toUtf8().data(), iFileMode.toUtf8().data());
#endif
}

SNDFILE* OpenFileDialog::open_snd_file(const QString& iFileName, i32 iMode, SF_INFO* opSfInfo)
{
  SNDFILE* pSf = sf_open(iFileName.toUtf8().data(), iMode, opSfInfo);
  if (pSf == nullptr)
  {
    pSf = sf_open(iFileName.toLatin1().data(), iMode, opSfInfo); // "umlauts" in Windows need that
  }
  return pSf;
}

FILE* OpenFileDialog::open_content_dump_file_ptr(const QString& iChannelName)
{
  const QString fileName = _open_file_dialog(PRJ_NAME "-" + iChannelName, sSettingContentStorageDir, "CSV", ".csv");

  if (fileName.isEmpty())
  {
    return nullptr;
  }

  FILE* fileP = open_file(fileName, "w");

  if (fileP == nullptr)
  {
    qDebug() << "Could not open file " << fileName;
  }

  return fileP;
}

FILE* OpenFileDialog::open_frame_dump_file_ptr(const QString& iServiceName, const bool iIsAAC)
{
  const QString fileName = _open_file_dialog(iServiceName, sSettingAudioStorageDir, iIsAAC ? "AAC stream" : "MP2 stream", iIsAAC ? ".aac" : ".mp2");

  if (fileName.isEmpty())
  {
    return nullptr;
  }

  FILE* theFile = open_file(fileName, "w+b");

  if (theFile == nullptr)
  {
    qDebug() << (iIsAAC ? "Cannot open ACC file " : "Cannot open MP2 file ") << fileName;
  }

  return theFile;
}

SNDFILE* OpenFileDialog::open_audio_dump_sndfile_ptr(const QString& iServiceName)
{
  const QString fileName = _open_file_dialog(iServiceName, sSettingAudioStorageDir, "PCM-WAV", ".wav");

  if (fileName.isEmpty())
  {
    return nullptr;
  }

  SF_INFO sf_info;
  sf_info.samplerate = 48000;
  sf_info.channels = 2;
  sf_info.format = SF_FORMAT_WAV | SF_FORMAT_PCM_16;

  SNDFILE* theFile = open_snd_file(fileName.toUtf8().data(), SFM_WRITE, &sf_info);

  if (theFile == nullptr)
  {
    qDebug() << "Cannot open WAV file " << fileName;
  }

  return theFile;
}


SNDFILE* OpenFileDialog::open_raw_dump_sndfile_ptr(const QString& iDeviceName, const QString& iChannelName) const
{
  const QString fileName = _open_file_dialog(iDeviceName.trimmed() + "-" + iChannelName.trimmed(), sSettingSampleStorageDir, "RAW-WAV", ".sdr");

  if (fileName.isEmpty())
  {
    return nullptr;
  }

  SF_INFO sf_info;
  sf_info.samplerate = INPUT_RATE;
  sf_info.channels = 2;
  sf_info.format = SF_FORMAT_WAV | SF_FORMAT_PCM_16;

  SNDFILE* theFile = open_snd_file(fileName.toUtf8().data(), SFM_WRITE, &sf_info);

  if (theFile == nullptr)
  {
    qDebug() << "Cannot open SDR file " << fileName;
  }

  return theFile;
}

QString OpenFileDialog::get_audio_dump_file_name(const QString& iServiceName)
{
  return _open_file_dialog(iServiceName, sSettingAudioStorageDir, "PCM-WAV", ".wav");
}

QString OpenFileDialog::get_frame_dump_file_name(const QString& iServiceName, const bool iIsAAC)
{
  return _open_file_dialog(iServiceName, sSettingAudioStorageDir, iIsAAC ? "AAC stream" : "MP2 stream", iIsAAC ? ".aac" : ".mp2");
}

QString OpenFileDialog::get_skip_file_file_name()
{
  return _open_file_dialog(PRJ_NAME "-skipFile", sSettingContentStorageDir, "XML", ".xml");
}

QString OpenFileDialog::get_dl_text_file_name()
{
  return _open_file_dialog(PRJ_NAME "-dlText", sSettingContentStorageDir, "Text", ".txt");
}

QString OpenFileDialog::get_eti_file_name(const QString& iEnsembleName, const QString& iChannelName) const
{
  return _open_file_dialog(iChannelName.trimmed() + "-" + iEnsembleName.trimmed(), sSettingContentStorageDir, "ETI", ".eti");
}

QString OpenFileDialog::_open_file_dialog(const QString& iFileNamePrefix, const QString& iSettingName, const QString& iFileDesc, const QString& iFileExt) const
{
  const bool useNativeFileDialog = Settings::Config::cbUseNativeFileDialog.read().toBool();

  const QDir storedDir = mpSettings->value(iSettingName, QDir::homePath()).toString();
  QString fileName;

  fileName = iFileNamePrefix.trimmed() + "-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss");
  _remove_invalid_characters(fileName);
  fileName = storedDir.filePath(fileName + iFileExt);

  fileName = QFileDialog::getSaveFileName(nullptr,
                                          "Save file ...",
                                          fileName,
                                          iFileDesc + " (*" + iFileExt + ")",
                                          nullptr,
                                          useNativeFileDialog ? QFileDialog::Options() : QFileDialog::DontUseNativeDialog);

  if (fileName.isEmpty())
  {
    return {};
  }

  if (!fileName.endsWith(iFileExt, Qt::CaseInsensitive))
  {
    fileName.append(iFileExt);
  }

  mpSettings->setValue(iSettingName, QFileInfo(fileName).path());

  return QDir::toNativeSeparators(fileName);
}

QString OpenFileDialog::open_sample_data_file_dialog_for_reading() const
{
  const bool useNativeFileDialog = Settings::Config::cbUseNativeFileDialog.read().toBool();
  const QDir storedDir = mpSettings->value(sSettingSampleStorageDir, QDir::homePath()).toString();

  QString fileName;
  QString selectedFilter;

  fileName = QFileDialog::getOpenFileName(nullptr,
                                          "Open file ...",
                                          storedDir.path(),
                                          "Sample data (*.uff *.sdr *.wav *.raw *.iq *.eti)",
                                          &selectedFilter,
                                          useNativeFileDialog ? QFileDialog::Options() : QFileDialog::DontUseNativeDialog);

  if (!fileName.isEmpty())
  {
    mpSettings->setValue(sSettingSampleStorageDir, QFileInfo(fileName).path());
  }

  return fileName;
}

OpenFileDialog::EFileType OpenFileDialog::get_file_type(const QString& iFileName)
{
  EFileType fileType = EFileType::UNDEF;

#if 0
  if      (iFileName.endsWith(".uff", Qt::CaseInsensitive)) fileType = EFileType::UFF_XML;
  else if (iFileName.endsWith(".sdr", Qt::CaseInsensitive) ||
           iFileName.endsWith(".wav", Qt::CaseInsensitive)) fileType = EFileType::SDR_WAV;
  else if (iFileName.endsWith(".raw", Qt::CaseInsensitive)) fileType = EFileType::FT_RAW;
  else if (iFileName.endsWith(".iq",  Qt::CaseInsensitive)) fileType = EFileType::FT_IQ;
  else qDebug() << "Unknown file type in: " << iFileName;
#else
  // Open the selected file and read the first 5 bytes to determine the file type. Then close the file.
  u8 mByteBuffer[5];
  FILE* pFile = open_file(iFileName, "rb");

  if (pFile == nullptr)
  {
    return EFileType::UNDEF;
  }

  if (fread(mByteBuffer, sizeof(u8), 5, pFile) < 5)
  {
    fclose(pFile);
    return EFileType::UNDEF;
  }

  const bool isEti = _is_eti_ni_file(pFile);
  fclose(pFile);

  if (isEti)
  {
    return EFileType::ETI_NI;
  }

  if (memcmp(mByteBuffer, "<?xml", 5) == 0)
  {
    return EFileType::UFF_XML;
  }

  if ((memcmp(mByteBuffer, "RIFF", 4) == 0) ||
      (memcmp(mByteBuffer, "RF64", 4) == 0))
  {
    return EFileType::SDR_WAV;
  }

  return EFileType::RAW_IQ;
#endif

  return fileType;
}

// Looks for two consecutive ETI(NI) frames (ERR byte 0xFF followed by a FSYNC word) starting within the first frame.
bool OpenFileDialog::_is_eti_ni_file(FILE* const ipFile)
{
  constexpr i32 cFrameSize = 6144;
  std::vector<u8> buffer(2 * cFrameSize + 4);

  fseek(ipFile, 0, SEEK_SET);
  const size_t n = fread(buffer.data(), sizeof(u8), buffer.size(), ipFile);

  if (n < buffer.size())
  {
    return false;
  }

  auto get_fsync = [&buffer](const i32 iIdx) -> u32
  {
    return (u32)buffer[iIdx + 1] << 16 | (u32)buffer[iIdx + 2] << 8 | (u32)buffer[iIdx + 3];
  };

  for (i32 idx = 0; idx < cFrameSize; ++idx)
  {
    const u32 fsync1 = get_fsync(idx);

    if (buffer[idx] == 0xFF && (fsync1 == 0x073AB6 || fsync1 == 0xF8C549))
    {
      const u32 fsync2 = get_fsync(idx + cFrameSize);

      // the FSYNC words should alternate, but some writers (e.g. older Qt-DAB versions) always use the same one
      if (buffer[idx + cFrameSize] == 0xFF && (fsync2 == 0x073AB6 || fsync2 == 0xF8C549))
      {
        return true;
      }
    }
  }

  return false;
}

void OpenFileDialog::_remove_invalid_characters(QString& ioStr) const
{
  auto isValid = [](QChar c)
  {
    return c.isLetter() || c.isDigit() || (c == '-');
  };

  for (i32 i = 0; i < ioStr.length(); i++)
  {
    if (!isValid(ioStr.at(i)))
    {
      ioStr.replace(i, 1, '-');
    }
  }
}

FILE* OpenFileDialog::open_raw_dump_xmlfile_ptr()
{
  const QString channel = Settings::Main::varPresetCh.read().toString(); // valid also while file play as this method is only called in device mode
  const QString fileName = _open_file_dialog(channel.trimmed(), sSettingSampleStorageDir, "Xml", ".uff");
  if (fileName.isEmpty())
  {
    return nullptr;
  }

  FILE* theFile = open_file(fileName, "wb");
  if (theFile == nullptr)
  {
    qDebug() << "Cannot open Xml file " << fileName;
  }

  return theFile;
}

FILE* OpenFileDialog::open_log_file_ptr()
{
  return nullptr;
}
