#include "audio_effects.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <vector>

namespace
{
constexpr i32 cSampleRate = 48000;

// iSideOnly == true: right channel is the inverted left channel (pure side signal)
std::vector<i16> make_stereo_sine(const f64 iAmplitudeDbfs, const f64 iSeconds, const f64 iFreqHz = 1000.0, const bool iSideOnly = false)
{
  const f64 amp = 32767.0 * std::pow(10.0, iAmplitudeDbfs / 20.0);
  const i32 numPairs = (i32)(iSeconds * cSampleRate);
  std::vector<i16> data((usize)numPairs * 2);
  for (i32 n = 0; n < numPairs; ++n)
  {
    const i16 val = (i16)std::lround(amp * std::sin(2.0 * std::numbers::pi * iFreqHz * (f64)n / (f64)cSampleRate));
    data[2 * n + 0] = val;
    data[2 * n + 1] = (iSideOnly ? (i16)-val : val);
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

bool check_true(const char* const iName, const bool iCond, const f32 iValue)
{
  if (!iCond)
  {
    std::fprintf(stderr, "%s: failed (value %.4f)\n", iName, iValue);
  }
  return iCond;
}

void run_audio_effects(AudioEffects& ioAudioEffects, std::vector<i16>& ioData, const usize iChunkSize = 8192)
{
  for (usize idx = 0; idx < ioData.size(); idx += iChunkSize)
  {
    ioAudioEffects.process(std::span<i16>(ioData.data() + idx, std::min(iChunkSize, ioData.size() - idx)));
  }
}

// RMS level of the left channel of the last second, converted to the peak level of a sine (dBFS)
f32 tail_sine_level_db(const std::vector<i16>& iData)
{
  const usize numPairs = iData.size() / 2;
  const usize start = numPairs - std::min<usize>(numPairs, cSampleRate);
  f64 sum = 0.0;
  for (usize n = start; n < numPairs; ++n)
  {
    const f64 v = iData[2 * n];
    sum += v * v;
  }
  const f64 rms = std::sqrt(sum / (f64)(numPairs - start));
  return (f32)(20.0 * std::log10(std::max<f64>(rms * std::sqrt(2.0), 1e-3) / 32767.0));
}

// RMS level of the left channel of the stereo sample pairs [iBegin, iEnd) in dBFS
f32 rms_db(const std::vector<i16>& iData, const usize iBegin, const usize iEnd)
{
  f64 sum = 0.0;
  for (usize n = iBegin; n < iEnd; ++n)
  {
    const f64 v = iData[2 * n];
    sum += v * v;
  }
  return (f32)(10.0 * std::log10(std::max<f64>(sum / (f64)(iEnd - iBegin), 1e-6) / (32767.0 * 32767.0)));
}

// thresholds used by the tests (like the former fixed thresholds of each dynamics setting)
f32 get_test_threshold_db(const EAudioEffectsDynamics iDynamics)
{
  switch (iDynamics)
  {
  case EAudioEffectsDynamics::Expand2:
  case EAudioEffectsDynamics::Expand1_5:
  case EAudioEffectsDynamics::Expand1_25: return -6.0f;
  case EAudioEffectsDynamics::Light:      return -24.0f;
  case EAudioEffectsDynamics::Strong:
  case EAudioEffectsDynamics::Heavy:
  case EAudioEffectsDynamics::Limit:      return -36.0f;
  default:                                return -30.0f;
  }
}

// enabled audio effects with the tone shaping of the night mode preset (bass -7 dB, treble -5 dB), stereo width unchanged
SAudioEffectsParams make_params(const EAudioEffectsDynamics iDynamics, const f32 iReverbLevel = 0.0f)
{
  SAudioEffectsParams params;
  params.enabled = true;
  params.dynamics = iDynamics;
  params.thresholdDb = get_test_threshold_db(iDynamics);
  params.bassDb = -7.0f;
  params.trebleDb = -5.0f;
  params.reverbLevel = iReverbLevel;
  return params;
}

// enabled audio effects without any processing except the given dynamics
SAudioEffectsParams make_neutral_params(const EAudioEffectsDynamics iDynamics = EAudioEffectsDynamics::Off, const f32 iReverbLevel = 0.0f)
{
  SAudioEffectsParams params = make_params(iDynamics, iReverbLevel);
  params.bassDb = 0.0f;
  params.trebleDb = 0.0f;
  params.width = 1.0f;
  return params;
}

AudioEffects make_audio_effects(const SAudioEffectsParams& iParams)
{
  AudioEffects audioEffects;
  audioEffects.set_sample_rate(cSampleRate);
  audioEffects.set_params(iParams);
  audioEffects.reset(); // starts fully active, without crossfade
  return audioEffects;
}

f32 process_sine(const f64 iAmplitudeDbfs, const SAudioEffectsParams& iParams, const f64 iFreqHz = 1000.0, const bool iSideOnly = false)
{
  AudioEffects audioEffects = make_audio_effects(iParams);
  std::vector<i16> data = make_stereo_sine(iAmplitudeDbfs, 3.0, iFreqHz, iSideOnly);
  run_audio_effects(audioEffects, data);
  return tail_sine_level_db(data);
}
}

int main()
{
  bool ok = true;

  // disabled: samples are untouched
  {
    AudioEffects audioEffects;
    audioEffects.set_sample_rate(cSampleRate);
    const std::vector<i16> ref = make_stereo_sine(-3.0, 2.0);
    std::vector<i16> data = ref;
    run_audio_effects(audioEffects, data);
    if (data != ref)
    {
      std::fprintf(stderr, "disabled: samples were changed\n");
      ok = false;
    }
  }

  // dynamic range gets reduced, the stronger the compression the more
  f32 lastRangeDb = 30.0f;
  for (const EAudioEffectsDynamics dynamics : { EAudioEffectsDynamics::Light, EAudioEffectsDynamics::Medium, EAudioEffectsDynamics::Strong,
                                                       EAudioEffectsDynamics::Heavy, EAudioEffectsDynamics::Limit })
  {
    const f32 rangeDb = process_sine(-6.0, make_params(dynamics)) - process_sine(-36.0, make_params(dynamics)); // input range is 30 dB
    ok &= check_true("dynamic range reduced", rangeDb < 0.75f * 30.0f, rangeDb);
    ok &= check_true("stronger compresses more", rangeDb < lastRangeDb, rangeDb);
    lastRangeDb = rangeDb;
  }

  // the pivot level keeps (nearly) unchanged
  for (const EAudioEffectsDynamics dynamics : { EAudioEffectsDynamics::Light, EAudioEffectsDynamics::Medium, EAudioEffectsDynamics::Strong,
                                                       EAudioEffectsDynamics::Heavy, EAudioEffectsDynamics::Limit })
  {
    ok &= check("pivot level", process_sine(-12.0, make_params(dynamics)), -12.0f, 1.5f);
  }

  // expected levels of the medium preset (3:1 above -30 dBFS, 12 dB makeup gain)
  ok &= check("medium loud", process_sine(-6.0, make_params(EAudioEffectsDynamics::Medium)), -10.0f, 1.0f);
  ok &= check("medium quiet", process_sine(-36.0, make_params(EAudioEffectsDynamics::Medium)), -24.0f, 1.0f);

  // the threshold is adjustable: a lower threshold compresses more, above the pivot level there is no makeup gain
  {
    SAudioEffectsParams params = make_neutral_params(EAudioEffectsDynamics::Medium);
    params.thresholdDb = -20.0f; // 3:1, makeup gain 5.3 dB
    ok &= check("threshold -20: loud", process_sine(-6.0, params), -10.0f, 1.0f);
    ok &= check("threshold -20: quiet", process_sine(-36.0, params), -30.7f, 1.0f);
    params.thresholdDb = -3.0f; // knee from -6 to 0 dBFS, no makeup gain
    ok &= check("threshold -3: pivot unchanged", process_sine(-12.0, params), -12.0f, 0.3f);
    ok &= check("threshold -3: quiet unchanged", process_sine(-30.0, params), -30.0f, 0.3f);
    params.dynamics = EAudioEffectsDynamics::Expand2;
    params.thresholdDb = -20.0f;
    ok &= check("expansion threshold -20: unchanged above", process_sine(-12.0, params), -12.0f, 0.3f);
    ok &= check("expansion threshold -20: lowered below", process_sine(-30.0, params), -40.0f, 0.5f);
  }

  // attack and release times: level step between -6 and -36 dBFS (compression 3:1 above -30 dBFS)
  {
    const auto step_level_db = [](const f64 iFirstDbfs, const f64 iSecondDbfs, const f32 iAttackMs, const f32 iReleaseMs,
                                  const f64 iBeginS, const f64 iEndS)
    {
      SAudioEffectsParams params = make_neutral_params(EAudioEffectsDynamics::Medium);
      params.attackMs = iAttackMs;
      params.releaseMs = iReleaseMs;
      AudioEffects audioEffects = make_audio_effects(params);
      std::vector<i16> data = make_stereo_sine(iFirstDbfs, 1.0);
      const std::vector<i16> second = make_stereo_sine(iSecondDbfs, 1.0);
      data.insert(data.end(), second.begin(), second.end());
      run_audio_effects(audioEffects, data);
      return rms_db(data, (usize)((1.0 + iBeginS) * cSampleRate), (usize)((1.0 + iEndS) * cSampleRate)) + 3.01f; // sine peak level
    };

    // after loud passages a quiet one is lifted soon with a short release and later with a long release
    const f32 fastRelease = step_level_db(-6.0, -36.0, 5.0f, 50.0f, 0.2, 0.3);
    const f32 slowRelease = step_level_db(-6.0, -36.0, 5.0f, 2000.0f, 0.2, 0.3);
    ok &= check("short release: quiet lifted", fastRelease, -24.0f, 1.0f);
    ok &= check_true("long release: quiet still lowered", slowRelease < fastRelease - 6.0f, slowRelease);

    // after quiet passages a loud one is caught soon with a short attack and later with a long attack
    const f32 fastAttack = step_level_db(-36.0, -6.0, 1.0f, 250.0f, 0.01, 0.03);
    const f32 slowAttack = step_level_db(-36.0, -6.0, 100.0f, 250.0f, 0.01, 0.03);
    ok &= check("short attack: loud caught", fastAttack, -11.0f, 1.5f); // -10 dBFS steady state, the limiter is still releasing
    ok &= check_true("long attack: loud overshoots", slowAttack > fastAttack + 3.0f, slowAttack);
  }

  // dynamics "Off" with neutral tone and width: no compression, no expander, no tone shaping, no narrowing
  for (const f64 levelDb : { -6.0, -12.0, -36.0, -70.0 })
  {
    ok &= check("neutral: level unchanged", process_sine(levelDb, make_neutral_params()), (f32)levelDb, 0.2f);
  }
  ok &= check("neutral: bass unchanged", process_sine(-20.0, make_neutral_params(), 60.0), -20.0f, 0.2f);
  ok &= check("neutral: treble unchanged", process_sine(-20.0, make_neutral_params(), 10000.0), -20.0f, 0.2f);
  ok &= check("neutral: side unchanged", process_sine(-20.0, make_neutral_params(), 1000.0, true), -20.0f, 0.2f);

  // bass, treble and stereo width follow their settings (without compression)
  {
    SAudioEffectsParams params = make_neutral_params();
    params.bassDb = -10.0f;
    ok &= check("bass -10 dB", process_sine(-20.0, params, 30.0), -30.0f, 0.5f);
    params.bassDb = 6.0f;
    ok &= check("bass +6 dB", process_sine(-20.0, params, 30.0), -14.0f, 0.5f);
  }
  {
    SAudioEffectsParams params = make_neutral_params();
    params.trebleDb = -8.0f;
    ok &= check("treble -8 dB", process_sine(-20.0, params, 16000.0), -28.0f, 0.5f);
  }
  {
    SAudioEffectsParams params = make_neutral_params();
    params.width = 0.0f;
    const f32 side = process_sine(-20.0, params, 1000.0, true);
    ok &= check_true("width 0 % gives mono", side < -80.0f, side);
  }
  {
    SAudioEffectsParams params = make_neutral_params();
    params.width = 2.0f;
    ok &= check("width 200 %: side +6 dB", process_sine(-20.0, params, 1000.0, true), -20.0f + 6.02f, 0.3f);
    ok &= check("width 200 %: mid unchanged", process_sine(-20.0, params), -20.0f, 0.2f);
  }

  // expansion: loud passages keep their level, quieter passages are lowered by (1 / ratio - 1) dB per dB below -6 dBFS (max. 24 dB)
  {
    struct SExp { EAudioEffectsDynamics dynamics; f32 slope; };
    for (const SExp& exp : { SExp{ EAudioEffectsDynamics::Expand1_25, 0.25f }, SExp{ EAudioEffectsDynamics::Expand1_5, 0.5f },
                             SExp{ EAudioEffectsDynamics::Expand2, 1.0f } })
    {
      const SAudioEffectsParams params = make_neutral_params(exp.dynamics);
      ok &= check("expansion: loud unchanged", process_sine(-3.0, params), -3.0f, 0.3f);
      ok &= check("expansion: quiet lowered", process_sine(-21.0, params), -21.0f - exp.slope * 15.0f, 0.5f);
    }
    ok &= check("expansion: max. gain reduction", process_sine(-40.0, make_neutral_params(EAudioEffectsDynamics::Expand2)), -64.0f, 0.5f);
  }

  // the noise floor is not lifted
  for (const EAudioEffectsDynamics dynamics : { EAudioEffectsDynamics::Light, EAudioEffectsDynamics::Medium, EAudioEffectsDynamics::Strong,
                                                       EAudioEffectsDynamics::Heavy, EAudioEffectsDynamics::Limit })
  {
    const f32 out = process_sine(-70.0, make_params(dynamics));
    ok &= check_true("noise floor not lifted", out < -70.0f, out);
  }

  // bass and treble are lowered relative to 1 kHz
  {
    const f32 ref = process_sine(-40.0, make_params(EAudioEffectsDynamics::Medium)); // below the threshold, constant gain
    const f32 bass = process_sine(-40.0, make_params(EAudioEffectsDynamics::Medium), 60.0);
    const f32 treble = process_sine(-40.0, make_params(EAudioEffectsDynamics::Medium), 10000.0);
    ok &= check_true("bass lowered", ref - bass > 4.0f, ref - bass);
    ok &= check_true("treble lowered", ref - treble > 3.0f, ref - treble);
  }

  // stereo narrowing: a side signal is lowered by the width factor (below the threshold, constant gain)
  {
    SAudioEffectsParams params = make_params(EAudioEffectsDynamics::Medium);
    params.width = 0.7f;
    const f32 mid = process_sine(-40.0, params);
    const f32 side = process_sine(-40.0, params, 1000.0, true);
    const f32 expected = 20.0f * std::log10(params.width);
    ok &= check("stereo narrowing", side - mid, expected, 0.3f);
  }

  // the reverb leaves a decaying tail after the signal stops, without reverb there is none
  {
    for (const f32 reverbLevel : { 0.0f, 1.0f })
    {
      AudioEffects audioEffects = make_audio_effects(make_params(EAudioEffectsDynamics::Medium, reverbLevel));
      std::vector<i16> data = make_stereo_sine(-12.0, 1.0, 440.0);
      data.resize(data.size() * 2, 0); // one second silence
      run_audio_effects(audioEffects, data);
      const f32 tailDb = rms_db(data, cSampleRate + cSampleRate / 20, cSampleRate + cSampleRate / 4); // 50..250 ms after the end
      const f32 lateTailDb = rms_db(data, cSampleRate + cSampleRate * 3 / 4, 2 * cSampleRate);     // 750..1000 ms after the end
      if (reverbLevel > 0.0f)
      {
        ok &= check_true("reverb tail present", tailDb > -50.0f, tailDb);
        ok &= check_true("reverb tail decays", lateTailDb < tailDb - 10.0f, lateTailDb);
      }
      else
      {
        ok &= check_true("no tail without reverb", tailDb < -90.0f, tailDb);
      }
    }
  }

  // the direct sound is crossfaded to the reverb, the loudness stays about the same
  for (const f32 reverbLevel : { 0.5f, 1.0f })
  {
    const f32 dry = process_sine(-12.0, make_params(EAudioEffectsDynamics::Medium));
    AudioEffects audioEffects = make_audio_effects(make_params(EAudioEffectsDynamics::Medium, reverbLevel));
    std::vector<i16> data = make_stereo_sine(-12.0, 3.0);
    run_audio_effects(audioEffects, data);
    const f32 wet = tail_sine_level_db(data);
    ok &= check_true("loudness kept with reverb", std::abs(wet - dry) < 3.0f, wet - dry);
  }

  // the direct sound part: 100 % reverb has none, 50 % reverb has it at -0.69 dB (cos(pi/2 * 0.5^2))
  // (measured within the reverb pre-delay after the signal onset, neutral parameters avoid level changes)
  for (const f32 reverbLevel : { 0.5f, 1.0f })
  {
    AudioEffects audioEffects = make_audio_effects(make_neutral_params(EAudioEffectsDynamics::Off, reverbLevel));
    std::vector<i16> data((usize)cSampleRate, 0); // 0.5 s silence
    const std::vector<i16> sine = make_stereo_sine(-12.0, 0.5);
    data.insert(data.end(), sine.begin(), sine.end());
    run_audio_effects(audioEffects, data);
    const usize onset = (usize)cSampleRate / 2;
    const f32 directDb = rms_db(data, onset, onset + (usize)cSampleRate / 50) + 3.01f; // first 20 ms, converted from RMS to sine peak level
    if (reverbLevel < 1.0f)
    {
      ok &= check("direct sound at 50 % reverb", directDb, -12.0f - 0.69f, 0.3f);
    }
    else
    {
      ok &= check_true("no direct sound at 100 % reverb", directDb < -80.0f, directDb);
    }
  }

  // a sudden full scale signal after a quiet passage does not clip (also with reverb)
  for (const f32 reverbLevel : { 0.0f, 1.0f })
  {
    AudioEffects audioEffects = make_audio_effects(make_params(EAudioEffectsDynamics::Limit, reverbLevel)); // highest makeup gain
    std::vector<i16> data = make_stereo_sine(-45.0, 2.0);
    const std::vector<i16> loud = make_stereo_sine(0.0, 1.0, 200.0);
    data.insert(data.end(), loud.begin(), loud.end());
    run_audio_effects(audioEffects, data);
    const i32 maxAbs = std::abs((i32)*std::max_element(data.begin(), data.end(), [](i16 a, i16 b) { return std::abs((i32)a) < std::abs((i32)b); }));
    ok &= check_true("no clipping", maxAbs <= 29300, (f32)maxAbs);
  }

  // the chunk size must not matter
  {
    AudioEffects nm1 = make_audio_effects(make_params(EAudioEffectsDynamics::Medium, 0.5f));
    AudioEffects nm2 = make_audio_effects(make_params(EAudioEffectsDynamics::Medium, 0.5f));
    std::vector<i16> data1 = make_stereo_sine(-20.0, 2.0, 440.0);
    std::vector<i16> data2 = data1;
    run_audio_effects(nm1, data1, 1000);
    run_audio_effects(nm2, data2, 32768);
    if (data1 != data2)
    {
      std::fprintf(stderr, "chunk size changes the result\n");
      ok = false;
    }
  }

  // switching on and off is a smooth crossfade and returns to bypass afterwards
  {
    AudioEffects audioEffects;
    audioEffects.set_sample_rate(cSampleRate);
    const std::vector<i16> ref = make_stereo_sine(-3.0, 3.0);
    std::vector<i16> data = ref;
    const usize third = (data.size() / 3) & ~(usize)1;

    audioEffects.process(std::span<i16>(data.data(), third));
    audioEffects.set_params({ true, EAudioEffectsDynamics::Strong });
    audioEffects.process(std::span<i16>(data.data() + third, third));
    audioEffects.set_params({ false, EAudioEffectsDynamics::Strong });
    audioEffects.process(std::span<i16>(data.data() + 2 * third, third)); // the fade out takes only 100 ms
    ok &= check_true("inactive after fade out", !audioEffects.is_active(), 0.0f);
    audioEffects.process(std::span<i16>(data.data() + 3 * third, data.size() - 3 * third));

    // a 1 kHz sine at 48 kHz changes at most by amp * 2 * pi / 48 per sample, a click would be much larger
    const f32 amp = 32767.0f * std::pow(10.0f, -3.0f / 20.0f);
    i32 maxStep = 0;
    for (usize n = 2; n < data.size(); n += 2)
    {
      maxStep = std::max(maxStep, std::abs((i32)data[n] - (i32)data[n - 2]));
    }
    ok &= check_true("no clicks while switching", (f32)maxStep < 0.15f * amp, (f32)maxStep);

    const bool tailUntouched = std::equal(data.begin() + 3 * third, data.end(), ref.begin() + 3 * third);
    ok &= check_true("bypass after switching off", tailUntouched, 0.0f);
  }

  if (ok)
  {
    std::printf("audio_effects_test passed\n");
    return EXIT_SUCCESS;
  }
  return EXIT_FAILURE;
}
