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

#include "audio_effects.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <ranges>

namespace
{
constexpr f32 cPivotDb        = -12.0f; // compressor: envelope level (dBFS) which keeps its loudness, below it is lifted, above it is lowered
constexpr f32 cKneeWidthDb    =   6.0f; // soft knee width of the compressor and the expander
constexpr f32 cHalfKneeDb     = cKneeWidthDb / 2.0f;
constexpr f32 cMaxExpansionDb =  24.0f; // maximum gain reduction of the dynamic expander (quiet passages do not vanish completely)
constexpr f32 cNoiseExpanderDb    = -55.0f; // below this envelope level the downward noise expander starts
constexpr f32 cNoiseExpanderSlope =   2.0f; // additional gain reduction in dB per dB below cNoiseExpanderDb
constexpr f32 cMinGainDb      = -40.0f;
constexpr f32 cFullScale      = 32768.0f;
constexpr f32 cMinEnvelope    =   1.0f; // avoids log10(0)

constexpr f32 cMinTimeS       = 0.0001f; // lower limit of the attack and release time constants

constexpr std::array<f32, 9> cDynamicsRatios
{{
  // same order as EAudioEffectsDynamics
  1.0f / 2.0f,  // Expand2 (1:2)
  1.0f / 1.5f,  // Expand1_5 (1:1.5)
  1.0f / 1.25f, // Expand1_25 (1:1.25)
  1.0f,         // Off
  2.0f,         // Light
  3.0f,         // Medium
  5.0f,         // Strong
  8.0f,         // Heavy
  20.0f,        // Limit (nearly a limiter)
}};

// compressor curve without makeup gain
constexpr f32 get_compressor_gain_db(const f32 iSlope, const f32 iThresholdDb, const f32 iLevelDb)
{
  if (iLevelDb >= iThresholdDb + cHalfKneeDb)
  {
    return iSlope * (iLevelDb - iThresholdDb);
  }
  if (iLevelDb > iThresholdDb - cHalfKneeDb)
  {
    const f32 d = iLevelDb - iThresholdDb + cHalfKneeDb;
    return iSlope * d * d / (2.0f * cKneeWidthDb);
  }
  return 0.0f;
}

// compile time checks of the compressor curve (2:1, slope -0.5, threshold -30 dBFS, knee from -33 to -27 dBFS), all values are exact in f32
static_assert(get_compressor_gain_db(-0.5f, -30.0f, -40.0f) ==  0.0f);   // below the knee: unchanged
static_assert(get_compressor_gain_db(-0.5f, -30.0f, -30.0f) == -0.375f); // middle of the knee: -0.5 * 3^2 / (2 * 6)
static_assert(get_compressor_gain_db(-0.5f, -30.0f, -27.0f) == -1.5f);   // end of the knee: joins the straight line
static_assert(get_compressor_gain_db(-0.5f, -30.0f, -20.0f) == -5.0f);   // above the knee: 10 dB above threshold -> 5 dB reduction
}

AudioEffects::AudioEffects()
{
  set_sample_rate(48000);
}

f32 AudioEffects::get_dynamics_ratio(const EAudioEffectsDynamics iDynamics)
{
  const usize idx = std::min((usize)iDynamics, cDynamicsRatios.size() - 1);
  return cDynamicsRatios[idx];
}

f32 AudioEffects::get_static_gain_db(const f32 iRatio, const f32 iThresholdDb, const f32 iLevelDb)
{
  if (iRatio == 1.0f)
  {
    return 0.0f; // no dynamic processing at all (also no noise expander)
  }

  const f32 slope = 1.0f / iRatio - 1.0f; // compressor: negative, gain reduction per dB above threshold; expander: positive, gain reduction per dB below threshold
  f32 gainDb = 0.0f;

  if (iRatio > 1.0f) // compressor
  {
    // makeup gain, the pivot level keeps unchanged (no makeup gain if the threshold is above the pivot level)
    gainDb = get_compressor_gain_db(slope, iThresholdDb, iLevelDb) - get_compressor_gain_db(slope, iThresholdDb, cPivotDb);
  }
  else // downward expander, levels above the threshold keep unchanged, so no peaks are pushed into the limiter
  {
    if (iLevelDb <= iThresholdDb - cHalfKneeDb)
    {
      gainDb = slope * (iLevelDb - iThresholdDb);
    }
    else if (iLevelDb < iThresholdDb + cHalfKneeDb)
    {
      const f32 d = iLevelDb - iThresholdDb - cHalfKneeDb;
      gainDb = -slope * d * d / (2.0f * cKneeWidthDb);
    }

    gainDb = std::max(gainDb, -cMaxExpansionDb);
  }

  if (iLevelDb < cNoiseExpanderDb)
  {
    gainDb -= cNoiseExpanderSlope * (cNoiseExpanderDb - iLevelDb);
  }

  return std::max(gainDb, cMinGainDb);
}

