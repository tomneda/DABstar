/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C) 2020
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
 *
 *	Use the fdk-aac library.
 */
#pragma once
#ifdef  __WITH_FDK_AAC__

#include <QObject>
#include <span>
#include <vector>
#include <aacdecoder_lib.h>
#include "ringbuffer.h"


struct SStreamParms
{
  i32 dacRate;
  i32 sbrFlag;
  i32 psFlag;
  i32 aacChannelMode;
  i32 mpegSurround;
  i32 CoreChConfig;
  i32 CoreSrIndex;
  i32 ExtensionSrIndex;
};

class DabRadio;

// fdkAAC is an interface to the fdk-aac library, using the LOAS protocol
class FdkAAC : public QObject
{
  Q_OBJECT
public:
  FdkAAC(const DabRadio* ipDR, RingBuffer<i16>* ipBuffer); // no audio output if ipBuffer is null
  ~FdkAAC() override;

  i16 convert_mp4_to_pcm(const SStreamParms* iSP, const std::span<const u8>& iPacket);
  void conceal_lost_frame(i32 iNumSamples);
  [[nodiscard]] bool is_drc_present() const; // DRC metadata were found in the stream, state of the last decoded frame

private:
  RingBuffer<i16>* const mpAudioBuffer;
  bool mIsWorking = false;
  HANDLE_AACDECODER mAacHandle;
  i32 mLastAudioBufferFillSize = 0;
  u32 mLastSampleRate = 0;
  u32 mLastAudioFlags = 0;

signals:
  void signal_new_audio(i32, u32, u32);
};

#endif
