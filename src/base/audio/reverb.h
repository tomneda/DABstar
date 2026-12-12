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
#include <vector>

// Dark, diffuse reverb (mono in, stereo out) in the style of the "Freeverb" algorithm (J. Jezar):
// - pre-delay, 8 parallel damped comb filters and 4 serial allpass filters per channel
// - the decay time is set via the comb feedback (RT60), the highs are damped strongly ("heard from behind a wall")
// - the output level is normalized to about the input level (steady state), the caller scales the wet signal
class Reverb
{
public:
  Reverb();

  void set_sample_rate(i32 iSampleRate); // allocates the delay lines and resets
  void reset();
  void process(f32 iIn, f32& oLeft, f32& oRight);

private:
  static constexpr f32 cPreDelayS     = 0.025f;
  static constexpr f32 cRt60S         = 1.5f;    // decay time to -60 dB
  static constexpr f32 cCombDamp      = 0.5f;    // lowpass in the comb feedback path (0 = no damping)
  static constexpr f32 cOutLowPassHz  = 2500.0f; // lowpass of the reverb output
  static constexpr f32 cAllpassFeedback = 0.5f;

  struct SComb
  {
    std::vector<f32> buffer;
    usize idx = 0;
    f32 feedback = 0.0f;
    f32 filterState = 0.0f;
  };

  struct SAllpass
  {
    std::vector<f32> buffer;
    usize idx = 0;
  };

  struct SChannel
  {
    std::array<SComb, 8> combs;
    std::array<SAllpass, 4> allpasses;
    f32 lowPassState = 0.0f;
  };

  std::array<SChannel, 2> mChannels; // left, right (with slightly different delay lengths for decorrelation)
  std::vector<f32> mPreDelay;
  usize mPreDelayIdx = 0;
  f32 mOutLowPassCoef = 0.0f;

  static f32 _process_comb(SComb& ioComb, f32 iIn);
  static f32 _process_allpass(SAllpass& ioAllpass, f32 iIn);
  f32 _process_channel(SChannel& ioChannel, f32 iIn) const;
};
