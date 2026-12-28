/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C) 2014 .. 2019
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
#include "xml_reader.h"
#include "xml_descriptor.h"
#include "xml_filereader.h"
#include <cstdio>
#include <sys/time.h>

// this is a wrapper to avoid "ignoring return value of ... declared with attribute ‘warn_unused_result’"
static size_t fread_chk(void* iPtr, size_t iSize, size_t iN, FILE* iStream)
{
  return fread(iPtr, iSize, iN, iStream); // TODO: some check should be done here?!
}

static i32 shift(i32 a)
{
  i32 r = 1;
  while (--a > 0)
  {
    r <<= 1;
  }
  return r;
}

static inline i64 currentTime()
{
  struct timeval tv;

  gettimeofday(&tv, nullptr);
  return (i64)tv.tv_sec * 1000000 + (i64)tv.tv_usec;
}

XmlReader::XmlReader(XmlFileReader* mr, FILE* f, XmlDescriptor* fd, u32 filePointer, RingBuffer<cf32>* b)
{
  this->parent = mr;
  this->file = f;
  this->fd = fd;
  this->filePointer = filePointer;
  sampleBuffer = b;

  if (fd->sampleRate != INPUT_RATE)
  {
#ifdef HAVE_LIQUID
    const float resampRatio = (float)INPUT_RATE / (float)fd->sampleRate;
    constexpr u32 filterLen = 13;
    constexpr float resampBw = 0.5f * (float)(cK * cCarrDiff + 2*35000) / (float)INPUT_RATE;
    constexpr float sideLopeSuppr = 40.0f;
    constexpr u32 numFiltersInBank = 32;
    mLiquidResampler = resamp_crcf_create(resampRatio, filterLen, resampBw, sideLopeSuppr, numFiltersInBank);
    resamp_crcf_print(mLiquidResampler);
#else
    for (i32 i = 0; i < 2048; i++)
    {
      const f32 inVal = f32(fd->sampleRate / 1000);
      mapTable_int[i] = (i16)(std::floor(i * (inVal / 2048.0)));
      mapTable_float[i] = i * (inVal / 2048.0f) - mapTable_int[i];
    }
#endif
  }
  // convBufferSize is a little confusing since the actual buffer is one larger
  convBufferSize = fd->sampleRate / 1000;
  convBuffer.resize(convBufferSize + 1);

  for(i32 i = 0; i < 256; i++)
  {
    mapTable[i] = ((f32)i - 127.38f) / 128.0f;
  }

  connect(this, &XmlReader::signal_set_progress, parent, &XmlFileReader::slot_set_progress);
  connect(this, &XmlReader::signal_file_looped, parent, &XmlFileReader::signal_file_looped);

  // fprintf(stderr, "reader task wordt gestart\n");
  mSetNewFilePos = -1;

  running.store(true); // set this before the thread runs, else run() could overwrite an early stop request
  start();
}

XmlReader::~XmlReader()
{
  running.store(false);
  while (this->isRunning())
  {
    usleep(1000);
  }
  mSetNewFilePos = -1;
#ifdef HAVE_LIQUID
  if (fd->sampleRate != INPUT_RATE)
  {
    resamp_crcf_destroy(mLiquidResampler);
  }
#endif
}

void XmlReader::stopReader()
{
  if (!running.load())
  {
    return;
  }
  running.store(false);
  while (isRunning())
  {
    usleep(1000);
  }
}

void XmlReader::jump_to_relative_position(i32 iPerMill)
{
  if (running.load())
  {
    mSetNewFilePos = parent->samplesToRead * iPerMill / 1000LL;
  }
}

