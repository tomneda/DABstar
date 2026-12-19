/*
 * Test of the coherent demodulation (CoherentDemod) with synthetic DAB mode I frames.
 *
 * The channel has two paths like a single frequency network: a main path and an echo. In the static case the channel
 * stays the same; in the drifting case the phase of the echo against the main path changes from frame to frame
 * (transmitters not exactly on the same frequency). The long pre-echo arrives more than cTu/4 before the main path.
 * In the fourth case the FFT window does not start at a path but some samples before the main path.
 * The coherent demodulation has to be better than the plain differential demodulation in these cases.
 * In the fifth and sixth case the sample clock of the receiver is wrong: the data symbols move in time from symbol to
 * symbol (at a normal and at a low SNR).
 * The last case is an artificial recording: the PRS repeats exactly (no noise), the data symbols have a little noise
 * and a random level each. Almost no soft bit may be close to zero there.
 */
#include "coherent_demod.h"
#include "phasetable.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <numbers>
#include <random>
#include <vector>

namespace
{
constexpr i32 cWarmupFrames = 5;   // frames to build up the channel estimate, not counted

class GaussRandom
{
public:
  explicit GaussRandom(const u32 iSeed) : mGen(iSeed) {}

  // Complex Gaussian noise with the power iSigma^2. Box-Muller with the fully specified mt19937, so the result does
  // not depend on the standard library.
  [[nodiscard]] cf32 complex_gauss(const f32 iSigma)
  {
    const f64 u1 = ((f64)mGen() + 1.0) / 4294967297.0;
    const f64 u2 = (f64)mGen() / 4294967296.0;
    const f64 r = std::sqrt(-2.0 * std::log(u1)) * (f64)iSigma * F_SQRT1_2;
    return { (f32)(r * std::cos(2.0 * std::numbers::pi * u2)), (f32)(r * std::sin(2.0 * std::numbers::pi * u2)) };
  }

  // Real Gaussian with the standard deviation 1
  [[nodiscard]] f32 gauss() { return complex_gauss(std::numbers::sqrt2_v<f32>).real(); }

  [[nodiscard]] u32 next() { return mGen(); }

private:
  std::mt19937 mGen;
};

struct SChannel
{
  f32 echoLevel = 0.0f;         // relative to the main path
  i32 echoDelay = 0;            // samples after the main path
  f32 echoPhaseStepDeg = 0.0f;  // standard deviation of the change of the echo phase from frame to frame
  i32 mainDelay = 0;            // samples between the start of the FFT window and the main path
  f32 snrDb = 10.0f;            // per carrier
  f32 maxBerRatio = 0.9f;       // largest allowed coherent BER relative to the differential one
  bool noiseFreePrs = false;    // the PRS has no noise (artificial recording)
  f32 symbolLevelSpread = 0.0f; // the level of each data symbol is 1 minus up to this (random)
  f32 timingDrift = 0.0f;       // samples per symbol that the data symbols move against the PRS (sample clock error)
  i32 frames = 10;              // simulated frames (including cWarmupFrames), the BER of most channels is stable after 10 frames
};

struct SBitErrors
{
  i32 coherent = 0;
  i32 differential = 0;
  i32 bits = 0;
  i32 weakSoftBits = 0;         // coherent soft bits below cWeakSoftBit
};

constexpr f32 cWeakSoftBit = 8.0f;

// Phase difference pi/4 + iN pi/2 (iN = 0 .. 3) -> the two bits (see CoherentDemod: > 0 of the soft bit is bit 1)
bool bit_real(const i32 iN) { return iN == 1 || iN == 2; }
bool bit_imag(const i32 iN) { return iN == 2 || iN == 3; }

SBitErrors run(const SChannel& iChannel)
{
  CoherentDemod demod;
  GaussRandom rnd(4711);

  const f32 meanPower = 1.0f + iChannel.echoLevel * iChannel.echoLevel;
  const f32 noiseSigma = std::sqrt(meanPower * std::pow(10.0f, -iChannel.snrDb / 10.0f));

  std::vector<i32> carrierBins;
  for (i32 k = -cK / 2; k <= cK / 2; ++k)
  {
    if (k != 0)
    {
      carrierBins.push_back((k + cTu) % cTu);
    }
  }

  TArrayTu channel{};
  TArrayTu tx{};
  TArrayTu rx{};
  TArrayTu rxPrev{};
  std::vector<i32> data(cTu, 0);
  SBitErrors errors;
  f32 echoPhase = 0.3f;

  for (i32 frame = 0; frame < iChannel.frames; ++frame)
  {
    // the phase of the echo changes randomly from frame to frame by about iEchoPhaseStepDeg
    echoPhase += rnd.gauss() * iChannel.echoPhaseStepDeg * F_RAD_PER_DEG;

    for (const i32 bin : carrierBins)
    {
      const i32 k = (bin < cTu / 2 ? bin : bin - cTu);
      const cf32 echo = iChannel.echoLevel * cmplx_from_phase(echoPhase - F_2_M_PI * (f32)(k * iChannel.echoDelay) / (f32)cTu);
      channel[bin] = (cf32(1.0f, 0.0f) + echo) * cmplx_from_phase(-F_2_M_PI * (f32)(k * iChannel.mainDelay) / (f32)cTu);
      tx[bin] = PhaseTable::cRefTable[bin];
      rx[bin] = channel[bin] * tx[bin] + (iChannel.noiseFreePrs ? cf32(0.0f, 0.0f) : rnd.complex_gauss(noiseSigma));
    }
    demod.process_prs(rx);

    for (i32 symbIdx = 1; symbIdx < cL; ++symbIdx)
    {
      rxPrev = rx;
      const f32 level = 1.0f - iChannel.symbolLevelSpread * (f32)(rnd.next() & 0xFFFF) / 65536.0f;
      const f32 delay = iChannel.timingDrift * (f32)symbIdx;
      for (const i32 bin : carrierBins)
      {
        const i32 k = (bin < cTu / 2 ? bin : bin - cTu);
        data[bin] = (i32)(rnd.next() & 3);
        tx[bin] *= cmplx_from_phase(F_M_PI_4 + (f32)data[bin] * F_M_PI_2);
        rx[bin] = level * channel[bin] * cmplx_from_phase(-F_2_M_PI * (f32)k * delay / (f32)cTu) * tx[bin] + rnd.complex_gauss(noiseSigma);
      }
      demod.demodulate(rx, symbIdx, cf32(1.0f, 0.0f), false);

      if (frame < cWarmupFrames || !demod.is_ready())
      {
        continue;
      }

      for (const i32 bin : carrierBins)
      {
        const cf32 diff = rx[bin] * std::conj(rxPrev[bin]);
        errors.differential += ((diff.real() < 0.0f) != bit_real(data[bin])) + ((diff.imag() < 0.0f) != bit_imag(data[bin]));
        errors.coherent += ((demod.get_soft_bit_real(bin) > 0.0f) != bit_real(data[bin])) + ((demod.get_soft_bit_imag(bin) > 0.0f) != bit_imag(data[bin]));
        errors.bits += 2;
        errors.weakSoftBits += (std::abs(demod.get_soft_bit_real(bin)) < cWeakSoftBit) + (std::abs(demod.get_soft_bit_imag(bin)) < cWeakSoftBit);
      }
    }
  }
  return errors;
}

bool check(const char* const iName, const SChannel& iChannel)
{
  const SBitErrors e = run(iChannel);
  const f32 berCoherent = (f32)e.coherent / (f32)e.bits;
  const f32 berDifferential = (f32)e.differential / (f32)e.bits;
  std::printf("%s: BER coherent %.4f, differential %.4f\n", iName, berCoherent, berDifferential);

  // Before the adaptive channel averaging the coherent BER of the drifting channel was about 1.16 times the differential
  // one, before the tap window covered the whole impulse response that of the long pre-echo about 4.8 times, before
  // the band edge correction followed the strongest path that of the FFT window before the main path about 1.26 times,
  // and before the phase differences of the timing measurement were folded that of the sample clock error about 3.2 times
  if (e.bits == 0 || berCoherent >= iChannel.maxBerRatio * berDifferential)
  {
    std::fprintf(stderr, "%s: the coherent demodulation is not clearly better than the differential one\n", iName);
    return false;
  }
  return true;
}

bool check_noise_free_prs(const char* const iName, const SChannel& iChannel)
{
  const SBitErrors e = run(iChannel);
  const f32 berCoherent = (f32)e.coherent / (f32)e.bits;
  const f32 berDifferential = (f32)e.differential / (f32)e.bits;
  const f32 weak = (f32)e.weakSoftBits / (f32)e.bits;
  std::printf("%s: BER coherent %.4f, differential %.4f, weak soft bits %.4f\n", iName, berCoherent, berDifferential, weak);

  // Before the noise power had a lower limit, about 40 % of the soft bits were weak (no audio from such a recording)
  if (e.bits == 0 || berCoherent > berDifferential || weak > 0.01f)
  {
    std::fprintf(stderr, "%s: the soft bits of the coherent demodulation are not reliable\n", iName);
    return false;
  }
  return true;
}
}