void AudioEffects::set_sample_rate(const i32 iSampleRate)
{
  mSampleRate = (f32)std::max(iSampleRate, 8000);
  mLimiterReleaseCoef = std::exp(-1.0f / (cLimiterReleaseS * mSampleRate));
  mCeiling = 32767.0f * std::pow(10.0f, cCeilingDbfs / 20.0f);
  mMixStep = 1.0f / (cCrossfadeS * mSampleRate);
  mParamSmoothCoef = 1.0f - std::exp(-1.0f / (cParamSmoothTauS * mSampleRate));
  mReverb.set_sample_rate((i32)mSampleRate);
  _update_coefficients();
  reset();
}

void AudioEffects::set_params(const SAudioEffectsParams& iParams)
{
  mParams = iParams;
  _update_coefficients(); // the filter states are kept, the envelope and width smoothing avoid jumps
}

void AudioEffects::reset()
{
  mLowShelfState = {};
  mHighShelfState = {};
  mEnvelope = 0.0f;
  mEnvelopeValid = false;
  mLimiterGain = 1.0f;
  mMix = (mParams.enabled ? 1.0f : 0.0f); // no crossfade after a reset (e.g. service change)
  mReverb.reset();
  mReverbGain = _get_reverb_target_gain();
  mDirectGain = _get_direct_target_gain();
  mWidth = _get_target_width();
  mReverbRunning = false;
}

// equal power crossfade between direct sound and reverb (both are uncorrelated, the reverb output is normalized to the input level),
// the squared reverb level gives a finer adjustment of small reverb amounts (e.g. 10 % -> reverb -36 dB, 50 % -> reverb -8.5 dB, direct -0.7 dB)
f32 AudioEffects::_get_crossfade_angle() const
{
  const f32 level = std::clamp(mParams.reverbLevel, 0.0f, 1.0f);
  return 0.5f * std::numbers::pi_v<f32> * level * level;
}

f32 AudioEffects::_get_reverb_target_gain() const
{
  return std::sin(_get_crossfade_angle());
}

f32 AudioEffects::_get_direct_target_gain() const
{
  return std::cos(_get_crossfade_angle());
}

f32 AudioEffects::_get_target_width() const
{
  return std::clamp(mParams.width, 0.0f, cMaxWidth);
}

void AudioEffects::_update_coefficients()
{
  mRatio = get_dynamics_ratio(mParams.dynamics);
  mThresholdDb = std::clamp(mParams.thresholdDb, -90.0f, 0.0f);
  mAttackCoef = 1.0f - std::exp(-1.0f / (std::max(mParams.attackMs / 1000.0f, cMinTimeS) * mSampleRate));
  mReleaseCoef = 1.0f - std::exp(-1.0f / (std::max(mParams.releaseMs / 1000.0f, cMinTimeS) * mSampleRate));
  mLowShelf = _make_shelf(false, cLowShelfFreqHz, mParams.bassDb, mSampleRate);
  mHighShelf = _make_shelf(true, std::min(cHighShelfFreqHz, 0.4f * mSampleRate), mParams.trebleDb, mSampleRate);
}

// shelving filter according to the "Audio EQ Cookbook" (R. Bristow-Johnson) with shelf slope S = 1
AudioEffects::SBiquad AudioEffects::_make_shelf(const bool iIsHighShelf, const f32 iFreqHz, const f32 iGainDb, const f32 iSampleRate)
{
  const f64 A = std::pow(10.0, (f64)iGainDb / 40.0);
  const f64 w0 = 2.0 * std::numbers::pi * (f64)iFreqHz / (f64)iSampleRate;
  const f64 cosW = std::cos(w0);
  const f64 alpha = std::sin(w0) / 2.0 * std::sqrt(2.0);
  const f64 sqA2Alpha = 2.0 * std::sqrt(A) * alpha;
  const f64 sign = (iIsHighShelf ? -1.0 : 1.0);

  const f64 b0 =         A * ((A + 1) - sign * (A - 1) * cosW + sqA2Alpha);
  const f64 b1 =  2 * sign * A * ((A - 1) - sign * (A + 1) * cosW);
  const f64 b2 =         A * ((A + 1) - sign * (A - 1) * cosW - sqA2Alpha);
  const f64 a0 =              (A + 1) + sign * (A - 1) * cosW + sqA2Alpha;
  const f64 a1 = -2 * sign *  ((A - 1) + sign * (A + 1) * cosW);
  const f64 a2 =              (A + 1) + sign * (A - 1) * cosW - sqA2Alpha;

  SBiquad bq;
  bq.b0 = (f32)(b0 / a0);
  bq.b1 = (f32)(b1 / a0);
  bq.b2 = (f32)(b2 / a0);
  bq.a1 = (f32)(a1 / a0);
  bq.a2 = (f32)(a2 / a0);
  return bq;
}

