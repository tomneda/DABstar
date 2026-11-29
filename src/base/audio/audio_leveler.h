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
#include "loudness_analyzer.h"
#include <span>

struct SAudioLevelerParams
{
  bool enabled = false;
  f32 targetLufs = -14.0f;  // wanted short-term loudness of the output
  f32 maxBoostDb = 10.0f;   // maximum gain for too quiet services
  f32 maxCutDb   = 15.0f;   // maximum attenuation for too loud services
  f32 adaptTimeS = 5.0f;    // time constant of the gain adaption (gain reduction is faster)
};

// Automatic volume leveling of interleaved stereo i16 samples:
// - measures the short-term loudness (LUFS) of the unleveled input
// - adapts a smoothed gain to reach the target loudness (limited by max. boost and max. attenuation)
// - holds the gain while the input is very quiet (speech pauses, silence)
// - a stereo linked peak limiter avoids clipping of boosted signals
class AudioLeveler
{
public:
  static constexpr f32 cGainInvalid = -1000.0f; // returned by get_display_gain_db() if the leveling is switched off

  AudioLeveler();

  void set_sample_rate(i32 iSampleRate); // also resets the leveler
  void set_params(const SAudioLevelerParams& iParams);
  void reset();
  void process(const std::span<i16>& ioData); // interleaved stereo samples (L, R, L, R, ...), processed in place

  [[nodiscard]] f32 get_gain_db() const { return mGainDb; }
  [[nodiscard]] f32 get_display_gain_db() const { return mParams.enabled ? mGainDb : cGainInvalid; }

private:
  static constexpr f32 cGateLufs           = -50.0f; // below this input loudness the gain is held
  static constexpr f32 cRelativeGateLu     = -20.0f; // the gain is held if the momentary loudness is this much below the short-term loudness
  static constexpr f32 cCeilingDbfs        =  -1.0f; // peak limiter ceiling
  static constexpr f32 cLimiterReleaseS    =   0.1f; // peak limiter release time constant
  static constexpr f32 cFastStartDurationS =   3.0f; // fast gain adaption after reset or enabling
  static constexpr f32 cFastStartTauS      =   0.5f; // time constant during fast start
  static constexpr f32 cMinMeasureTimeS    =   0.4f; // minimum measured time before the gain is adapted
  static constexpr f32 cCutSpeedFactor     =   3.0f; // gain reduction is this factor faster than gain increase

  LoudnessAnalyzer mAnalyzer;
  SAudioLevelerParams mParams{};

  f32 mSampleRate = 48000.0f;
  f32 mCeiling = 0.0f;            // limiter ceiling in i16 sample units
  f32 mLimiterReleaseCoef = 0.0f; // per stereo sample
  f32 mGainDb = 0.0f;             // smoothed leveling gain
  f32 mCurLinGain = 1.0f;         // linear gain applied at the end of the last chunk
  f32 mLimiterGain = 1.0f;
  f32 mMeasuredTimeS = 0.0f;      // measured input time since reset
  f32 mFastStartRemainingS = 0.0f;

  void _update_gain(f32 iChunkTimeS);
};
