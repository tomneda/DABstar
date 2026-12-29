/*
 *    Copyright (C) 2013 .. 2017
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
#

#pragma once

#include "dab_constants.h"
#include "ringbuffer.h"
#include <QVector>
#include <QSharedPointer>
#include <QMutex>
#include <span>
#include <vector>

class DabRadio;
class ServiceDataSink;
class Backend;

// One sub-channel stream of an ETI frame (MST data is already decoded and without energy dispersal)
struct SEtiSubChannel
{
  i32 subChId;     // SCID
  i32 startAddr;   // SAD in CUs
  std::span<const u8> data; // size in bytes (STL * 8)
};

class MscHandler
{
public:
  MscHandler(DabRadio*, RingBuffer<u8>*);
  ~MscHandler();

  void process_block(const std::vector<i16>& iSoftBits, i32 iBlockNr);
  void process_eti_frame(const std::vector<SEtiSubChannel>& iSubChannels);
  bool set_channel(const SDescriptorType* d, RingBuffer<i16>* ipoAudioBuffer, RingBuffer<u8>* ipoDataBuffer, EProcessFlag iProcessFlag,
                   ServiceDataSink* ipSink = nullptr);
  void reset_channel();
  void stop_service(i32 iSubChId, EProcessFlag iProcessFlag);
  void stop_all_services(bool iKeepGlobalServices = false);
  bool is_service_running(i32 iSubChId, EProcessFlag iProcessFlag) const;

private:
  DabRadio* const mpRadioInterface;
  RingBuffer<u8>* const mpFrameBuffer;

  mutable QMutex mMutex;
  QVector<QSharedPointer<Backend>> mBackendList;
  std::vector<i16> mCifVector;
  i16 mCifCount = 0;
  i16 mBlkCount = 0;
  i16 mBlockCount = 0;

  void processMsc(i32 n);
};