f32 AudioEffects::_filter(const SBiquad& iCoef, SBiquadState& ioState, const f32 iIn)
{
  // transposed direct form II
  const f32 out = iCoef.b0 * iIn + ioState.z1;
  ioState.z1 = iCoef.b1 * iIn - iCoef.a1 * out + ioState.z2;
  ioState.z2 = iCoef.b2 * iIn - iCoef.a2 * out;
  return out;
}

void AudioEffects::process(const std::span<i16>& ioData)
{
  const usize numPairs = ioData.size() / 2;

  if (numPairs == 0 || !is_active())
  {
    return; // bypass, samples are left untouched
  }

  constexpr f32 cMinVal = (f32)std::numeric_limits<i16>::min();
  constexpr f32 cMaxVal = (f32)std::numeric_limits<i16>::max();
  const f32 targetMix = (mParams.enabled ? 1.0f : 0.0f);
  const f32 targetReverbGain = _get_reverb_target_gain();
  const f32 targetDirectGain = _get_direct_target_gain();
  const f32 targetWidth = _get_target_width();
  i16* const pData = ioData.data();

  for (usize n = 0; n < numPairs; ++n)
  {
    const f32 dryLeft  = (f32)pData[2 * n + 0];
    const f32 dryRight = (f32)pData[2 * n + 1];

    // tone shaping
    f32 left  = _filter(mHighShelf, mHighShelfState[0], _filter(mLowShelf, mLowShelfState[0], dryLeft));
    f32 right = _filter(mHighShelf, mHighShelfState[1], _filter(mLowShelf, mLowShelfState[1], dryRight));

    // stereo width (narrowing or widening)
    mWidth += mParamSmoothCoef * (targetWidth - mWidth);
    const f32 mid  = 0.5f * (left + right);
    const f32 side = 0.5f * (left - right) * mWidth;
    left  = mid + side;
    right = mid - side;

    // stereo linked envelope
    const f32 peak = std::max(std::abs(left), std::abs(right));

    if (!mEnvelopeValid)
    {
      mEnvelope = peak; // avoids a gain burst after a reset
      mEnvelopeValid = true;
    }

    mEnvelope += (peak > mEnvelope ? mAttackCoef : mReleaseCoef) * (peak - mEnvelope);

    // the envelope is also tracked without dynamic processing, so it is valid when the dynamics are switched on
    if (mRatio != 1.0f) // ratio 1: no dynamic processing, saves the expensive log10() and pow()
    {
      const f32 levelDb = 20.0f * std::log10(std::max(mEnvelope, cMinEnvelope) / cFullScale);
      const f32 gain = std::pow(10.0f, get_static_gain_db(mRatio, mThresholdDb, levelDb) / 20.0f);
      left  *= gain;
      right *= gain;
    }

    // reverb, fed with the compressed mid signal
    mReverbGain += mParamSmoothCoef * (targetReverbGain - mReverbGain);
    mDirectGain += mParamSmoothCoef * (targetDirectGain - mDirectGain);

    if (targetReverbGain > 0.0f || mReverbGain > 1e-4f)
    {
      f32 revLeft;
      f32 revRight;
      mReverb.process(0.5f * (left + right), revLeft, revRight);
      left  = mDirectGain * left  + mReverbGain * revLeft;
      right = mDirectGain * right + mReverbGain * revRight;
      mReverbRunning = true;
    }
    else if (mReverbRunning)
    {
      mReverb.reset(); // faded out, start clean when switched on again
      mReverbGain = 0.0f;
      mDirectGain = 1.0f;
      mReverbRunning = false;
    }

    // peak limiter for transients the envelope attack cannot follow
    const f32 outPeak = std::max(std::abs(left), std::abs(right));
    mLimiterGain = 1.0f - (1.0f - mLimiterGain) * mLimiterReleaseCoef;

    if (outPeak * mLimiterGain > mCeiling)
    {
      mLimiterGain = mCeiling / outPeak; // instant attack
    }

    left  *= mLimiterGain;
    right *= mLimiterGain;

    // crossfade between dry and processed signal
    mMix += std::clamp(targetMix - mMix, -mMixStep, mMixStep); // linear ramp, reaches the target exactly

    pData[2 * n + 0] = (i16)std::lround(std::clamp(dryLeft  + mMix * (left  - dryLeft),  cMinVal, cMaxVal));
    pData[2 * n + 1] = (i16)std::lround(std::clamp(dryRight + mMix * (right - dryRight), cMinVal, cMaxVal));
  }

  if (mMix == 0.0f && !mParams.enabled)
  {
    reset(); // fully faded out, start clean on the next switch on
  }
  else
  {
    // flush tiny filter states to zero to avoid slow denormal numbers on silence
    const std::array<std::span<SBiquadState>, 2> allStates{ mLowShelfState, mHighShelfState };

    for (SBiquadState& state : allStates | std::views::join)
    {
      if (std::abs(state.z1) < 1e-20f)
      {
        state.z1 = 0.0f;
      }
      if (std::abs(state.z2) < 1e-20f)
      {
        state.z2 = 0.0f;
      }
    }
  }
}
