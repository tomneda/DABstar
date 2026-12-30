/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C) 2013 .. 2020
 *    Jan van Katwijk (J.vanKatwijk@gmail.com)
 *    Lazy Chair Computing
 *
 *    This file is part of Qt-DAB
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

#include "viterbi_spiral.h"
#include "fib_decoder_if.h"
#include <QObject>
#include <span>
#include <vector>
#include <atomic>

class DabRadio;
class DabParams;

class FicDecoder : public QObject
{
  Q_OBJECT
public:
  explicit FicDecoder(DabRadio* iMr);
  ~FicDecoder() override = default;

  void process_block(const std::vector<i16>& iOfdmSoftBits, const i32 iOfdmSymbIdx);
  void process_eti_fic(const std::span<const u8>& iFibBytes); // already decoded FIBs from an ETI frame (32 bytes each)
  void stop();
  void restart();
  void get_fib_bits(u8*, bool*);
  i32  get_fic_decode_ratio_percent() const;
  void reset_fic_decode_success_ratio() { mFicDecodeSuccessRatio = 0; };
  void start_fic_dump(FILE*);
  void stop_fic_dump();

  struct SFibCounts
  {
    i64 total = 0;
    i64 faulty = 0; // with CRC error
  };

  // number of FIBs since the last reset
  SFibCounts get_fib_counts() const { return { mFibCount.load(), mFaultyFibCount.load() }; }
  void reset_fib_counts() { mFibCount = 0; mFaultyFibCount = 0; }

  // The FIBs are not counted until the frame after the first valid FIB, as there is no (correct) synchronization before and
  // the averages of the OFDM decoder have to swing-in. Only allowed if the DAB processor is stopped.
  void wait_for_sync() { mIsWaitingForSync = true; mHasValidFib = false; }
  [[nodiscard]] bool is_waiting_for_sync() const { return mIsWaitingForSync; }

  IFibDecoder* get_fib_decoder() { return mpFibDecoder.get(); };

private:
  std::unique_ptr<IFibDecoder> mpFibDecoder;
  static constexpr i32 cViterbiBlockSize = 3072 + 24; // with punctation data
  ViterbiSpiral mViterbi{ cFicSizeVitOut };
  std::array<std::byte, cFicPerFrame * cFicSizeVitOut> mFibBitsEntireFrame;
  std::array<std::byte, cFicSizeVitOut> mPRBS;
  std::array<i16, cFicSizeVitIn> mFicViterbiSoftInput;
  std::array<u8, cViterbiBlockSize> mPunctureTable{false}; // TODO: mViterbiBlockAddresses would be a substitute for this but still needed for BER measurement
  std::vector<i16*> mViterbiBlockAddresses; // this holds the addresses of mViterbiBlock where non-punctured data is stored
  alignas(16) std::array<i16, cViterbiBlockSize> mViterbiBlock{0}; // Viterbi input buffer with punctuation, aligned for the SIMD access
  std::array<bool, 4> mFicValid{false};
  std::atomic<i64> mFibCount = 0;
  std::atomic<i64> mFaultyFibCount = 0;
  bool mIsWaitingForSync = false; // only used in the DAB processor thread while it is running
  bool mHasValidFib = false;
  i16 mIndex = 0;
  i16 mFicIdx = 0;
  i32 mFicBlock = 0;
  i32 mFicErrors = 0;
  i32 mFicBits = 0;
  i32 mFicDecodeSuccessRatio = 0;   // Saturating up/down-counter in range [0, 10] corresponding to the number of FICs with correct CRC
  std::atomic<bool> mIsRunning{false};
  std::atomic<FILE*> mpFicDump{nullptr};

  void _process_fic_input(i16 iFicIdx, bool& oFicValid);
  void _dump_fib_to_file(const std::byte* ipOneFibBits) const;
  void _process_one_fib(const std::array<std::byte, cFibSizeVitOut>& iOneFib, i16 iFicIdx, bool& ioFicValid);

signals:
  void signal_fic_status(i32, f32);
};


