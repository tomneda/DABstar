/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C) 2013 .. 2017
 *    Jan van Katwijk (J.vanKatwijk@gmail.com)
 *    Lazy Chair Computing
 *
 *    This file is part of the Qt-DAB program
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

#include "xml_filereader.h"
#include "openfiledialog.h"
#include "path_elider.h"
#include "setting_helper.h"

#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <ctime>

#ifdef _WIN32
#else

  #include <unistd.h>
  #include <sys/time.h>

#endif

#include "xml_descriptor.h"
#include "xml_reader.h"

constexpr u32 cInputFrameBufferSize = 8 * 32768;

XmlFileReader::XmlFileReader(const QString& iFilename)
  : Ui_xmlfile_widget(), myFrame(nullptr)
  , _I_Buffer(cInputFrameBufferSize)
{
  setupUi(&myFrame);
  myFrame.setWindowFlag(Qt::Tool, true); // does not generate a task bar icon

  theFile = OpenFileDialog::open_file(iFilename, "rb");

  if (theFile == nullptr)
  {
    const QString val = QString("Cannot open file '%1' (consider avoiding 'umlauts')").arg(iFilename);
    throw std::runtime_error(val.toUtf8().data());
  }

  bool ok = false;
  filenameLabel->set_elide_mode(ElidedLabel::EElideMode::Path); // folder names in the middle of a long path are replaced with "…"
  filenameLabel->set_full_text(to_display_path(iFilename));
  theDescriptor = new XmlDescriptor(theFile, &ok);
  if (!ok)
  {
    const QString val = QString("'%1' is probably not a xml file").arg(iFilename);
    throw std::runtime_error(val.toUtf8().data());
  }

  samplerateDisplay->setText(QString::number(theDescriptor->sampleRate));
  nrBitsDisplay->setText(QString::number(theDescriptor->bitsperChannel));
  containerLabel->setText(theDescriptor->container);
  iqOrderLabel->setText(theDescriptor->iqOrder);
  byteOrderLabel->setText(theDescriptor->byteOrder);
  frequencyDisplay->setText(QString::number(theDescriptor->blockList[0].frequency / 1000.0));
  typeofUnitLabel->setText(theDescriptor->blockList[0].typeofUnit);
  modulationtypeLabel->setText(theDescriptor->blockList[0].modType);

  deviceModelName->setText(theDescriptor->deviceName);
  deviceModel->setText(theDescriptor->deviceModel);
  recorderName->setText(theDescriptor->recorderName);
  recorderVersion->setText(theDescriptor->recorderVersion);
  recordingTime->setText(theDescriptor->recordingTime);

  i64 nrElements = 0;
  samplesToRead = 0;
  for (i32 blocks = 0; blocks < theDescriptor->nrBlocks; blocks++)
  {
    samplesToRead += compute_nrSamples(theDescriptor, blocks);
    nrElements += theDescriptor->blockList[blocks].nrElements;
  }
  nrElementsDisplay->setText(QString::number(nrElements));

  Settings::FileReaderXml::posAndSize.read_widget_geometry(&myFrame);

  fseek(theFile, 0, SEEK_END);
  mFileLength = ftell(theFile);
  i32 bytecount = 0;
  if (theDescriptor->container == "int8" || theDescriptor->container == "uint8")
    bytecount = 1;
  else if (theDescriptor->container == "int16")
    bytecount = 2;
  else if (theDescriptor->container == "int24")
    bytecount = 3;
  else if (theDescriptor->container == "float32" || theDescriptor->container == "int32")
    bytecount = 4;
  startPoint = mFileLength - (nrElements * bytecount);
  if(startPoint < 2048 || startPoint > 1000000)
    startPoint = 2048;
  qDebug() << "startPoint =" << startPoint;

  running.store(false);
}

XmlFileReader::~XmlFileReader()
{
  if (running.load())
  {
    theReader->stopReader();
    while (theReader->isRunning())
    {
      usleep(1000);  // use minimum 1000us as Windows will ignore smaller values
    }
    delete theReader;
  }
  if (theFile != nullptr)
  {
    fclose(theFile);
  }

  delete theDescriptor;

  Settings::FileReaderXml::posAndSize.write_widget_geometry(&myFrame);
}

