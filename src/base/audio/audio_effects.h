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
#include "reverb.h"
#include <array>
#include <span>

// order like shown in the configuration combobox (the combobox index is used as value):
// Expand2 1:2, Expand1_5 1:1.5, Expand1_25 1:1.25 (dynamic expansion), Off: no dynamic processing,
// Light 2:1, Medium 3:1, Strong 5:1, Heavy 8:1, Limit 20:1 (dynamic compression)
enum class EAudioEffectsDynamics { Expand2 = 0, Expand1_5, Expand1_25, Off, Light, Medium, Strong, Heavy, Limit };

struct SAudioEffectsParams
{
  bool enabled = false;
  EAudioEffectsDynamics dynamics = EAudioEffectsDynamics::Off; // compression or expansion
  f32 thresholdDb = -30.0f; // compressor: threshold, expander: level above which nothing is changed (dBFS of the envelope)
  f32 attackMs = 5.0f;      // envelope attack time constant of the compressor/expander
  f32 releaseMs = 250.0f;   // envelope release time constant of the compressor/expander
  f32 bassDb = 0.0f;      // gain of the bass shelving filter (0 = unchanged)
  f32 trebleDb = 0.0f;    // gain of the treble shelving filter (0 = unchanged)
  f32 width = 1.0f;       // stereo width (1 = unchanged, 0 = mono, 2 = side signal doubled)
  f32 reverbLevel = 0.0f; // 0 = only direct sound (no reverb), 1 = only reverb (no direct sound)
};

// Audio effects applied to interleaved stereo i16 samples, e.g. usable as night mode like known from older surround amplifiers
// (compression, lowered bass and treble, narrowed stereo image, reverb) or as mono switch (stereo width 0):
// - bass and treble are changed by shelving filters and the stereo image can be narrowed ("distant" sound)
// - dynamics: a stereo linked compressor reduces loud passages and lifts quiet ones (makeup gain around a pivot level),
//   or a downward expander keeps loud passages and lowers quieter ones (larger dynamics)
// - a downward noise expander avoids lifting of silence and noise
// - an optional dark reverb gives the impression of hearing the music from behind a wall,
//   the direct sound is crossfaded to the reverb (equal power, squared reverb level) with increasing reverb level
// - a peak limiter catches transients after quiet passages
// - switching on/off is done with a short crossfade to avoid clicks
class AudioEffects
{
public:
  AudioEffects();

  void set_sample_rate(i32 iSampleRate); // also resets the audio effects
  void set_params(const SAudioEffectsParams& iParams);
  void reset();
  void process(const std::span<i16>& ioData); // interleaved stereo samples (L, R, L, R, ...), processed in place

  [[nodiscard]] bool is_active() const { return mParams.enabled || mMix > 0.0f; }

  // ratio > 1: compression, < 1: expansion (e.g. 0.5 for 1:2), 1: no dynamic processing (also no noise expander)
  static f32 get_dynamics_ratio(EAudioEffectsDynamics iDynamics);
  // static compressor/expander curve (incl. makeup gain and noise expander)
  static f32 get_static_gain_db(f32 iRatio, f32 iThresholdDb, f32 iLevelDb);

private:
  struct SBiquad
  {
    f32 b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
  };

  struct SBiquadState
  {
    f32 z1 = 0.0f, z2 = 0.0f;
  };

  static constexpr f32 cLowShelfFreqHz  =  150.0f;
  static constexpr f32 cHighShelfFreqHz = 4500.0f;
  static constexpr f32 cCrossfadeS      =  0.100f; // on/off crossfade time
  static constexpr f32 cCeilingDbfs     =  -1.0f;  // peak limiter ceiling
  static constexpr f32 cLimiterReleaseS =  0.050f; // peak limiter release time constant
  static constexpr f32 cMaxWidth        =  2.0f;   // maximum stereo width (side signal +6 dB)
  static constexpr f32 cParamSmoothTauS =  0.050f; // smoothing time constant of reverb level and stereo width changes

  SAudioEffectsParams mParams{};
  f32 mSampleRate = 48000.0f;

  SBiquad mLowShelf{};
  SBiquad mHighShelf{};
  std::array<SBiquadState, 2> mLowShelfState{};  // per channel
  std::array<SBiquadState, 2> mHighShelfState{}; // per channel
  f32 mWidth = 1.0f;         // smoothed stereo width
  f32 mRatio = 1.0f;         // compression/expansion ratio
  f32 mThresholdDb = -30.0f;

  f32 mAttackCoef = 0.0f;
  f32 mReleaseCoef = 0.0f;
  f32 mLimiterReleaseCoef = 0.0f;
  f32 mCeiling = 0.0f;       // limiter ceiling in i16 sample units
  f32 mMixStep = 0.0f;       // crossfade step per stereo sample
  f32 mEnvelope = 0.0f;      // envelope of the filtered signal (i16 sample units)
  bool mEnvelopeValid = false;
  f32 mLimiterGain = 1.0f;
  f32 mMix = 0.0f;           // 0 = dry (bypass), 1 = full effect

  Reverb mReverb;
  f32 mReverbGain = 0.0f;    // smoothed reverb gain
  f32 mDirectGain = 1.0f;    // smoothed gain of the direct sound
  f32 mParamSmoothCoef = 0.0f;
  bool mReverbRunning = false;

  void _update_coefficients();
  [[nodiscard]] f32 _get_crossfade_angle() const;
  [[nodiscard]] f32 _get_reverb_target_gain() const;
  [[nodiscard]] f32 _get_direct_target_gain() const;
  [[nodiscard]] f32 _get_target_width() const;
  static SBiquad _make_shelf(bool iIsHighShelf, f32 iFreqHz, f32 iGainDb, f32 iSampleRate);
  static f32 _filter(const SBiquad& iCoef, SBiquadState& ioState, f32 iIn);
};
