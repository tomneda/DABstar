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

#include "reverb.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace
{
// Freeverb delay lengths in samples at 44.1 kHz
constexpr std::array<i32, 8> cCombTuning    { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
constexpr std::array<i32, 4> cAllpassTuning {  556,  441,  341,  225 };
constexpr i32 cStereoSpread = 23;          // additional delay of the right channel
constexpr f32 cTuningSampleRate = 44100.0f;
constexpr f32 cInputGain = 0.06f;          // keeps the comb sum in a sane range
constexpr f32 cOutputGain = 0.65f;         // normalizes the steady state output to about the input level (measured at 1 kHz)
}

Reverb::Reverb()
{
  set_sample_rate(48000);
}

void Reverb::set_sample_rate(const i32 iSampleRate)
{
  const f32 sampleRate = (f32)std::max(iSampleRate, 8000);
  const f32 scale = sampleRate / cTuningSampleRate;

  for (usize ch = 0; ch < mChannels.size(); ++ch)
  {
    SChannel& channel = mChannels[ch];
    const i32 spread = (ch == 0 ? 0 : cStereoSpread);

    for (usize i = 0; i < channel.combs.size(); ++i)
    {
      const usize len = (usize)std::max(1L, std::lround((f32)(cCombTuning[i] + spread) * scale));
      channel.combs[i].buffer.assign(len, 0.0f);
      channel.combs[i].feedback = std::pow(10.0f, -3.0f * (f32)len / (cRt60S * sampleRate)); // -60 dB after cRt60S
    }

    for (usize i = 0; i < channel.allpasses.size(); ++i)
    {
      const usize len = (usize)std::max(1L, std::lround((f32)(cAllpassTuning[i] + spread) * scale));
      channel.allpasses[i].buffer.assign(len, 0.0f);
    }
  }

  mPreDelay.assign((usize)std::max(1L, std::lround(cPreDelayS * sampleRate)), 0.0f);
  mOutLowPassCoef = 1.0f - std::exp(-2.0f * std::numbers::pi_v<f32> * std::min(cOutLowPassHz, 0.4f * sampleRate) / sampleRate);
  reset();
}

void Reverb::reset()
{
  for (SChannel& channel : mChannels)
  {
    for (SComb& comb : channel.combs)
    {
      std::fill(comb.buffer.begin(), comb.buffer.end(), 0.0f);
      comb.idx = 0;
      comb.filterState = 0.0f;
    }
    for (SAllpass& allpass : channel.allpasses)
    {
      std::fill(allpass.buffer.begin(), allpass.buffer.end(), 0.0f);
      allpass.idx = 0;
    }
    channel.lowPassState = 0.0f;
  }
  std::fill(mPreDelay.begin(), mPreDelay.end(), 0.0f);
  mPreDelayIdx = 0;
}

f32 Reverb::_process_comb(SComb& ioComb, const f32 iIn)
{
  const f32 out = ioComb.buffer[ioComb.idx];
  ioComb.filterState = out * (1.0f - cCombDamp) + ioComb.filterState * cCombDamp;
  ioComb.buffer[ioComb.idx] = iIn + ioComb.filterState * ioComb.feedback;

  if (++ioComb.idx >= ioComb.buffer.size())
  {
    ioComb.idx = 0;
  }
  return out;
}

f32 Reverb::_process_allpass(SAllpass& ioAllpass, const f32 iIn)
{
  const f32 bufOut = ioAllpass.buffer[ioAllpass.idx];
  ioAllpass.buffer[ioAllpass.idx] = iIn + bufOut * cAllpassFeedback;

  if (++ioAllpass.idx >= ioAllpass.buffer.size())
  {
    ioAllpass.idx = 0;
  }
  return bufOut - iIn;
}

f32 Reverb::_process_channel(SChannel& ioChannel, const f32 iIn) const
{
  f32 sum = 0.0f;

  for (SComb& comb : ioChannel.combs)
  {
    sum += _process_comb(comb, iIn);
  }

  for (SAllpass& allpass : ioChannel.allpasses)
  {
    sum = _process_allpass(allpass, sum);
  }

  ioChannel.lowPassState += mOutLowPassCoef * (sum - ioChannel.lowPassState);
  return ioChannel.lowPassState * cOutputGain;
}

void Reverb::process(const f32 iIn, f32& oLeft, f32& oRight)
{
  const f32 delayed = mPreDelay[mPreDelayIdx];
  mPreDelay[mPreDelayIdx] = iIn * cInputGain;

  if (++mPreDelayIdx >= mPreDelay.size())
  {
    mPreDelayIdx = 0;
  }

  oLeft  = _process_channel(mChannels[0], delayed);
  oRight = _process_channel(mChannels[1], delayed);
}
