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

#include "audio_leveler.h"
#include <algorithm>
#include <cmath>
#include <limits>

AudioLeveler::AudioLeveler()
{
  set_sample_rate(48000);
}

void AudioLeveler::set_sample_rate(const i32 iSampleRate)
{
  mSampleRate = (f32)std::max(iSampleRate, 8000);
  mCeiling = 32767.0f * std::pow(10.0f, cCeilingDbfs / 20.0f);
  mLimiterReleaseCoef = std::exp(-1.0f / (cLimiterReleaseS * mSampleRate));
  mAnalyzer.set_sample_rate((i32)mSampleRate);
  reset();
}

void AudioLeveler::set_params(const SAudioLevelerParams& iParams)
{
  if (iParams.enabled && !mParams.enabled)
  {
    mFastStartRemainingS = cFastStartDurationS; // adapt quickly to the current service when switched on
  }
  mParams = iParams;
}

void AudioLeveler::reset()
{
  mAnalyzer.reset();
  mGainDb = 0.0f;
  mCurLinGain = 1.0f;
  mLimiterGain = 1.0f;
  mMeasuredTimeS = 0.0f;
  mFastStartRemainingS = cFastStartDurationS;
}

void AudioLeveler::_update_gain(const f32 iChunkTimeS)
{
  mMeasuredTimeS += iChunkTimeS;

  if (!mParams.enabled)
  {
    mGainDb = 0.0f;
    return;
  }

  const f32 lufs = mAnalyzer.get_short_term_loudness(); // cLoudnessInvalid is far below the gate
  const f32 momentaryLufs = mAnalyzer.get_momentary_loudness();

  // hold the gain on silence and on (speech) pauses, as the short-term window would otherwise slowly raise the gain
  const bool isGated = (momentaryLufs < cGateLufs || momentaryLufs < lufs + cRelativeGateLu);

  if (!isGated && lufs >= cGateLufs && mMeasuredTimeS >= cMinMeasureTimeS)
  {
    const f32 desiredGainDb = std::clamp(mParams.targetLufs - lufs, -mParams.maxCutDb, mParams.maxBoostDb);
    f32 tau = (mFastStartRemainingS > 0.0f ? cFastStartTauS : std::max(mParams.adaptTimeS, 0.1f));

    if (desiredGainDb < mGainDb)
    {
      tau /= cCutSpeedFactor;
    }

    const f32 alpha = 1.0f - std::exp(-iChunkTimeS / tau);
    mGainDb += alpha * (desiredGainDb - mGainDb);
    mFastStartRemainingS = std::max(mFastStartRemainingS - iChunkTimeS, 0.0f);
  }

  // the limits could have been changed meanwhile
  mGainDb = std::clamp(mGainDb, -mParams.maxCutDb, mParams.maxBoostDb);
}

void AudioLeveler::process(const std::span<i16>& ioData)
{
  const usize numPairs = ioData.size() / 2;

  if (numPairs == 0)
  {
    return;
  }

  mAnalyzer.process(std::span<const i16>(ioData.data(), numPairs * 2)); // measure the unleveled input
  _update_gain((f32)numPairs / mSampleRate);

  const f32 targetLinGain = (mGainDb == 0.0f ? 1.0f : std::pow(10.0f, mGainDb / 20.0f));

  if (targetLinGain == 1.0f && mCurLinGain == 1.0f && mLimiterGain == 1.0f)
  {
    return; // bypass, samples are left untouched
  }

  constexpr f32 cMinVal = (f32)std::numeric_limits<i16>::min();
  constexpr f32 cMaxVal = (f32)std::numeric_limits<i16>::max();
  const f32 gainStep = (targetLinGain - mCurLinGain) / (f32)numPairs; // linear ramp avoids zipper noise
  i16* const pData = ioData.data();

  for (usize n = 0; n < numPairs; ++n)
  {
    const f32 gain = mCurLinGain + gainStep * (f32)(n + 1);
    const f32 left  = gain * (f32)pData[2 * n + 0];
    const f32 right = gain * (f32)pData[2 * n + 1];
    const f32 peak = std::max(std::abs(left), std::abs(right));

    mLimiterGain = 1.0f - (1.0f - mLimiterGain) * mLimiterReleaseCoef;

    if (peak * mLimiterGain > mCeiling)
    {
      mLimiterGain = mCeiling / peak; // instant attack
    }

    pData[2 * n + 0] = (i16)std::lround(std::clamp(left  * mLimiterGain, cMinVal, cMaxVal));
    pData[2 * n + 1] = (i16)std::lround(std::clamp(right * mLimiterGain, cMinVal, cMaxVal));
  }

  mCurLinGain = targetLinGain;

  if (mLimiterGain > 0.99999f)
  {
    mLimiterGain = 1.0f;
  }
}