void XmlReader::run()
{
  i64 samplesRead;
  i64 samplesReadToUpdate;
  i64 nextStop;
  i32 startPoint = filePointer;

  fseek(file, filePointer, SEEK_SET);
  nextStop = currentTime();
  qDebug() << "samples to read" << parent->samplesToRead;
  do
  {
    samplesRead = 0;
    samplesReadToUpdate = 0;
    while ((samplesRead <= parent->samplesToRead) && running.load())
    {
      if (mSetNewFilePos >= 0)
      {
        // ensure begin of I/Q position
        i64 pos = startPoint + (((parent->mFileLength - startPoint) * mSetNewFilePos / parent->samplesToRead));
        pos = (pos - (pos % 24)); // assume also 24bit (2*3Bytes) and 32-bit (2*4Bytes) format files (LCM of 6 and 8 = 24)
        fseek(file, pos, SEEK_SET);
        samplesRead = mSetNewFilePos;
        mSetNewFilePos = -1 ;
        samplesReadToUpdate = 0; // retrigger emit below
      }

      if (samplesRead >= samplesReadToUpdate)
      {
        emit signal_set_progress(samplesRead, parent->samplesToRead);
        samplesReadToUpdate = samplesRead + fd->sampleRate / 6; // for updating 6 times per second (similar to WAV and RAW files)
      }

      if (mPaused.load())
      {
        usleep(10000);
        nextStop = currentTime(); // do not catch up the paused time
        continue;
      }

      if (fd->iqOrder == "IQ")
      {
        samplesRead += readSamples(file, &XmlReader::readElements_IQ);
      }
      else if (fd->iqOrder == "QI")
      {
        samplesRead += readSamples(file, &XmlReader::readElements_QI);
      }
      else if (fd->iqOrder == "I_Only")
      {
        samplesRead += readSamples(file, &XmlReader::readElements_I);
      }
      else
      {
        samplesRead += readSamples(file, &XmlReader::readElements_Q);
      }

      // the readSamples function returns 1 msec of data, we assume taking this data does not take time
      nextStop += 1000;
      // read the time only once, else the difference could get negative meanwhile, which results in a sleep of about 71 minutes
      if (const i64 waitTime_us = nextStop - currentTime();
          waitTime_us > 0)
      {
        usleep(waitTime_us);
      }
    }
    emit signal_set_progress(0, parent->samplesToRead);
    if (running.load())
    {
      emit signal_file_looped();
    }
    filePointer = startPoint;
    fseek(file, filePointer, SEEK_SET);
  }
  while (running.load());
}

i32 XmlReader::readSamples(FILE* theFile, void(XmlReader::*r)(FILE* theFile, const std::span<cf32>&))
{
  (*this.*r)(theFile, std::span(convBuffer).subspan(1)); // convBuffer[0] holds the last sample of the previous block
  if (fd->sampleRate != INPUT_RATE)
  {
    std::array<cf32, 2048+10> ResampBuffer; // add some exaggerated samples
#ifdef HAVE_LIQUID
    u32 usedResultSamples = 0;
    resamp_crcf_execute_block(mLiquidResampler, &convBuffer[1], convBufferSize, ResampBuffer.data(), &usedResultSamples);
    if(usedResultSamples != 2048)
    {
      //fprintf(stderr, "convBufferSize=%d, usedResultSamples=%d\n", convBufferSize, usedResultSamples);
      assert(usedResultSamples <= ResampBuffer.size());
    }
    sampleBuffer->put_data_into_ring_buffer(ResampBuffer.data(), usedResultSamples);
#else
    for (i32 i = 0; i < 2048; i++)
    {
      i16 inpBase = mapTable_int[i];
      f32 inpRatio = mapTable_float[i];
      ResampBuffer[i] = convBuffer[inpBase + 1] * inpRatio + convBuffer[inpBase] * (1.0f - inpRatio);
    }
    convBuffer[0] = convBuffer[convBufferSize];
    sampleBuffer->put_data_into_ring_buffer(ResampBuffer.data(), 2048);
#endif
  }
  else
  {
    sampleBuffer->put_data_into_ring_buffer(&convBuffer[1], 2048);
  }
  return convBufferSize;
}

