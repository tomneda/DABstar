#include "audio_leveler.h"
#include "loudness_analyzer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <vector>

namespace
{
constexpr i32 cSampleRate = 48000;

std::vector<i16> make_stereo_sine(const f64 iAmplitudeDbfs, const f64 iSeconds)
{
  const f64 amp = 32767.0 * std::pow(10.0, iAmplitudeDbfs / 20.0);
  const i32 numPairs = (i32)(iSeconds * cSampleRate);
  std::vector<i16> data((usize)numPairs * 2);
  for (i32 n = 0; n < numPairs; ++n)
  {
    const i16 val = (i16)std::lround(amp * std::sin(2.0 * std::numbers::pi * 1000.0 * (f64)n / (f64)cSampleRate));
    data[2 * n + 0] = val;
    data[2 * n + 1] = val;
  }
  return data;
}

bool check(const char* const iName, const f32 iActual, const f32 iExpected, const f32 iTolerance)
{
  if (std::abs(iActual - iExpected) <= iTolerance)
  {
    return true;
  }
  std::fprintf(stderr, "%s: got %.4f, expected %.4f (tolerance %.4f)\n", iName, iActual, iExpected, iTolerance);
  return false;
}

// processes the data in chunks through the leveler (in place)
void run_leveler(AudioLeveler& ioLeveler, std::vector<i16>& ioData, const usize iChunkSize)
{
  for (usize idx = 0; idx < ioData.size(); idx += iChunkSize)
  {
    ioLeveler.process(std::span<i16>(ioData.data() + idx, std::min(iChunkSize, ioData.size() - idx)));
  }
}

// loudness of the last 3 s of the data
f32 measure_tail_loudness(const std::vector<i16>& iData)
{
  LoudnessAnalyzer analyzer;
  analyzer.set_sample_rate(cSampleRate);
  analyzer.process(iData);
  return analyzer.get_short_term_loudness();
}

f32 level_sine(const f64 iAmplitudeDbfs, const SAudioLevelerParams& iParams, const usize iChunkSize = 8192)
{
  AudioLeveler leveler;
  leveler.set_sample_rate(cSampleRate);
  leveler.set_params(iParams);
  std::vector<i16> data = make_stereo_sine(iAmplitudeDbfs, 30.0);
  run_leveler(leveler, data, iChunkSize);
  return measure_tail_loudness(data);
}

SAudioLevelerParams enabled_params()
{
  SAudioLevelerParams params;
  params.enabled = true;
  params.targetLufs = -20.0f;
  params.maxBoostDb = 10.0f;
  params.maxCutDb = 15.0f;
  params.adaptTimeS = 5.0f;
  return params;
}
}

int main()
{
  bool ok = true;

  // a stereo 1 kHz sine with x dBFS has a loudness of x LUFS
  ok &= check("loud service", level_sine(-10.0, enabled_params()), -20.0f, 0.5f);
  ok &= check("quiet service", level_sine(-30.0, enabled_params()), -20.0f, 0.5f);

  // chunk size must not matter
  ok &= check("loud service, small chunks", level_sine(-10.0, enabled_params(), 1000), -20.0f, 0.5f);
  ok &= check("quiet service, big chunks", level_sine(-30.0, enabled_params(), 32768), -20.0f, 0.5f);

  // gain limits
  {
    SAudioLevelerParams params = enabled_params();
    params.maxBoostDb = 5.0f;
    ok &= check("max boost", level_sine(-30.0, params), -25.0f, 0.5f);
  }
  {
    SAudioLevelerParams params = enabled_params();
    params.maxCutDb = 10.0f;
    ok &= check("max cut", level_sine(-3.0, params), -13.0f, 0.5f);
  }

  // disabled: samples are untouched
  {
    AudioLeveler leveler;
    leveler.set_sample_rate(cSampleRate);
    ok &= check("display gain disabled", leveler.get_display_gain_db(), AudioLeveler::cGainInvalid, 0.0f);
    const std::vector<i16> ref = make_stereo_sine(-3.0, 5.0);
    std::vector<i16> data = ref;
    run_leveler(leveler, data, 4096);
    if (data != ref)
    {
      std::fprintf(stderr, "disabled: samples were changed\n");
      ok = false;
    }
  }

  // switching off returns to unity gain and then bypasses
  {
    AudioLeveler leveler;
    leveler.set_sample_rate(cSampleRate);
    leveler.set_params(enabled_params());
    std::vector<i16> data = make_stereo_sine(-10.0, 10.0);
    run_leveler(leveler, data, 4096);
    SAudioLevelerParams params = enabled_params();
    params.enabled = false;
    leveler.set_params(params);
    data = make_stereo_sine(-10.0, 1.0);
    run_leveler(leveler, data, 4096); // ramp back
    const std::vector<i16> ref = make_stereo_sine(-10.0, 1.0);
    data = ref;
    run_leveler(leveler, data, 4096);
    if (data != ref)
    {
      std::fprintf(stderr, "switched off: samples were changed\n");
      ok = false;
    }
  }

  // silence holds the gain
  {
    AudioLeveler leveler;
    leveler.set_sample_rate(cSampleRate);
    leveler.set_params(enabled_params());
    std::vector<i16> data = make_stereo_sine(-10.0, 20.0);
    run_leveler(leveler, data, 4096);
    const f32 gainBefore = leveler.get_gain_db();
    ok &= check("gain loud service", gainBefore, -10.0f, 0.5f);
    ok &= check("display gain enabled", leveler.get_display_gain_db(), gainBefore, 0.0f);
    std::vector<i16> silence((usize)cSampleRate * 2 * 10, 0);
    run_leveler(leveler, silence, 4096);
    ok &= check("gain held on silence", leveler.get_gain_db(), gainBefore, 0.1f);
  }

  // limiter: boosted peaks stay below the ceiling of -1 dBFS
  {
    SAudioLevelerParams params = enabled_params();
    params.targetLufs = 0.0f;
    AudioLeveler leveler;
    leveler.set_sample_rate(cSampleRate);
    leveler.set_params(params);
    std::vector<i16> data = make_stereo_sine(-6.0, 20.0);
    run_leveler(leveler, data, 4096);
    i32 maxAbs = 0;
    for (const i16 val : data)
    {
      maxAbs = std::max(maxAbs, std::abs((i32)val));
    }
    const i32 ceiling = (i32)std::lround(32767.0 * std::pow(10.0, -1.0 / 20.0));
    if (maxAbs > ceiling)
    {
      std::fprintf(stderr, "limiter: peak %d above ceiling %d\n", maxAbs, ceiling);
      ok = false;
    }
  }

  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
