/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C) 2014 .. 2017
 *    Jan van Katwijk (J.vanKatwijk@gmail.com)
 *    Lazy Chair Computing
 *
 *    This file is part of the Qt-DAB.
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

#include "ringbuffer.h"
#include "backend_driver.h"
#include "backend_deconvolver.h"
#include <span>
#include <vector>
#ifdef  __THREADED_BACKEND__
  #include <QSemaphore>
  #include <QThread>
  #include <atomic>
#endif

#define  NUMBER_SLOTS  25

class DabRadio;
class ServiceDataSink;

#ifdef  __THREADED_BACKEND__
class Backend : public QThread
{
#else

class Backend : public FrameRedecoder
{
#endif

public:
  Backend(DabRadio* ipRI, const SDescriptorType* ipDescType, RingBuffer<i16>* ipoAudiobuffer, RingBuffer<u8>* ipoDatabuffer, RingBuffer<u8>* frameBuffer, EProcessFlag iProcessFlag,
          ServiceDataSink* ipSink = nullptr);
  ~Backend();

  i32 process(const std::span<const i16>& iV);
  void process_eti(const std::span<const u8>& iData); // already decoded sub-channel data of one CIF from an ETI frame
  void stop_running();

  // FrameRedecoder: the soft bits of the last frames are kept
  bool redecodeFrame(i32 age, const u8 *known, u8 *bytes);

  // we need sometimes to access the key parameters for decoding
  u32 serviceId;
  i32 CuStartAddr;
  i32 CuSize;
  bool shortForm;
  i32 protLevel;
  i32 bitRate;
  i32 subChId;
  // QString serviceName;
  EProcessFlag processFlag;

private:
  BackendDeconvolver deconvolver;
  std::vector<u8> outV;
  BackendDriver driver;
#ifdef  __THREADED_BACKEND__
  void run();
  std::atomic<bool> running;
  QSemaphore freeSlots;
  QSemaphore usedSlots;
  std::vector<i16> theData[NUMBER_SLOTS];
  i32 nextIn;
  i32 nextOut;
#endif
  void _process_segment(const i16* iData);
  DabRadio* radioInterface;
  bool etiSizeWarned = false;

  i32 fragmentSize;
  std::vector<std::vector<i16>> interleaveData;
  std::vector<i16> tempX;
  i32 countforInterleaver;
  i32 interleaverIndex;
  std::vector<u8> disperseVector;

  // Input of the Viterbi decoder of the last frames (a DAB+ superframe
  // has 5), for redecodeFrame()
  static const int historyFrames = 5;
  std::vector<i16> history[historyFrames];
  i32 historyNext = 0;
  i32 historyCount = 0;
  std::vector<i8> knownBits;
  std::vector<u8> redecodedBits;
  bool driver_exist = false;
};