//  the readers
void XmlReader::readElements_IQ(FILE* theFile, const std::span<cf32>& oBuffer)
{
  cf32* const buffer = oBuffer.data();
  const i32 amount = (i32)oBuffer.size();
  i32 nrBits = fd->bitsperChannel;
  f32 scaler = f32(shift(nrBits));

  if (fd->container == "int8")
  {
    auto* const lbuf = make_vla(u8, 2 * amount);
    fread_chk(lbuf, 1, 2 * amount, theFile);
    for (i32 i = 0; i < amount; i++)
    {
      buffer[i] = cf32(((i8)lbuf[2 * i]) / 127.0f, ((i8)lbuf[2 * i + 1]) / 127.0f);
    }
    return;
  }

  if (fd->container == "uint8")
  {
    auto* const lbuf = make_vla(u8, 2 * amount);
    fread_chk(lbuf, 1, 2 * amount, theFile);
    for (i32 i = 0; i < amount; i++)
    {
      buffer[i] = cf32(mapTable[lbuf[2 * i]], mapTable[lbuf[2 * i + 1]]);
    }
    return;
  }

  if (fd->container == "int16")
  {
    auto* const lbuf = make_vla(u8, 4 * amount);
    fread_chk(lbuf, 2, 2 * amount, theFile);
    if (fd->byteOrder == "MSB")
    {
      for (i32 i = 0; i < amount; i++)
      {
        i16 temp_16_1 = (lbuf[4 * i] << 8) | lbuf[4 * i + 1];
        i16 temp_16_2 = (lbuf[4 * i + 2] << 8) | lbuf[4 * i + 3];
        buffer[i] = cf32((f32)temp_16_1 / scaler, (f32)temp_16_2 / scaler);
      }
    }
    else
    {
      for (i32 i = 0; i < amount; i++)
      {
        i16 temp_16_1 = (lbuf[4 * i + 1] << 8) | lbuf[4 * i];
        i16 temp_16_2 = (lbuf[4 * i + 3] << 8) | lbuf[4 * i + 2];
        buffer[i] = cf32((f32)temp_16_1 / scaler, (f32)temp_16_2 / scaler);
      }
    }
    return;
  }

  if (fd->container == "int24")
  {
    auto* const lbuf = make_vla(u8, 6 * amount);
    fread_chk(lbuf, 3, 2 * amount, theFile);
    if (fd->byteOrder == "MSB")
    {
      for (i32 i = 0; i < amount; i++)
      {
        i32 temp_32_1 = (lbuf[6 * i] << 16) | (lbuf[6 * i + 1] << 8) | lbuf[6 * i + 2];
        i32 temp_32_2 = (lbuf[6 * i + 3] << 16) | (lbuf[4 * i + 4] << 8) | lbuf[6 * i + 5];
        if (temp_32_1 & 0x800000)
        {
          temp_32_1 |= 0xFF000000;
        }
        if (temp_32_2 & 0x800000)
        {
          temp_32_2 |= 0xFF000000;
        }
        buffer[i] = cf32((f32)temp_32_1 / scaler, (f32)temp_32_2 / scaler);
      }
    }
    else
    {
      for (i32 i = 0; i < amount; i++)
      {
        i32 temp_32_1 = (lbuf[6 * i + 2] << 16) | (lbuf[6 * i + 1] << 8) | lbuf[6 * i];
        i32 temp_32_2 = (lbuf[6 * i + 5] << 16) | (lbuf[6 * i + 4] << 8) | lbuf[6 * i + 3];
        if (temp_32_1 & 0x800000)
        {
          temp_32_1 |= 0xFF000000;
        }
        if (temp_32_2 & 0x800000)
        {
          temp_32_2 |= 0xFF000000;
        }
        buffer[i] = cf32((f32)temp_32_1 / scaler, (f32)temp_32_2 / scaler);
      }
    }
    return;
  }

  if (fd->container == "int32")
  {
    auto* const lbuf = make_vla(u8, 8 * amount);
    fread_chk(lbuf, 4, 2 * amount, theFile);
    if (fd->byteOrder == "MSB")
    {
      for (i32 i = 0; i < amount; i++)
      {
        i32 temp_32_1 = (lbuf[8 * i] << 24) | (lbuf[8 * i + 1] << 16) | (lbuf[8 * i + 2] << 8) | lbuf[8 * i + 3];
        i32 temp_32_2 = (lbuf[8 * i + 4] << 24) | (lbuf[8 * i + 5] << 16) | (lbuf[8 * i + 6] << 8) | lbuf[8 * i + 7];
        buffer[i] = cf32((f32)temp_32_1 / scaler, (f32)temp_32_2 / scaler);
      }
    }
    else
    {
      for (i32 i = 0; i < amount; i++)
      {
        i32 temp_32_1 = (lbuf[8 * i + 3] << 24) | (lbuf[8 * i + 2] << 16) | (lbuf[8 * i + 1] << 8) | lbuf[8 * i];
        i32 temp_32_2 = (lbuf[8 * i + 7] << 24) | (lbuf[8 * i + 6] << 16) | (lbuf[8 * i + 5] << 8) | lbuf[8 * i + 4];
        buffer[i] = cf32((f32)temp_32_1 / scaler, (f32)temp_32_2 / scaler);
      }
    }
    return;
  }

  if (fd->container == "float32")
  {
    auto* const lbuf = make_vla(u8, 8 * amount);
    fread_chk(lbuf, 4, 2 * amount, theFile);
    if (fd->byteOrder == "MSB")
    {
      for (i32 i = 0; i < amount; i++)
      {
        UCnv c1, c2;
        c1.int32Data = (lbuf[8 * i] << 24) | (lbuf[8 * i + 1] << 16) | (lbuf[8 * i + 2] << 8) | lbuf[8 * i + 3];
        c2.int32Data = (lbuf[8 * i + 4] << 24) | (lbuf[8 * i + 5] << 16) | (lbuf[8 * i + 6] << 8) | lbuf[8 * i + 7];
        buffer[i] = cf32(c1.floatData, c2.floatData);
      }
    }
    else
    {
      for (i32 i = 0; i < amount; i++)
      {
        UCnv c1, c2;
        c1.int32Data = (lbuf[8 * i + 3] << 24) | (lbuf[8 * i + 2] << 16) | (lbuf[8 * i + 1] << 8) | lbuf[8 * i];
        c2.int32Data = (lbuf[8 * i + 7] << 24) | (lbuf[8 * i + 6] << 16) | (lbuf[8 * i + 5] << 8) | lbuf[8 * i + 4];
        buffer[i] = cf32(c1.floatData, c2.floatData);
      }
    }
    return;
  }
}