// The test is split into two runs (see tests/CMakeLists.txt), so the long running channels can be skipped with "ctest -LE long":
// - without argument: the channels which need only a few frames (about 1 s in a release build)
// - with "--long": the channels whose estimates need many frames to settle (about 1 s more)
int main(const int argc, char** const argv)
{
  const bool isLongRun = (argc > 1 && std::strcmp(argv[1], "--long") == 0);

  if (isLongRun)
  {
    // the static SFN channel with a sample clock error at a low SNR: the timing measured again without folding must not lead
    // the timing rate to a wrong value (the timing rate needs many frames to settle at this SNR)
    const bool ok = check("sample clock error at low SNR", { .echoLevel = 0.6f, .echoDelay = 249, .snrDb = 3.0f, .maxBerRatio = 0.95f, .timingDrift = 0.17f, .frames = 60 });
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
  }

  // echo of about -4.4 dB 249 samples (about 120 us) after the main path
  bool ok = check("static SFN channel", { .echoLevel = 0.6f, .echoDelay = 249 });
  ok &= check("drifting SFN channel", { .echoLevel = 0.6f, .echoDelay = 249, .echoPhaseStepDeg = 40.0f });
  // echo of about -8 dB 651 samples (about 318 us) before the main path
  ok &= check("long pre-echo channel", { .echoLevel = 0.4f, .echoDelay = -651 });
  // the static SFN channel at a low SNR, the FFT window starts 22 samples before the main path (the coherent gain is
  // smaller at this SNR)
  ok &= check("FFT window before the main path", { .echoLevel = 0.6f, .echoDelay = 249, .mainDelay = 22, .snrDb = 3.0f, .maxBerRatio = 0.95f });
  // the static SFN channel, the sample clock is 65 ppm wrong: the data symbols move by 0.17 samples per symbol
  // (2025-01-25_190729_6B.uff, about 13 samples until the end of the frame)
  ok &= check("sample clock error", { .echoLevel = 0.6f, .echoDelay = 249, .timingDrift = 0.17f });
  // flat channel, the PRS without noise, the data symbols at 25 dB SNR and with levels from 1 down to 0.7
  ok &= check_noise_free_prs("noise-free PRS", { .snrDb = 25.0f, .noiseFreePrs = true, .symbolLevelSpread = 0.3f });
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
