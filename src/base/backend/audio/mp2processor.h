/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/******************************************************************************
** kjmp2 -- a minimal MPEG-1 Audio Layer II decoder library                  **
*******************************************************************************
** Copyright (C) 2006 Martin J. Fiedler <martin.fiedler@gmx.net>             **
**                                                                           **
** This software is provided 'as-is', without any express or implied         **
** warranty. In no event will the authors be held liable for any damages     **
** arising from the use of this software.                                    **
**                                                                           **
** Permission is granted to anyone to use this software for any purpose,     **
** including commercial applications, and to alter it and redistribute it    **
** freely, subject to the following restrictions:                            **
**   1. The origin of this software must not be misrepresented; you must not **
**      claim that you wrote the original software. If you use this software **
**      in a product, an acknowledgment in the product documentation would   **
**      be appreciated but is not required.                                  **
**   2. Altered source versions must be plainly marked as such, and must not **
**      be misrepresented as being the original software.                    **
**   3. This notice may not be removed or altered from any source            **
**      distribution.                                                        **
******************************************************************************/

/*
 * This software is a rewrite of the original kjmp2 software,
 * Rewriting in the form of a class for use in the sdr-j DAB/DAB+ receiver
 * all rights remain where they belong
 */

#pragma once

#include "frame_processor.h"
#include "ringbuffer.h"
#include "pad_handler.h"

#define KJMP2_MAX_FRAME_SIZE    1440  // the maximum size of a frame
#define KJMP2_SAMPLES_PER_FRAME 1152  // the number of samples per frame

// quantizer specification structure
struct SQuantizerSpec
{
  i32 nlevels;
  u8 grouping;
  u8 cw_bits;
};

class DabRadio;
class ServiceDataSink;

class Mp2Processor : public QObject, public FrameProcessor
{
Q_OBJECT
public:
  Mp2Processor(DabRadio*, i16, RingBuffer<i16>*, RingBuffer<u8>*, ServiceDataSink* ipSink = nullptr); // no audio decoding if ipSink is set
  ~Mp2Processor() override;
  void add_to_frame(const std::vector<u8>&) override;

private:
  DabRadio* myRadioInterface;
  ServiceDataSink* const mpSink;
  i16 bitRate;
  PadHandler my_padhandler;
  RingBuffer<i16>* const audioBuffer;
  RingBuffer<u8>* const frameBuffer;
  i32 sampleRate;
  i16 V[2][1024];
  i16 Voffs;
  i16 N[64][32];
  SQuantizerSpec* allocation[2][32];
  i32 scfsi[2][32];
  i32 scalefactor[2][32][3];
  i32 sample[2][32][3];
  i32 U[512];

  i32 bit_window;
  i32 bits_in_window;
  const u8* frame_pos;
  std::vector<u8> MP2frame;
  enum class ESyncState { SearchingForSync, GetSampleRate, GetData };

  ESyncState MP2SyncState = ESyncState::SearchingForSync;
  i16 MP2framesize;
  i16 MP2headerCount;
  i16 MP2bitCount;
  i16 numberofFrames;
  i16 errorFrames;
  bool mDrcPresent = false; // DRC data are signalled in the F-PAD of the last frame
  static constexpr i32 cMinDrcFrames = 10; // the F-PAD has no error protection, so some frames in a row are needed to report DRC to mpSink
  i32 mNumDrcFrames = 0;

  i32 _get_mp2_sample_rate(const std::vector<u8>& iFrame);
  i32 _mp2_decode_frame(const std::vector<u8>& iFrame, i16*);
  void _set_sample_rate(i32);
  SQuantizerSpec* _read_allocation(i32, i32);
  void _read_samples(SQuantizerSpec*, i32 iScalefactor, i32* opSamples);
  i32 _get_bits(i32);
  void _add_bit_to_mp2(std::vector<u8>&, u8, i16);
  void _process_pad_data(const std::vector<u8>& iBits);
  void _report_drc_to_sink(bool iFrameValid);
  bool _is_audio_discarded() const;
  [[nodiscard]] i32 _get_bit_pos(const std::vector<u8>& iFrame) const; // number of bits of the frame read so far
  [[nodiscard]] static bool _check_frame_crc(const std::vector<u8>& iFrame, i32 iEndBitPos);

signals:
  void signal_show_frameErrors(i32);
  void signal_new_audio(i32, u32, u32);
  void signal_new_mp2_frame();
  void signal_is_stereo(bool);
};

