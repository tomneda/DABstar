#include "loudness_analyzer.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <vector>

namespace
{
// creates interleaved stereo samples of a sine; the right channel is phase shifted by iPhaseRightRad and scaled by iGainRight
std::vector<i16> make_stereo_sine(const i32 iSampleRate, const f64 iFreqHz, const f64 iAmplitudeDbfs, const f64 iSeconds,
                                  const f64 iPhaseRightRad = 0.0, const f64 iGainRight = 1.0)
{
  const f64 amp = 32767.0 * std::pow(10.0, iAmplitudeDbfs / 20.0);
  const i32 numPairs = (i32)(iSeconds * iSampleRate);
  std::vector<i16> data((usize)numPairs * 2);
  for (i32 n = 0; n < numPairs; ++n)
  {
    const f64 w = 2.0 * std::numbers::pi * iFreqHz * (f64)n / (f64)iSampleRate;
    data[2 * n + 0] = (i16)std::lround(amp * std::sin(w));
    data[2 * n + 1] = (i16)std::lround(iGainRight * amp * std::sin(w + iPhaseRightRad));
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

f32 measure_loudness(const i32 iSampleRate, const f64 iAmplitudeDbfs)
{
  LoudnessAnalyzer analyzer;
  analyzer.set_sample_rate(iSampleRate);
  const std::vector<i16> data = make_stereo_sine(iSampleRate, 1000.0, iAmplitudeDbfs, 5.0);
  analyzer.process(data);
  return analyzer.get_short_term_loudness();
}

f32 measure_correlation(const f64 iPhaseRightRad, const f64 iGainRight = 1.0)
{
  LoudnessAnalyzer analyzer;
  analyzer.set_sample_rate(48000);
  const std::vector<i16> data = make_stereo_sine(48000, 997.0, -20.0, 2.0, iPhaseRightRad, iGainRight);
  analyzer.process(data);
  return analyzer.get_correlation();
}
}

int main()
{
  bool ok = true;

  // EBU Tech 3341, test case 1 and 2: stereo 1 kHz sine at -23 dBFS / -33 dBFS shows -23 LUFS / -33 LUFS (+-0.1 LU)
  for (const i32 sampleRate : { 32000, 44100, 48000 })
  {
    ok &= check("loudness -23 dBFS", measure_loudness(sampleRate, -23.0), -23.0f, 0.1f);
    ok &= check("loudness -33 dBFS", measure_loudness(sampleRate, -33.0), -33.0f, 0.1f);
  }

  // feeding the signal in small chunks must give the same result as one big block
  {
    LoudnessAnalyzer analyzer;
    analyzer.set_sample_rate(48000);
    const std::vector<i16> data = make_stereo_sine(48000, 1000.0, -23.0, 5.0);
    for (usize idx = 0; idx < data.size(); idx += 1000)
    {
      analyzer.process(std::span<const i16>(data.data() + idx, std::min<usize>(1000, data.size() - idx)));
    }
    ok &= check("loudness chunked", analyzer.get_short_term_loudness(), -23.0f, 0.1f);
  }

  // momentary loudness (400 ms) follows a level step faster than the short-term loudness (3 s)
  {
    LoudnessAnalyzer analyzer;
    analyzer.set_sample_rate(48000);
    analyzer.process(make_stereo_sine(48000, 1000.0, -23.0, 5.0));
    ok &= check("momentary loudness", analyzer.get_momentary_loudness(), -23.0f, 0.1f);
    analyzer.process(make_stereo_sine(48000, 1000.0, -33.0, 0.5));
    ok &= check("momentary loudness after step", analyzer.get_momentary_loudness(), -33.0f, 0.1f);
    if (analyzer.get_short_term_loudness() < -26.0f)
    {
      std::fprintf(stderr, "short-term loudness follows the step too fast: %.4f\n", analyzer.get_short_term_loudness());
      ok = false;
    }
  }

  // silence: no loudness, no correlation
  {
    LoudnessAnalyzer analyzer;
    analyzer.set_sample_rate(48000);
    const std::vector<i16> data(48000 * 2 * 4, 0);
    analyzer.process(data);
    ok &= check("loudness silence", analyzer.get_short_term_loudness(), LoudnessAnalyzer::cLoudnessInvalid, 0.0f);
    ok &= check("correlation silence", analyzer.get_correlation(), LoudnessAnalyzer::cCorrelationInvalid, 0.0f);
  }

  // nothing processed yet
  {
    LoudnessAnalyzer analyzer;
    analyzer.set_sample_rate(48000);
    ok &= check("loudness initial", analyzer.get_short_term_loudness(), LoudnessAnalyzer::cLoudnessInvalid, 0.0f);
    ok &= check("correlation initial", analyzer.get_correlation(), LoudnessAnalyzer::cCorrelationInvalid, 0.0f);
  }

  // stereo correlation
  ok &= check("correlation mono", measure_correlation(0.0), 1.0f, 0.001f);
  ok &= check("correlation mono with level difference", measure_correlation(0.0, 0.5), 1.0f, 0.001f);
  ok &= check("correlation inverted", measure_correlation(std::numbers::pi), -1.0f, 0.001f);
  ok &= check("correlation 90 degree", measure_correlation(std::numbers::pi / 2.0), 0.0f, 0.01f);
  ok &= check("correlation 60 degree", measure_correlation(std::numbers::pi / 3.0), 0.5f, 0.01f);

  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