bool XmlFileReader::restartReader(i32 freq)
{
  (void)freq;
  if (running.load())
  {
    return true;
  }
  theReader = new XmlReader(this, theFile, theDescriptor, startPoint, &_I_Buffer);
  theReader->get_pacer().set_paused(mPaused);
  theReader->get_pacer().set_fast_mode(mFastMode);
  running.store(true);
  return true;
}

void XmlFileReader::stopReader()
{
  if (running.load())
  {
    theReader->stopReader();
    while (theReader->isRunning())
    {
      usleep(1000);  // use minimum 1000us as Windows will ignore smaller values
    }
    delete theReader;
    theReader = nullptr;
  }
  running.store(false);
}

//  size is in "samples"
i32 XmlFileReader::getSamples(const std::span<cf32>& oV)
{
  cf32* const V = oV.data();
  const i32 size = (i32)oV.size();

  if (theFile == nullptr)
  {    // should not happen
    return 0;
  }

  while ((i32)(_I_Buffer.get_ring_buffer_read_available()) < size)
  {
    usleep(1000);
  }

  return _I_Buffer.get_data_from_ring_buffer(V, size);
}

i32 XmlFileReader::Samples()
{
  if (theFile == nullptr)
  {
    return 0;
  }
  return _I_Buffer.get_ring_buffer_read_available();
}

void XmlFileReader::slot_set_progress(i64 samplesRead, i64 samplesToRead)
{
  emit signal_file_progress((i32)((f32)samplesRead / (f32)samplesToRead * 1000.0f), (f32)samplesRead / (f32)theDescriptor->sampleRate);
}

i32 XmlFileReader::getVFOFrequency()
{
  return theDescriptor->blockList[0].frequency;
}

void XmlFileReader::show()
{
  myFrame.show();
}

void XmlFileReader::hide()
{
  myFrame.hide();
}

bool XmlFileReader::isHidden()
{
  return myFrame.isHidden();
}

bool XmlFileReader::isFileInput()
{
  return true;
}

void XmlFileReader::setVFOFrequency(i32)
{
}

void XmlFileReader::resetBuffer()
{
}

QString XmlFileReader::deviceName()
{
  return "XmlFile";
}

f32 XmlFileReader::get_file_duration_s() const
{
  return (f32)samplesToRead / (f32)theDescriptor->sampleRate;
}

void XmlFileReader::jump_to_file_pos_per_mill(const i32 iPerMill)
{
  if (theReader != nullptr)
  {
    theReader->jump_to_relative_position(iPerMill);
  }
}

i64 XmlFileReader::compute_nrSamples(XmlDescriptor* fd, i32 blockNumber)
{
  i64 nrElements = fd->blockList.at(blockNumber).nrElements;
  i64 samplesToRead = 0;

  if (fd->blockList.at(blockNumber).typeofUnit == "Channel")
  {
    if ((fd->iqOrder == "IQ") || (fd->iqOrder == "QI"))
    {
      samplesToRead = nrElements / 2;
    }
    else
    {
      samplesToRead = nrElements;
    }
  }
  else
  {  // typeofUnit = "sample"
    samplesToRead = nrElements;
  }

  qDebug() << samplesToRead << "samples to read, order is" << fd->iqOrder.toLatin1();
  return samplesToRead;
}

void XmlFileReader::set_file_paused(const bool iPaused)
{
  mPaused = iPaused;
  if (theReader != nullptr)
  {
    theReader->get_pacer().set_paused(iPaused);
  }
}

void XmlFileReader::set_file_fast_mode(const bool iFastMode)
{
  mFastMode = iFastMode;
  if (theReader != nullptr)
  {
    theReader->get_pacer().set_fast_mode(iFastMode);
  }
}

void XmlFileReader::acknowledge_file_progress()
{
  if (theReader != nullptr)
  {
    theReader->get_pacer().acknowledge_progress();
  }
}

void XmlFileReader::acknowledge_file_looped()
{
  if (theReader != nullptr)
  {
    theReader->get_pacer().acknowledge_loop();
  }
}
