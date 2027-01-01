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

// Handling superframes for DAB+ and delivering frames into the ffmpeg or faad decoding library

#include "dab_constants.h"
#include "frame_processor.h"
#include "firecode_checker.h"
#include "reed_solomon.h"
#include "pad_handler.h"
#include "frame_processor.h"
#include <QObject>
#include <span>
#include <vector>
#include <memory>

#ifdef  __WITH_FDK_AAC__
#include "fdk_aac.h"
#else
#include "faad_decoder.h"
#endif

class DabRadio;
class ServiceDataSink;

class Mp4Processor : public QObject, public FrameProcessor
{
Q_OBJECT
public:
  Mp4Processor(DabRadio*, i16, RingBuffer<i16>*, RingBuffer<u8>*, ServiceDataSink* ipSink = nullptr); // no audio decoding if ipSink is set
  ~Mp4Processor() override = default;

  void add_to_frame(const std::vector<u8>&) override;
  void SetFrameRedecoder(FrameRedecoder *redecoder) { this->redecoder = redecoder; }

private:
  DabRadio* const mpRadioInterface;
  ServiceDataSink* const mpSink;
  PadHandler mPadhandler;
  i16 const mBitRate;
  RingBuffer<u8>* const mpFrameBuffer;
  const i16 mRsDims;
  ReedSolomon mRsDecoder;
  SStreamParms streamParameters;

  i16 mBlockFillIndex = 0;
  i16 mBlocksInBuffer = 0;
  i16 mFrameCount = 0;
  i16 mFrameErrors = 0;
  i16 mRsErrors = 0;
  i16 mCrcErrors = 0;
  i16 mAacErrors = 0;
  i16 mAacFrames = 0;
  i16 mSuccessFrames = 0;
  i32 mGoodFrames = 0;
  i32 mTotalCorrections = 0;
  i32 mSumFrameCount = 0;
  i32 mSumFrameErrors = 0;
  i32 mSumFcErrors = 0;
  i32 mSumRsErrors = 0;
  i32 mSumCorrections = 0;
  i32 mSumCrcErrors = 0;
  i32 mSum_good_crcs = 0;
  i32 mSumFcCorrections = 0;
  i32 mNumAUs = 0;

  std::vector<u8> mFrameByteVec;
  std::vector<u8> mOutVec;
  std::array<i16, 10> mAuStartArr;
  FirecodeChecker mFireCode;

  // Iterative decoding: a superframe with uncorrectable RS codewords is
  // decoded again by the Viterbi decoder, with the bytes of the correct
  // codewords as known bits
  FrameRedecoder *redecoder = nullptr;
  // Logical frames since the last superframe with a correct fire code,
  // -1 before the first one or when the alignment is lost
  i32 frames_since_sync = -1;
  i32 sync_frames = 0;
  i32 mSyncAttempts = 0; // failed attempts since the last valid superframe, used to count lost superframes for mpSink
  std::vector<bool> codeword_ok;
  std::vector<u8> known_bytes;
  void Redecode(i32& total_corr_count, i32& uncorr_errors);

  // statistics of the iterative decoding for the GUI, collected over cNumIterStatSuperFrames superframes
  static constexpr i32 cNumIterStatSuperFrames = 25; // about 3 s
  i32 mIterStatSuperFrames = 0;
  i32 mIterStatUncorrBefore = 0;   // uncorrectable RS codewords after the first Viterbi pass
  i32 mIterStatUncorrAfter = 0;    // uncorrectable RS codewords after the iterative decoding
  void _update_iterative_decoding_statistics(i32 iUncorrBefore, i32 iUncorrAfter);

#ifdef  __WITH_FDK_AAC__
  std::unique_ptr<FdkAAC> mpAacDecoder;

  // Only with mpSink: the DRC metadata can only be found by decoding the audio. To keep this fast, the decoder is deleted if DRC was
  // found or after cMaxDrcSuperFrames.
  static constexpr i32 cMaxDrcSuperFrames = 25; // 3 s (120 ms per super frame)
  std::unique_ptr<FdkAAC> mpDrcDetector;
  i32 mNumDrcSuperFrames = 0;
  void _update_drc_detector();
#else
  std::unique_ptr<FaadDecoder> mpAacDecoder;
#endif

  bool _check_reed_solomon_frame(bool aligned);
  void _process_reed_solomon_frame(const u8* ipFrameBytes, i16 iBase, i32& total_corr_count, i32& uncorr_errors, std::vector<bool> *codeword_ok = nullptr);
  void _process_super_frame();
  i32 _build_aac_stream(const SStreamParms* iSp, const std::span<const u8>& iAacFrame, std::vector<u8>& oFileBuffer) const;

signals:
  void signal_show_frame_errors(i32);
  void signal_show_rs_errors(i32);
  void signal_show_aac_errors(i32);
  void signal_is_stereo(bool);
  void signal_new_aac_frame();
  void signal_show_rs_corrections(i32, i32);
  void signal_show_iterative_decoding(i32 iNumCodewords, i32 iUncorrBefore, i32 iUncorrAfter);
};