void XmlReader::readElements_QI(FILE* theFile, const std::span<cf32>& oBuffer)
{
  cf32* const buffer = oBuffer.data();
  const i32 amount = (i32)oBuffer.size();

  i32 nrBits = fd->bitsperChannel;
  f32 scaler = f32(shift(nrBits));

  if (fd->container == "int8")
  {
    auto* const lbuf = make_vla(u8, 2 * amount);
    fread_chk(lbuf, 1, 2 * amount, theFile);
    for (i32 i = 0; i < amount; i++)
    {
      buffer[i] = cf32(((i8)lbuf[2 * i + 1]) / 127.0, ((i8)lbuf[2 * i]) / 127.0);
    }
    return;
  }

  if (fd->container == "uint8")
  {
    auto* const lbuf = make_vla(u8, 2 * amount);
    fread_chk(lbuf, 1, 2 * amount, theFile);
    for (i32 i = 0; i < amount; i++)
    {
      buffer[i] = cf32(mapTable[lbuf[2 * i + 1]], mapTable[lbuf[2 * i]]);
    }
    return;
  }

  if (fd->container == "int16")
  {
    auto* const lbuf = make_vla(u8, 4 * amount);
    fread_chk(lbuf, 2, 2 * amount, theFile);
    if (fd->byteOrder == "MSB")
    {
      for (i32 i = 0; i < amount; i++)
      {
        i16 temp_16_1 = (lbuf[4 * i] << 8) | lbuf[4 * i + 1];
        i16 temp_16_2 = (lbuf[4 * i + 2] << 8) | lbuf[4 * i + 3];
        buffer[i] = cf32((f32)temp_16_2 / scaler, (f32)temp_16_1 / scaler);
      }
    }
    else
    {
      for (i32 i = 0; i < amount; i++)
      {
        i16 temp_16_1 = (lbuf[4 * i + 1] << 8) | lbuf[4 * i];
        i16 temp_16_2 = (lbuf[4 * i + 3] << 8) | lbuf[4 * i + 2];
        buffer[i] = cf32((f32)temp_16_2 / scaler, (f32)temp_16_1 / scaler);
      }
    }
    return;
  }

  if (fd->container == "int24")
  {
    auto* const lbuf = make_vla(u8, 6 * amount);
    fread_chk(lbuf, 3, 2 * amount, theFile);
    if (fd->byteOrder == "MSB")
    {
      for (i32 i = 0; i < amount; i++)
      {
        i32 temp_32_1 = (lbuf[6 * i] << 16) | (lbuf[6 * i + 1] << 8) | lbuf[6 * i + 2];
        i32 temp_32_2 = (lbuf[6 * i + 3] << 16) | (lbuf[4 * i + 4] << 8) | lbuf[6 * i + 5];
        if (temp_32_1 & 0x800000)
        {
          temp_32_1 |= 0x7F000000;
        }
        if (temp_32_2 & 0x800000)
        {
          temp_32_2 |= 0x7F000000;
        }
        buffer[i] = cf32((f32)temp_32_2 / scaler, (f32)temp_32_1 / scaler);
      }
    }
    else
    {
      for (i32 i = 0; i < amount; i++)
      {
        i32 temp_32_1 = (lbuf[6 * i + 2] << 16) | (lbuf[6 * i + 1] << 8) | lbuf[6 * i];
        i32 temp_32_2 = (lbuf[6 * i + 5] << 16) | (lbuf[6 * i + 4] << 8) | lbuf[6 * i + 3];
        if (temp_32_1 & 0x800000)
        {
          temp_32_1 |= 0xFF000000;
        }
        if (temp_32_2 & 0x800000)
        {
          temp_32_2 |= 0xFF000000;
        }
        buffer[i] = cf32((f32)temp_32_2 / scaler, (f32)temp_32_1 / scaler);
      }
    }
    return;
  }

  if (fd->container == "int32")
  {
    auto* const lbuf = make_vla(u8, 8 * amount);
    fread_chk(lbuf, 4, 2 * amount, theFile);
    if (fd->byteOrder == "MSB")
    {
      for (i32 i = 0; i < amount; i++)
      {
        i32 temp_32_1 = (lbuf[8 * i] << 24) | (lbuf[8 * i + 1] << 16) | (lbuf[8 * i + 2] << 8) | lbuf[8 * i + 3];
        i32 temp_32_2 = (lbuf[8 * i + 4] << 24) | (lbuf[8 * i + 5] << 16) | (lbuf[8 * i + 6] << 8) | lbuf[8 * i + 7];
        buffer[i] = cf32((f32)temp_32_2 / scaler, (f32)temp_32_1 / scaler);
      }
    }
    else
    {
      for (i32 i = 0; i < amount; i++)
      {
        i32 temp_32_1 = (lbuf[8 * i + 3] << 24) | (lbuf[8 * i + 2] << 16) | (lbuf[8 * i + 1] << 8) | lbuf[8 * i];
        i32 temp_32_2 = (lbuf[8 * i + 7] << 24) | (lbuf[8 * i + 6] << 16) | (lbuf[8 * i + 5] << 8) | lbuf[8 * i + 4];
        buffer[i] = cf32((f32)temp_32_2 / scaler, (f32)temp_32_1 / scaler);
      }
    }
    return;
  }

  if (fd->container == "float32")
  {
    auto* const lbuf = make_vla(u8, 8 * amount);
    fread_chk(lbuf, 4, 2 * amount, theFile);
    if (fd->byteOrder == "MSB")
    {
      for (i32 i = 0; i < amount; i++)
      {
        UCnv c1, c2;
        c1.int32Data = (lbuf[8 * i] << 24) | (lbuf[8 * i + 1] << 16) | (lbuf[8 * i + 2] << 8) | lbuf[8 * i + 3];
        c2.int32Data = (lbuf[8 * i + 4] << 24) | (lbuf[8 * i + 5] << 16) | (lbuf[8 * i + 6] << 8) | lbuf[8 * i + 7];
        buffer[i] = cf32(c1.floatData, c2.floatData);
      }
    }
    else
    {
      for (i32 i = 0; i < amount; i++)
      {
        UCnv c1, c2;
        c1.int32Data = (lbuf[8 * i + 3] << 24) | (lbuf[8 * i + 2] << 16) | (lbuf[8 * i + 1] << 8) | lbuf[8 * i];
        c2.int32Data = (lbuf[8 * i + 7] << 24) | (lbuf[8 * i + 6] << 16) | (lbuf[8 * i + 5] << 8) | lbuf[8 * i + 4];
        buffer[i] = cf32(c1.floatData, c2.floatData);
      }
    }
    return;
  }
}

