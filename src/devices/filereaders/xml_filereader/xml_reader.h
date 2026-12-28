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
 *
 */
#pragma once

#include "dab_constants.h"
#include <QThread>
#include <QMessageBox>
#include <cstdio>
#include "file_pacer.h"
#include "ringbuffer.h"
#include <stdint.h>
#include <span>
#include <vector>
#include <atomic>
#ifdef HAVE_LIQUID
  #include <liquid/liquid.h>
#endif

class XmlFileReader;
class XmlDescriptor;

class XmlReader : public QThread
{
Q_OBJECT
public:
  XmlReader(XmlFileReader* mr, FILE* f, XmlDescriptor* fd, u32 filePointer, RingBuffer<cf32>* b);
  ~XmlReader() override;
  void stopReader();
  void jump_to_relative_position(i32 pos);
  FilePacer& get_pacer() { return mPacer; }

private:
  static constexpr i32 cMaxOutputBlockSize = 2048 + 10; // 1 ms of data, with some exaggerated samples for the resampler

  union UCnv // to avoid warnings "dereferencing type-punned pointer will break strict-aliasing rules"
  {
    i32 int32Data;
    f32 floatData;
  };

  FILE* file;
  XmlDescriptor* fd;
  u32 filePointer;
  RingBuffer<cf32>* sampleBuffer;
  XmlFileReader* parent;
  std::atomic<bool> running;
  std::atomic<i64> mSetNewFilePos = -1;
  FilePacer mPacer{running};
  void run() override;
  i32 readSamples(FILE* f, void(XmlReader::*)(FILE*, const std::span<cf32>&));
  void readElements_IQ(FILE* f, const std::span<cf32>& oBuffer);
  void readElements_QI(FILE* f, const std::span<cf32>& oBuffer);
  void readElements_I(FILE* f, const std::span<cf32>& oBuffer);
  void readElements_Q(FILE* f, const std::span<cf32>& oBuffer);
  f32 mapTable[256];

// for the conversion - if any
#ifdef HAVE_LIQUID
  resamp_crcf mLiquidResampler = nullptr;
#else
  i16 mapTable_int[2048];
  f32 mapTable_float[2048];
#endif
  i16 convBufferSize;
  std::vector<cf32> convBuffer;

signals:
  void signal_set_progress(i64, i64);
  void signal_file_looped();
};

