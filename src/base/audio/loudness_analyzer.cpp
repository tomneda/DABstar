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

#include "loudness_analyzer.h"
#include <algorithm>
#include <cmath>
#include <numbers>

void LoudnessAnalyzer::set_sample_rate(const i32 iSampleRate)
{
  const f64 fs = (f64)std::max(iSampleRate, 8000);

  // K-weighting filter coefficients for arbitrary sample rates (ITU-R BS.1770, derivation as used in libebur128)
  {
    constexpr f64 f0 = 1681.974450955533;
    constexpr f64 G  = 3.999843853973347;
    constexpr f64 Q  = 0.7071752369554196;
    const f64 K  = std::tan(std::numbers::pi * f0 / fs);
    const f64 Vh = std::pow(10.0, G / 20.0);
    const f64 Vb = std::pow(Vh, 0.4996667741545416);
    const f64 a0 = 1.0 + K / Q + K * K;
    mShelf.b0 = (Vh + Vb * K / Q + K * K) / a0;
    mShelf.b1 = 2.0 * (K * K - Vh) / a0;
    mShelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
    mShelf.a1 = 2.0 * (K * K - 1.0) / a0;
    mShelf.a2 = (1.0 - K / Q + K * K) / a0;
  }
  {
    constexpr f64 f0 = 38.13547087602444;
    constexpr f64 Q  = 0.5003270373238773;
    const f64 K  = std::tan(std::numbers::pi * f0 / fs);
    const f64 a0 = 1.0 + K / Q + K * K;
    mHighPass.b0 = 1.0;
    mHighPass.b1 = -2.0;
    mHighPass.b2 = 1.0;
    mHighPass.a1 = 2.0 * (K * K - 1.0) / a0;
    mHighPass.a2 = (1.0 - K / Q + K * K) / a0;
  }

  mBlockSize = std::max(1, (i32)fs / cNumBlocksPerSecond);
  reset();
}

void LoudnessAnalyzer::reset()
{
  mShelfState = {};
  mHighPassState = {};
  mBlockSampleCnt = 0;
  mBlockSumSqK = 0.0;
  mBlockSumLL = 0.0;
  mBlockSumRR = 0.0;
  mBlockSumLR = 0.0;
  mBlockMeanSq = {};
  mBlockWriteIdx = 0;
  mNumBlocksFilled = 0;
  mSmoothLL = 0.0;
  mSmoothRR = 0.0;
  mSmoothLR = 0.0;
  mCorrelationInitialized = false;
  mShortTermLoudness = cLoudnessInvalid;
  mMomentaryLoudness = cLoudnessInvalid;
  mCorrelation = cCorrelationInvalid;
}

f32 LoudnessAnalyzer::_mean_square_to_loudness(const f64 iMeanSq)
{
  // ITU-R BS.1770: L = -0.691 + 10 * log10(sum of the channel mean squares) LUFS
  // the -0.691 dB compensates the gain of the K-weighting filter at 1 kHz, so a stereo 1 kHz sine with x dBFS shows x LUFS
  const f32 loudness = (iMeanSq > 0.0 ? (f32)(-0.691 + 10.0 * std::log10(iMeanSq)) : cLoudnessInvalid);
  return (loudness >= cAbsoluteGateLufs ? loudness : cLoudnessInvalid);
}

f64 LoudnessAnalyzer::_apply_biquad(const SBiquad& iCoef, SBiquadState& ioState, const f64 iX)
{
  // transposed direct form II
  const f64 y = iCoef.b0 * iX + ioState.z1;
  ioState.z1 = iCoef.b1 * iX - iCoef.a1 * y + ioState.z2;
  ioState.z2 = iCoef.b2 * iX - iCoef.a2 * y;
  return y;
}

void LoudnessAnalyzer::process(const std::span<const i16>& iData)
{
  constexpr f64 cNorm = 1.0 / 32768.0;
  const usize numSamples = iData.size() & ~(usize)1; // only full stereo pairs

  for (usize idx = 0; idx < numSamples; idx += 2)
  {
    const f64 left  = (f64)iData[idx + 0] * cNorm;
    const f64 right = (f64)iData[idx + 1] * cNorm;

    const f64 leftK  = _apply_biquad(mHighPass, mHighPassState[0], _apply_biquad(mShelf, mShelfState[0], left));
    const f64 rightK = _apply_biquad(mHighPass, mHighPassState[1], _apply_biquad(mShelf, mShelfState[1], right));

    mBlockSumSqK += leftK * leftK + rightK * rightK;
    mBlockSumLL += left * left;
    mBlockSumRR += right * right;
    mBlockSumLR += left * right;

    if (++mBlockSampleCnt >= mBlockSize)
    {
      _finish_block();
    }
  }
}

void LoudnessAnalyzer::_finish_block()
{
  const f64 n = (f64)mBlockSampleCnt;

  // short-term loudness
  mBlockMeanSq[mBlockWriteIdx] = mBlockSumSqK / n;
  mBlockWriteIdx = (mBlockWriteIdx + 1) % cNumShortTermBlocks;
  mNumBlocksFilled = std::min(mNumBlocksFilled + 1, cNumShortTermBlocks);

  f64 sumMeanSq = 0.0;
  for (i32 i = 0; i < mNumBlocksFilled; ++i)
  {
    sumMeanSq += mBlockMeanSq[i];
  }
  mShortTermLoudness = _mean_square_to_loudness(sumMeanSq / (f64)mNumBlocksFilled);

  // momentary loudness (the newest blocks before the write index)
  const i32 numMomentaryBlocks = std::min(mNumBlocksFilled, cNumMomentaryBlocks);
  f64 sumMomentaryMeanSq = 0.0;
  for (i32 i = 1; i <= numMomentaryBlocks; ++i)
  {
    sumMomentaryMeanSq += mBlockMeanSq[(mBlockWriteIdx - i + cNumShortTermBlocks) % cNumShortTermBlocks];
  }
  mMomentaryLoudness = _mean_square_to_loudness(sumMomentaryMeanSq / (f64)numMomentaryBlocks);

  // stereo correlation
  const f64 ll = mBlockSumLL / n;
  const f64 rr = mBlockSumRR / n;
  const f64 lr = mBlockSumLR / n;

  if (mCorrelationInitialized)
  {
    mSmoothLL += cCorrelationAlpha * (ll - mSmoothLL);
    mSmoothRR += cCorrelationAlpha * (rr - mSmoothRR);
    mSmoothLR += cCorrelationAlpha * (lr - mSmoothLR);
  }
  else
  {
    mSmoothLL = ll;
    mSmoothRR = rr;
    mSmoothLR = lr;
    mCorrelationInitialized = true;
  }

  if (mSmoothLL > cCorrelationMinPow && mSmoothRR > cCorrelationMinPow)
  {
    mCorrelation = (f32)std::clamp<f64>(mSmoothLR / std::sqrt(mSmoothLL * mSmoothRR), -1.0, 1.0);
  }
  else
  {
    mCorrelation = cCorrelationInvalid;
  }

  mBlockSampleCnt = 0;
  mBlockSumSqK = 0.0;
  mBlockSumLL = 0.0;
  mBlockSumRR = 0.0;
  mBlockSumLR = 0.0;
}

f32 LoudnessAnalyzer::get_short_term_loudness() const
{
  return mShortTermLoudness;
}

f32 LoudnessAnalyzer::get_momentary_loudness() const
{
  return mMomentaryLoudness;
}

f32 LoudnessAnalyzer::get_correlation() const
{
  return mCorrelation;
}