void XmlReader::readElements_I(FILE* theFile, const std::span<cf32>& oBuffer)
{
  cf32* const buffer = oBuffer.data();
  const i32 amount = (i32)oBuffer.size();

  i32 nrBits = fd->bitsperChannel;
  f32 scaler = f32(shift(nrBits));

  if (fd->container == "int8")
  {
    auto* const lbuf = make_vla(u8, amount);
    fread_chk(lbuf, 1, amount, theFile);
    for (i32 i = 0; i < amount; i++)
    {
      buffer[i] = cf32((i8)lbuf[i] / 127.0, 0);
    }
    return;
  }

  if (fd->container == "uint8")
  {
    auto* const lbuf = make_vla(u8, amount);
    fread_chk(lbuf, 1, amount, theFile);
    for (i32 i = 0; i < amount; i++)
    {
      buffer[i] = cf32(mapTable[lbuf[i]], 0);
    }
    return;
  }

  if (fd->container == "int16")
  {
    auto* const lbuf = make_vla(u8, 2 * amount);
    fread_chk(lbuf, 2, amount, theFile);
    if (fd->byteOrder == "MSB")
    {
      for (i32 i = 0; i < amount; i++)
      {
        i16 temp_16_1 = (lbuf[2 * i] << 8) | lbuf[2 * i + 1];
        buffer[i] = cf32((f32)temp_16_1 / scaler, 0);
      }
    }
    else
    {
      for (i32 i = 0; i < amount; i++)
      {
        i16 temp_16_1 = (lbuf[2 * i + 1] << 8) | lbuf[2 * i];
        buffer[i] = cf32((f32)temp_16_1 / scaler, 0);
      }
    }
    return;
  }

  if (fd->container == "int24")
  {
    auto* const lbuf = make_vla(u8, 3 * amount);
    fread_chk(lbuf, 3, amount, theFile);
    if (fd->byteOrder == "MSB")
    {
      for (i32 i = 0; i < amount; i++)
      {
        i32 temp_32_1 = (lbuf[3 * i] << 16) | (lbuf[3 * i + 1] << 8) | lbuf[3 * i + 2];
        if (temp_32_1 & 0x800000)
        {
          temp_32_1 |= 0xFF000000;
        }
        buffer[i] = cf32((f32)temp_32_1 / scaler, 0);
      }
    }
    else
    {
      for (i32 i = 0; i < amount; i++)
      {
        i32 temp_32_1 = (lbuf[3 * i + 2] << 16) | (lbuf[3 * i + 1] << 8) | lbuf[3 * i];
        if (temp_32_1 & 0x800000)
        {
          temp_32_1 |= 0xFF000000;
        }
        buffer[i] = cf32((f32)temp_32_1 / scaler, 0);
      }
    }
    return;
  }

  if (fd->container == "int32")
  {
    auto* const lbuf = make_vla(u8, 4 * amount);
    fread_chk(lbuf, 4, amount, theFile);
    if (fd->byteOrder == "MSB")
    {
      for (i32 i = 0; i < amount; i++)
      {
        i32 temp_32_1 = (lbuf[4 * i] << 24) | (lbuf[4 * i + 1] << 16) | (lbuf[4 * i + 2] << 8) | lbuf[4 * i + 3];
        buffer[i] = cf32((f32)temp_32_1 / scaler, 0);
      }
    }
    else
    {
      for (i32 i = 0; i < amount; i++)
      {
        i32 temp_32_1 = (lbuf[4 * i + 3] << 24) | (lbuf[4 * i + 2] << 16) | (lbuf[4 * i + 1] << 8) | lbuf[4 * i];
        buffer[i] = cf32((f32)temp_32_1 / scaler, 0);
      }
    }
    return;
  }

  if (fd->container == "float32")
  {
    auto* const lbuf = make_vla(u8, 4 * amount);
    fread_chk(lbuf, 4, amount, theFile);
    if (fd->byteOrder == "MSB")
    {
      for (i32 i = 0; i < amount; i++)
      {
        UCnv c;
        c.int32Data = (lbuf[4 * i] << 24) | (lbuf[4 * i + 1] << 16) | (lbuf[4 * i + 2] << 8) | lbuf[4 * i + 3];
        buffer[i] = cf32(c.floatData, 0);
      }
    }
    else
    {
      for (i32 i = 0; i < amount; i++)
      {
        UCnv c;
        c.int32Data = (lbuf[4 * i + 3] << 24) | (lbuf[4 * i + 2] << 16) | (lbuf[4 * i + 1] << 8) | lbuf[4 * i];
        buffer[i] = cf32(c.floatData, 0);
      }
    }
    return;
  }
}

