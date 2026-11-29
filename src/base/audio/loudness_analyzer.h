/*
 * Copyright (c) 2026 by Thomas Neder (https://github.com/tomneda)
 *
 * DABstar is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2 of the License, or any later version.
 *
 * DABstar is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along with DABstar. If not, write to the Free Software
 * Foundation, Inc. 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */
#pragma once

#include "glob_data_types.h"
#include <array>
#include <span>

// Evaluates on interleaved stereo i16 samples:
// - the short-term loudness (3 s window) in LUFS according to ITU-R BS.1770 / EBU R128 (K-weighted, ungated)
// - the momentary loudness (400 ms window) in LUFS
// - the stereo correlation (phase) coefficient in the range [-1..+1]
class LoudnessAnalyzer
{
public:
  static constexpr f32 cLoudnessInvalid = -100.0f; // returned if the loudness is below the absolute gate (silence)
  static constexpr f32 cCorrelationInvalid = -10.0f; // returned if the signal is too weak for a meaningful correlation

  void set_sample_rate(i32 iSampleRate);
  void reset();
  void process(const std::span<const i16>& iData); // interleaved stereo samples (L, R, L, R, ...)

  [[nodiscard]] f32 get_short_term_loudness() const;
  [[nodiscard]] f32 get_momentary_loudness() const;
  [[nodiscard]] f32 get_correlation() const;

private:
  static constexpr i32 cNumBlocksPerSecond = 10;      // 100 ms blocks
  static constexpr i32 cNumShortTermBlocks = 30;      // 3 s short-term window
  static constexpr i32 cNumMomentaryBlocks = 4;       // 400 ms momentary window
  static constexpr f32 cAbsoluteGateLufs   = -70.0f;  // below this value the loudness is shown as invalid
  static constexpr f64 cCorrelationAlpha   = 0.3;     // smoothing per 100 ms block (time constant ~300 ms)
  static constexpr f64 cCorrelationMinPow  = 1.0e-7;  // about -70 dBFS (normalized power), below no correlation is shown

  struct SBiquad
  {
    f64 b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
  };

  struct SBiquadState
  {
    f64 z1 = 0.0, z2 = 0.0;
  };

  SBiquad mShelf;    // stage 1 of the K-weighting filter (head related high shelf)
  SBiquad mHighPass; // stage 2 of the K-weighting filter (RLB high pass)
  std::array<SBiquadState, 2> mShelfState{};    // [left, right]
  std::array<SBiquadState, 2> mHighPassState{}; // [left, right]

  i32 mBlockSize = 4800;
  i32 mBlockSampleCnt = 0;
  f64 mBlockSumSqK = 0.0;  // sum of K-weighted squared samples of both channels in the current block
  f64 mBlockSumLL = 0.0;
  f64 mBlockSumRR = 0.0;
  f64 mBlockSumLR = 0.0;

  std::array<f64, cNumShortTermBlocks> mBlockMeanSq{}; // K-weighted mean square (sum of both channels) per block
  i32 mBlockWriteIdx = 0;
  i32 mNumBlocksFilled = 0;

  f64 mSmoothLL = 0.0;
  f64 mSmoothRR = 0.0;
  f64 mSmoothLR = 0.0;
  bool mCorrelationInitialized = false;

  f32 mShortTermLoudness = cLoudnessInvalid;
  f32 mMomentaryLoudness = cLoudnessInvalid;
  f32 mCorrelation = cCorrelationInvalid;

  static f32 _mean_square_to_loudness(f64 iMeanSq);
  static f64 _apply_biquad(const SBiquad& iCoef, SBiquadState& ioState, f64 iX);
  void _finish_block();
};