void XmlReader::readElements_Q(FILE* theFile, const std::span<cf32>& oBuffer)
{
  cf32* const buffer = oBuffer.data();
  const i32 amount = (i32)oBuffer.size();

  i32 nrBits = fd->bitsperChannel;
  f32 scaler = f32(shift(nrBits));

  if (fd->container == "int8")
  {
    auto* const lbuf = make_vla(u8, amount);
    fread_chk(lbuf, 1, amount, theFile);
    for (i32 i = 0; i < amount; i++)
    {
      buffer[i] = cf32(127.0, ((i8)lbuf[i] / 127.0));
    }
    return;
  }

  if (fd->container == "uint8")
  {
    auto* const lbuf = make_vla(u8, amount);
    fread_chk(lbuf, 1, amount, theFile);
    for (i32 i = 0; i < amount; i++)
    {
      buffer[i] = cf32(0, mapTable[lbuf[i]]);
    }
    return;
  }

  if (fd->container == "int16")
  {
    auto* const lbuf = make_vla(u8, 2 * amount);
    fread_chk(lbuf, 2, amount, theFile);
    if (fd->byteOrder == "MSB")
    {
      for (i32 i = 0; i < amount; i++)
      {
        i16 temp_16_1 = (lbuf[2 * i] << 8) | lbuf[2 * i + 1];
        buffer[i] = cf32(0, (f32)temp_16_1 / scaler);
      }
    }
    else
    {
      for (i32 i = 0; i < amount; i++)
      {
        i16 temp_16_1 = (lbuf[2 * i + 1] << 8) | lbuf[2 * i];
        buffer[i] = cf32(0, (f32)temp_16_1 / scaler);
      }
    }
    return;
  }

  if (fd->container == "int24")
  {
    auto* const lbuf = make_vla(u8, 3 * amount);
    fread_chk(lbuf, 3, amount, theFile);
    if (fd->byteOrder == "MSB")
    {
      for (i32 i = 0; i < amount; i++)
      {
        i32 temp_32_1 = (lbuf[3 * i] << 16) | (lbuf[3 * i + 1] << 8) | lbuf[3 * i + 2];
        if (temp_32_1 & 0x800000)
        {
          temp_32_1 |= 0xFF000000;
        }
        buffer[i] = cf32(0, (f32)temp_32_1 / scaler);
      }
    }
    else
    {
      for (i32 i = 0; i < amount; i++)
      {
        i32 temp_32_1 = (lbuf[3 * i + 2] << 16) | (lbuf[3 * i + 1] << 8) | lbuf[3 * i];
        if (temp_32_1 & 0x800000)
        {
          temp_32_1 |= 0xFF000000;
        }
        buffer[i] = cf32(0, (f32)temp_32_1 / scaler);
      }
    }
    return;
  }

  if (fd->container == "int32")
  {
    auto* const lbuf = make_vla(u8, 4 * amount);
    fread_chk(lbuf, 4, amount, theFile);
    if (fd->byteOrder == "MSB")
    {
      for (i32 i = 0; i < amount; i++)
      {
        i32 temp_32_1 = (lbuf[4 * i] << 24) | (lbuf[4 * i + 1] << 16) | (lbuf[4 * i + 2] << 8) | lbuf[4 * i + 3];
        buffer[i] = cf32(0, (f32)temp_32_1 / scaler);
      }
    }
    else
    {
      for (i32 i = 0; i < amount; i++)
      {
        i32 temp_32_1 = (lbuf[4 * i + 3] << 24) | (lbuf[4 * i + 2] << 16) | (lbuf[4 * i + 1] << 8) | lbuf[4 * i];
        buffer[i] = cf32(0, (f32)temp_32_1 / scaler);
      }
    }
    return;
  }

  if (fd->container == "float32")
  {
    auto* const lbuf = make_vla(u8, 4 * amount);
    fread_chk(lbuf, 4, amount, theFile);
    if (fd->byteOrder == "MSB")
    {
      for (i32 i = 0; i < amount; i++)
      {
        UCnv c;
        c.int32Data = (lbuf[4 * i] << 24) | (lbuf[4 * i + 1] << 16) | (lbuf[4 * i + 2] << 8) | lbuf[4 * i + 3];
        buffer[i] = cf32(0, c.floatData);
      }
    }
    else
    {
      for (i32 i = 0; i < amount; i++)
      {
        UCnv c;
        c.int32Data = (lbuf[4 * i + 3] << 24) | (lbuf[4 * i + 2] << 16) | (lbuf[4 * i + 1] << 8) | lbuf[4 * i];
        buffer[i] = cf32(0, c.floatData);
      }
    }
    return;
  }
}
