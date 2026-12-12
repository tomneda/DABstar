/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * The coherent demodulator is based on the class CoherentDemodulator of the project welle.io
 * (https://github.com/AlbrechtL/welle.io, file src/backend/ofdm-decoder.cpp/.h). Many thanks to the welle.io team for
 * this contribution, which was the starting point!
 * In DABstar it was adapted to the programming style and the data structures and extended considerably: the channel
 * averaging follows the changes of the channel from frame to frame (Kalman gain), the impulse response window covers
 * all paths (also long pre-echoes), the band edge correction follows the strongest path, the noise estimate has a
 * lower limit (noise-free recordings) and there is a SIMD version.
 *
 * The original copyright is acknowledged.
 */

#include "coherent_demod.h"
#include <algorithm>
#include <cmath>

// Smallest weight of the newest PRS in the average of the channel estimate (static channel). The first frames are
// averaged with equal weights. A channel that changes from frame to frame gets a larger weight, see _channel_alpha().
constexpr f32 cChannelAlpha = 0.15f;
// Weight of a frame in the average of the change of the channel from frame to frame
constexpr f32 cChannelChangeAlpha = 0.3f;
// Weight of the newest PRS in the average of the noise power
constexpr f32 cNoiseAlpha = 0.2f;
// The noise power of a carrier is averaged over this many neighbours on each side
constexpr i32 cNoiseSmoothing = 8;
// Lower limit of the noise power: the mean channel power divided by this (40 dB SNR). The PRS of an artificial
// recording without noise repeats exactly, its noise estimate is only rounding noise, which differs by orders of
// magnitude from carrier to carrier: the weights of the carriers would be random, and the noise of the data symbols
// (relative to the PRS noise) would be dominated by the carriers with the smallest estimate, so that most soft bits
// would be almost zero (2026-01-29_171239_12A.uff: 40 % below 8, no audio).
constexpr f32 cMaxSnr = 1.0e4f;
// Taps of the impulse response that are kept: above this many times the median tap power (noise), and margin taps
// before and after. A lower threshold keeps more noise taps (7D recording at 3 dB SNR: 15 % less audio with 16 than
// with 64).
constexpr f32 cTapThreshold = 64.0f;
constexpr i32 cTapMargin = 16;
// A frame whose PRS power differs from the average by more than this factor, or whose correlation with the average
// is below cMinCorrelation, starts a new average (new channel, gain changed)
constexpr f32 cMaxPowerChange = 4.0f;
constexpr f32 cMinCorrelation = 0.25f;
// Distances of the carriers whose phase differences give the timing drift from symbol to symbol (precise, and without ambiguity)
constexpr i32 cTrackingDistance = 256;
constexpr i32 cCoarseTrackingDistance = 32;
// Weight of a timing measurement in the timing and in the timing rate, at high SNR. The measurement is noisy at low
// SNR: the weights are multiplied by SNR / (SNR + 2) (linear SNR, e.g. 0.5 at 3 dB).
constexpr f32 cTimingGain = 0.5f;
constexpr f32 cRateGain = 0.03f;
// Weight of a symbol in the average of the noise of the data symbols
constexpr f32 cDataNoiseAlpha = 0.05f;
// Limit of the log-likelihoods of the phases of a carrier
constexpr f32 cMaxLogLikelihood = 15.0f;
constexpr f32 cMinProbability = 1e-15f;
// Largest timing rate: 0.33 samples per symbol (130 ppm)
constexpr f32 cMaxTimingRate = 0.001f;
// The log-likelihood ratios are scaled with this factor to the range of the soft bits
constexpr f32 cLlrScale = 16.0f;

CoherentDemod::CoherentDemod()
{
  // FFTW_MEASURE overwrites the buffers while planning, so the plans have to be created before the buffers are used
  // (the same plans as in PhaseReference, so they are taken from the FFTW wisdom)
  mFftPlanFwd = fftwf_plan_dft_1d(cTu, (fftwf_complex*)mFftInBuffer.data(), (fftwf_complex*)mFftOutBuffer.data(), FFTW_FORWARD, FFTW_MEASURE);
  mFftPlanBwd = fftwf_plan_dft_1d(cTu, (fftwf_complex*)mFftInBuffer.data(), (fftwf_complex*)mFftOutBuffer.data(), FFTW_BACKWARD, FFTW_MEASURE);

  // Table of the used carriers c = 0 .. cK-1: carrier number k (-cK/2 .. -1, 1 .. cK/2, the centre carrier is not
  // used), its FFT bin (negative k at the end of the FFT output) and its phase in the PRS
  i32 c = 0;
  for (i32 k = -cK / 2; k <= cK / 2; ++k)
  {
    if (k == 0) continue;
    mCarrier[c] = k;
    mFftBin[c] = (k + cTu) % cTu;
    mPrs[c] = PhaseTable::cRefTable[mFftBin[c]];
    ++c;
  }
  assert(c == cK);
}

CoherentDemod::~CoherentDemod()
{
  fftwf_destroy_plan(mFftPlanBwd);
  fftwf_destroy_plan(mFftPlanFwd);
}

void CoherentDemod::_ifft()
{
  // Backward FFT of mFftInBuffer to mFftOutBuffer, scaled with 1/cTu, so that it is the inverse of the forward FFT
  fftwf_execute(mFftPlanBwd);

  constexpr f32 cScale = 1.0f / (f32)cTu;
  for (auto& v : mFftOutBuffer)
  {
    v *= cScale;
  }
}

void CoherentDemod::_rotation(const f32 iPhase, const f32 iSlope, TArrayK& oV) const
{
  // oV[c] = exp(-j (iPhase + iSlope * k)) with the carrier number k of carrier c. Multiplied with a carrier, it removes
  // a common phase (iPhase) and a phase growing linearly with the carrier number (iSlope, a timing offset of
  // iSlope * cTu / (2 pi) samples). Computed by repeated multiplication with exp(-j iSlope), one step per carrier
  // number (also across the unused centre carrier), instead of a sine and cosine per carrier.
  const cf32 step = cmplx_from_phase(-iSlope);
  cf32 r = cmplx_from_phase(-(iPhase + iSlope * (f32)mCarrier[0]));
  oV[0] = r;
  for (i32 c = 1; c < cK; ++c)
  {
    for (i32 k = mCarrier[c - 1]; k < mCarrier[c]; ++k)
    {
      r *= step;
    }
    oV[c] = r;
  }
}

void CoherentDemod::reset()
{
  // The next PRS starts a new channel estimate
  mFrames = 0;
  mTimingRate = 0.0f;
  mDataNoise = 1.0f;
}

bool CoherentDemod::is_ready() const
{
  return mFrames >= 2; // the channel estimate and the noise are known
}

void CoherentDemod::process_prs(const TArrayTu& iV)
{
  // 1. Raw channel estimate of every carrier: the received PRS divided by the known PRS (|PRS| = 1, so a multiplication
  //    with its conjugate). The powers of the new and the averaged estimate are compared below.
  f32 rawPower = 0.0f;
  f32 avgPower = 0.0f;
  for (i32 c = 0; c < cK; ++c)
  {
    mHRaw[c] = iV[mFftBin[c]] * std::conj(mPrs[c]);
    rawPower += std::norm(mHRaw[c]);
    avgPower += std::norm(mHAvg[c]);
  }

  // 2. A large change of the power (gain changed, other channel) starts a new average
  if (mFrames > 0 && (rawPower > cMaxPowerChange * avgPower || cMaxPowerChange * rawPower < avgPower))
  {
    mFrames = 0;
  }

  // First frame of an average: the raw estimate is taken as it is. There is no noise estimate yet, so is_ready() stays
  // false and the differential demodulation is used for this frame.
  if (mFrames == 0)
  {
    mHAvg = mHRaw;
    mFrames = 1;
    _smooth_channel();
    return;
  }

  // 3. Turn the average to the timing and the phase of this frame: a different FFT window position gives a phase that
  // grows linearly with the carrier number, the oscillator a common phase
  const f32 phasePerCarrier = _timing_rotation();
  cf32 common(0.0f, 0.0f);
  for (i32 c = 0; c < cK; ++c)
  {
    mHAvg[c] *= cmplx_from_phase(phasePerCarrier * (f32)mCarrier[c]);
    common += mHRaw[c] * std::conj(mHAvg[c]);
  }

  // Phase between the new and the (timing corrected) averaged estimate: the oscillator phase changed since the last PRS
  const cf32 commonRotation = norm_to_length_one(common);

  // 4. A different channel (other ensemble, other antenna) hardly correlates with the average; at 0 dB SNR the correlation is still about 0.7
  if (std::abs(common) < cMinCorrelation * std::sqrt(rawPower * avgPower))
  {
    mHAvg = mHRaw;
    mFrames = 1;
    _smooth_channel();
    return;
  }

  // 5. Weights of the averages. Equal weights for the first frames, then exponential with a weight that follows the changes of the channel
  const f32 channelAlpha = _channel_alpha(commonRotation);
  const f32 alpha = std::max(channelAlpha, 1.0f / (f32)(mFrames + 1));
  // The difference between the new and the averaged estimate contains the noise of both: the average of n frames
  // still has 1/n of the noise power, the exponential average alpha / (2 - alpha)
  const f32 remaining = std::max(channelAlpha / (2.0f - channelAlpha), 1.0f / (f32)mFrames);
  const f32 noiseScale = 1.0f / (1.0f + remaining);
  const f32 beta = std::max(cNoiseAlpha, 1.0f / (f32)mFrames);

  // 6. Per carrier: turn the average to the oscillator phase of this frame, take the noise power from the difference
  //    between the new and the averaged estimate (averaged over the frames with beta), then add the new estimate to
  //    the average with the weight alpha
  for (i32 c = 0; c < cK; ++c)
  {
    mHAvg[c] *= commonRotation;
    const f32 e = std::norm(mHRaw[c] - mHAvg[c]) * noiseScale; // noise power of the new estimate alone
    if (mFrames == 1)
    {
      mNoiseVar[c] = e;
    }
    else
    {
      mean_filter(mNoiseVar[c], e, beta);
    }
    mean_filter(mHAvg[c], mHRaw[c], alpha);
  }
  ++mFrames;

  // 7. Remove most of the noise of the average in the time domain: gives mHSmooth and mReference for the data symbols
  _smooth_channel();

  // 8. Noise power, averaged over neighbouring carriers, not below cMaxSnr. The soft bits of a carrier are weighted with 2 / noise power.
  f32 signalSum = 0.0f;
  for (i32 c = 0; c < cK; ++c)
  {
    signalSum += std::norm(mHSmooth[c]);
  }
  const f32 minNoise = signalSum / ((f32)cK * cMaxSnr);
  f32 noiseSum = 0.0f;
  for (i32 c = 0; c < cK; ++c)
  {
    const i32 first = std::max(0, c - cNoiseSmoothing);
    const i32 last = std::min(cK - 1, c + cNoiseSmoothing);
    f32 sum = 0.0f;
    for (i32 j = first; j <= last; ++j)
    {
      sum += mNoiseVar[j];
    }
    const f32 n = std::max(sum / (f32)(last - first + 1), minNoise);
    mWeight[c] = (n > 0.0f ? 2.0f / n : 0.0f);
    noiseSum += n;
  }
  // Mean SNR of the PRS (reliability of the timing measurement in demodulate()) and the scale of the constellation
  mSnr = (noiseSum > 0.0f ? signalSum / noiseSum : 0.0f);
  mInvRmsChannel = (signalSum > 0.0f ? 1.0f / std::sqrt(signalSum / (f32)cK) : 0.0f);
}

f32 CoherentDemod::_timing_rotation()
{
  // Cross-spectrum of the new and the averaged estimate. A timing difference of d samples makes it turn by
  // a = 2 pi d / cTu per carrier. The phase differences of neighbouring carriers would be biased by echoes whose
  // strength changes a little from frame to frame; the maximum of the cross-correlation is not.
  for (i32 c = 0; c < cK; ++c)
  {
    mCross[c] = mHRaw[c] * std::conj(mHAvg[c]);
  }

  // The IFFT of the cross-spectrum is the cross-correlation of both impulse responses over the time lag
  mFftInBuffer.fill(cf32(0.0f, 0.0f));
  for (i32 c = 0; c < cK; ++c)
  {
    mFftInBuffer[mFftBin[c]] = mCross[c];
  }
  _ifft();

  // Lag with the largest correlation (whole samples)
  const TArrayTu& time = mFftOutBuffer;
  i32 peak = 0;
  for (i32 n = 1; n < cTu; ++n)
  {
    if (std::norm(time[n]) > std::norm(time[peak]))
    {
      peak = n;
    }
  }
  // The IFFT has its maximum at n = -a cTu / (2 pi)
  const i32 lag = (peak < cTu / 2 ? peak : peak - cTu);
  constexpr f32 step = F_2_M_PI / (f32)cTu;

  // Fraction of a sample: ternary search for the maximum of the correlation within the main lobe
  auto correlation = [this](const f32 iSlope)
  {
    _rotation(0.0f, iSlope, mRotations);
    cf32 sum(0.0f, 0.0f);
    for (i32 c = 0; c < cK; ++c)
    {
      sum += mCross[c] * mRotations[c];
    }
    return std::norm(sum);
  };

  f32 low  = (f32)(-lag - 1) * step;
  f32 high = (f32)(-lag + 1) * step;
  for (i32 i = 0; i < 16; ++i)
  {
    const f32 m1 = low + (high - low) / 3.0f;
    const f32 m2 = high - (high - low) / 3.0f;
    if (correlation(m1) < correlation(m2))
    {
      low = m1;
    }
    else
    {
      high = m2;
    }
  }
  return (low + high) / 2.0f;
}

void CoherentDemod::_find_tap_window(const TArrayTu& iTime)
{
  /*
   * Taps above this many times the median tap power (noise), each with cTapMargin taps before and after. The paths
   * can be anywhere in the cyclic impulse response: an echo longer than cTu/4 (7A recording: -8 dB, 318 us before the
   * strongest path) is part of the channel. Only the clusters of taps are kept, not the whole span between them,
   * which removes more noise if the paths are far apart.
   */
  // Power of every tap and the strongest tap
  for (i32 n = 0; n < cTu; ++n)
  {
    mTapPower[n] = std::norm(iTime[n]);
  }
  const i32 peak = (i32)(std::ranges::max_element(mTapPower) - mTapPower.begin());
  mTapPeak = peak;

  // The median tap power is the noise level: most taps contain only noise
  mTapPowerSorted = mTapPower;
  std::nth_element(mTapPowerSorted.begin(), mTapPowerSorted.begin() + cTu / 2, mTapPowerSorted.end());
  const f32 threshold = cTapThreshold * mTapPowerSorted[cTu / 2];

  // Mark every tap above the threshold (and the strongest one) together with its margin, cyclically
  mTapInWindow.fill(false);
  for (i32 n = 0; n < cTu; ++n)
  {
    if (mTapPower[n] > threshold || n == peak)
    {
      for (i32 d = -cTapMargin; d <= cTapMargin; ++d)
      {
        mTapInWindow[(n + d + cTu) % cTu] = true;
      }
    }
  }
}

f32 CoherentDemod::_channel_alpha(const cf32& iCommonRotation)
{
  /*
   * The channel of a single frequency network changes from frame to frame if the transmitters are not exactly on the
   * same frequency: the phase between their signals drifts (11C recording: an echo of about -4 dB at 120 us that
   * turns by up to 60 degrees per frame). An average over many frames is then a mixture of old channels, worse than
   * the estimate of the last PRS alone.
   *
   * For a channel that changes randomly from frame to frame, the Kalman gain is 1 - r / s, with the noise power r
   * of the new estimate and the power s of the difference between the new and the averaged estimate (noise and
   * change of the channel). Both are measured on the taps of the impulse response window, which the smoothing keeps:
   * r from the noise of the taps outside the window, s from the taps of the difference inside it.
   */

  // Impulse response of the new estimate and its tap window
  mFftInBuffer.fill(cf32(0.0f, 0.0f));
  for (i32 c = 0; c < cK; ++c)
  {
    mFftInBuffer[mFftBin[c]] = mHRaw[c];
  }
  _ifft();
  _find_tap_window(mFftOutBuffer);

  // r: mean noise power per tap, from the taps outside the window
  f32 noise = 0.0f;
  i32 noiseTaps = 0;
  for (i32 n = 0; n < cTu; ++n)
  {
    if (!mTapInWindow[n])
    {
      noise += mTapPower[n];
      ++noiseTaps;
    }
  }

  // s: mean power per tap of the difference between the new and the averaged estimate, within the window
  mFftInBuffer.fill(cf32(0.0f, 0.0f));
  for (i32 c = 0; c < cK; ++c)
  {
    mFftInBuffer[mFftBin[c]] = mHRaw[c] - mHAvg[c] * iCommonRotation;
  }
  _ifft();

  f32 change = 0.0f;
  i32 changeTaps = 0;
  for (i32 n = 0; n < cTu; ++n)
  {
    if (mTapInWindow[n])
    {
      change += std::norm(mFftOutBuffer[n]);
      ++changeTaps;
    }
  }

  if (noiseTaps == 0 || changeTaps == 0)
  {
    return cChannelAlpha;
  }
  noise /= (f32)noiseTaps;
  change /= (f32)changeTaps;

  // s is averaged over some frames, a single difference is too noisy
  if (mFrames == 1)
  {
    mChannelChange = change;
  }
  else
  {
    mean_filter(mChannelChange, change, cChannelChangeAlpha);
  }

  if (mChannelChange <= 0.0f)
  {
    return cChannelAlpha;
  }
  // Kalman gain 1 - r / s: about 0 for a static channel (s is only noise, then cChannelAlpha), up to 1 if the channel
  // changes much more than the noise
  return std::clamp(1.0f - noise / mChannelChange, cChannelAlpha, 1.0f);
}

void CoherentDemod::_smooth_channel()
{
  // The impulse response is short compared to cTu: keep only its taps, which removes most of the noise of the estimate.
  // First the impulse response of the averaged estimate:
  mFftInBuffer.fill(cf32(0.0f, 0.0f));
  for (i32 c = 0; c < cK; ++c)
  {
    mFftInBuffer[mFftBin[c]] = mHAvg[c];
  }
  _ifft();

  // Keep only the taps within the window (mFftInBuffer and mFftOutBuffer are different buffers)
  const TArrayTu& time = mFftOutBuffer;
  _find_tap_window(time);
  for (i32 n = 0; n < cTu; ++n)
  {
    mFftInBuffer[n] = (mTapInWindow[n] ? time[n] : cf32(0.0f, 0.0f));
  }

  // Back to the frequency domain: the smoothed channel estimate
  fftwf_execute(mFftPlanFwd);
  for (i32 c = 0; c < cK; ++c)
  {
    mHSmooth[c] = mFftOutBuffer[mFftBin[c]];
  }

  /*
   * The window also smooths the edges of the band and the unused centre carrier into their empty neighbours.
   * Divide by the response of a single path to the same window. The path is put at the strongest tap: a path at tap 0
   * (a flat channel) is only right if the window covers tap 0. If the FFT window does not start at a path (7A
   * recording: the window 20 samples before the strongest path), the response is small but above the limit below, and
   * the division multiplies the estimate of many carriers by up to 10.
   */
  mFftInBuffer.fill(cf32(0.0f, 0.0f));
  for (i32 c = 0; c < cK; ++c)
  {
    mRotations[c] = cmplx_from_phase(-F_2_M_PI * (f32)((mFftBin[c] * mTapPeak) % cTu) / (f32)cTu);
    mFftInBuffer[mFftBin[c]] = mRotations[c];
  }
  _ifft();
  for (i32 n = 0; n < cTu; ++n)
  {
    mFftInBuffer[n] = (mTapInWindow[n] ? mFftOutBuffer[n] : cf32(0.0f, 0.0f));
  }
  fftwf_execute(mFftPlanFwd);
  for (i32 c = 0; c < cK; ++c)
  {
    const f32 flat = std::real(mFftOutBuffer[mFftBin[c]] * std::conj(mRotations[c]));
    if (flat > 0.1f)
    {
      mHSmooth[c] /= flat;
    }
    // Multiplied with a received carrier, this removes the channel phase and the PRS phase (and weights with |H|^2)
    mReference[c] = std::conj(mHSmooth[c] * mPrs[c]);
  }
}

void CoherentDemod::demodulate(const TArrayTu& iV, const i32 iCurOfdmSymbIdx, const cf32& iGuardCorrSum, const bool iCalcConstellation)
{
  if (!is_ready())
  {
    return; // the differential demodulation is used until the channel estimate is ready
  }

  // Start of the frame (first data symbol after the PRS)
  if (iCurOfdmSymbIdx == 1)
  {
    // The previous symbol is the PRS, it is known
    for (auto& p : mPrevious)
    {
      p = { 1.0f, 0.0f, 0.0f, 0.0f };
    }
    mCommonPhase = 0.0f;
    mTimingPhase = 0.0f;
  }

  /*
   * Symbol iCurOfdmSymbIdx has the phases of the PRS plus iCurOfdmSymbIdx * pi/4 plus a multiple of pi/2. Remove the
   * channel, the PRS and iCurOfdmSymbIdx * pi/4, then the four possible phases are 0, pi/2, pi, 3 pi/2.
   *
   * The channel estimate is from the PRS. Until the end of the frame a residual frequency offset turns all carriers
   * (common phase), and the error of the sample clock moves the symbols in time (a phase growing linearly with the
   * carrier number). Both are predicted, then the nearest phases are decided and what is left is measured.
   *
   * The decisions can't tell a phase rate from the same rate plus pi/2 per symbol (about 200 Hz), but then every phase
   * difference would be wrong. So the phase rate comes from the correlation of the guard intervals of this frame,
   * which has no such ambiguity. The timing rate (sample clock) is the same in every frame and is averaged.
   */

  // 1. Prediction for this symbol: the guard interval correlation of the frame so far gives the phase change per
  //    sample (residual frequency offset), times the symbol duration cTs the common phase change per symbol. The
  //    timing grows by the timing rate.
  mCommonPhase += std::arg(iGuardCorrSum) * (f32)cTs / (f32)cTu;
  mTimingPhase += mTimingRate;
  _rotation(mCommonPhase + (f32)iCurOfdmSymbIdx * F_M_PI_4, mTimingPhase, mRotations);

  // 2. Remove the channel, the PRS, iCurOfdmSymbIdx * pi/4 and the predicted drift. mSymbol is |H|^2 times one of the
  //    four absolute phases plus noise. mResidual is what is left after removing the nearest of these phases.
  for (i32 c = 0; c < cK; ++c)
  {
    mSymbol[c] = iV[mFftBin[c]] * mReference[c] * mRotations[c];
    // Remove the decided phase, weighted with the reliability
    mResidual[c] = fold_to_positive_real_axis(mSymbol[c]) * mWeight[c];
  }

  /*
   * 3. Measure the rest of the timing (the error of the prediction).
   * Timing: phase differences of carriers far apart are precise, but the decisions fold every phase into +-pi/4,
   * so a slope of pi/2 over the distance looks like none. Carriers closer together resolve this.
   * The phase difference of each pair is folded as well (iFold): where a timing error turns the phases across a sector
   * border between the two carriers, one of them is folded by pi/2 more than the other. Without folding these pairs
   * pull the sum towards 0 (and beyond), the measurement would see only a fraction of a larger timing error (sample
   * clock error of 65 ppm in 2025-01-25_190729_6B.uff: the timing rate ran to its limit with the wrong sign).
   */
  auto slope = [this](const TArrayK& iResidual, const i32 iDistance, const bool iFold)
  {
    cf32 sum(0.0f, 0.0f);
    for (i32 c = 0; c + iDistance < cK; ++c)
    {
      const i32 c2 = c + iDistance;
      if (mCarrier[c2] - mCarrier[c] == iDistance)
      {
        const cf32 difference = iResidual[c2] * std::conj(iResidual[c]);
        sum += (iFold ? fold_to_positive_real_axis(difference) : difference);
      }
    }
    return std::arg(sum) / (f32)iDistance;
  };

  // The coarse measurement (32 carriers apart) decides the multiple of the ambiguity step of the fine one (256 apart)
  const f32 coarse = slope(mResidual, cCoarseTrackingDistance, true);
  constexpr f32 step = F_M_PI_2 / (f32)cTrackingDistance;
  f32 measuredFolded = slope(mResidual, cTrackingDistance, true);
  measuredFolded += step * std::round((coarse - measuredFolded) / step);

  /*
   * 4. Refine the measurement.
   * The folded differences are noisier at low SNR: a pair whose phase difference is beyond +-pi/4 only because of the
   * noise is turned by pi/2. So the rest is measured again without folding, after removing the measured timing: the
   * rest is small then, there are hardly any pairs across a sector border. The timing rate follows the folded
   * measurement only, it would lock to a wrong rate otherwise (3 dB SNR with a sample clock error). Measuring with
   * folding only gave about 15 % more uncorrectable Reed-Solomon code words in the audio of weak recordings with
   * strong echoes (6C_NDR_NDS_BS_2026_10_31.raw, 7A_NDR_NDS_HAN_2026_10_31.raw).
   */
  _rotation(0.0f, measuredFolded, mRotations);
  for (i32 c = 0; c < cK; ++c)
  {
    mResidualFine[c] = fold_to_positive_real_axis(mSymbol[c] * mRotations[c]) * mWeight[c];
  }
  const f32 measured = measuredFolded + slope(mResidualFine, cTrackingDistance, false);

  // 5. Track the timing and the common phase.
  // The timing changes slowly, its measurement is noisy at low SNR: follow it slowly, otherwise the noise adds up from symbol to symbol
  const f32 dataSnr = mSnr / std::max(1.0f, mDataNoise);
  const f32 reliability = dataSnr / (dataSnr + 2.0f);
  const f32 a = reliability * cTimingGain * measured;
  // Rest of the common phase: mean phase of the residuals after removing the timing correction a
  _rotation(0.0f, a, mRotations);
  cf32 common(0.0f, 0.0f);
  for (i32 c = 0; c < cK; ++c)
  {
    common += mResidual[c] * mRotations[c];
  }
  const f32 phase = std::arg(common);

  // Both corrections are kept for the following symbols of this frame, the timing rate also for the following frames
  mTimingPhase += a;
  mCommonPhase += phase;
  mTimingRate += reliability * cRateGain * measuredFolded;
  limit_symmetrically(mTimingRate, cMaxTimingRate);

  // Rotation that removes the measured rest of this symbol (applied to mSymbol below)
  _rotation(phase, a, mRotations);

  // 6. The noise of the PRS doesn't contain the interference between symbols (echoes longer than the guard interval):
  // the PRS follows the almost empty null symbol. Measure the noise of the data symbols as the distance to the nearest
  // phases, relative to the noise of the PRS, and use the larger of both.
  const f32 noiseFactor = std::max(1.0f, mDataNoise);
  f32 relativeError = 0.0f;
  i32 counted = 0;

  // exp(j (pi/4 - m pi/2)) for the most probable previous phase m
  static const cf32 toDifference[4] = { {  F_SQRT1_2,  F_SQRT1_2 }, {  F_SQRT1_2, -F_SQRT1_2 },
                                        { -F_SQRT1_2, -F_SQRT1_2 }, { -F_SQRT1_2,  F_SQRT1_2 } };

  // 7. Soft bits of every carrier
  for (i32 c = 0; c < cK; ++c)
  {
    // v ~ |H|^2 times the absolute phase 0, pi/2, pi or 3 pi/2 of this carrier, plus noise
    const cf32 v = mSymbol[c] * mRotations[c];
    // Weight 2 / noise power, lower if the data symbols are noisier than the PRS
    const f32 w = mWeight[c] / noiseFactor;

    // Distance to the nearest phase (for the noise of the data symbols)
    const f32 h2 = std::norm(mHSmooth[c]);
    if (h2 > 0.0f && mWeight[c] > 0.0f)
    {
      const cf32 nearest = (std::abs(v.real()) >= std::abs(v.imag()) ? cf32(v.real() > 0.0f ? h2 : -h2, 0.0f)
                                                                       : cf32(0.0f, v.imag() > 0.0f ? h2 : -h2));
      // |H|^2 times the noise power of the PRS
      relativeError += std::norm(v - nearest) * mWeight[c] / (2.0f * h2);
      ++counted;
    }

    /*
     * Probabilities of the absolute phases 0, pi/2, pi, 3 pi/2, from their log-likelihoods w * Re(v), w * Im(v),
     * -w * Re(v), -w * Im(v). Both scaled down if necessary, so that exp() doesn't overflow and the products below
     * stay normal floats (denormal ones are very slow); log-likelihood ratios of 30 are far above what the soft bits can hold.
     */
    f32 x = w * v.real();
    f32 y = w * v.imag();
    const f32 largest = std::max(std::abs(x), std::abs(y));
    if (largest > cMaxLogLikelihood)
    {
      x *= cMaxLogLikelihood / largest;
      y *= cMaxLogLikelihood / largest;
    }
    const f32 ex = fast_exp(x);
    const f32 ey = fast_exp(y);
    std::array<f32, 4> p = { ex, ey, 1.0f / ex, 1.0f / ey };
    const f32 norm = 1.0f / (p[0] + p[1] + p[2] + p[3]);
    for (auto& pm : p)
    {
      pm = std::max(pm * norm, cMinProbability);
    }

    // Probabilities of the phase differences n * pi/2 + pi/4 to the previous symbol (which is what DQPSK transmits):
    // sum over the absolute phases m of the previous symbol with the probabilities q[m]. A previous symbol that was
    // uncertain makes the difference uncertain as well, there are no hard decisions.
    const auto& q = mPrevious[c];
    f32 pd[4];
    for (i32 n = 0; n < 4; ++n)
    {
      pd[n] = 0.0f;
      for (i32 m = 0; m < 4; ++m)
      {
        pd[n] += q[m] * p[(m + n) & 3];
      }
    }

    // The differences pi/4 and 7 pi/4 have a positive real part (bit 0), pi/4 and 3 pi/4 a positive imaginary part.
    // The log-likelihood ratios (> 0: bit 0) are scaled to the soft bits (> 0: bit 1).
    constexpr f32 tiny = 1e-30f;
    const i32 fftIdx = mFftBin[c];
    mSoftBitRe[fftIdx] = -cLlrScale * fast_log((pd[0] + pd[3] + tiny) / (pd[1] + pd[2] + tiny));
    mSoftBitIm[fftIdx] = -cLlrScale * fast_log((pd[0] + pd[1] + tiny) / (pd[2] + pd[3] + tiny));

    if (iCalcConstellation)
    {
      // v ~ |H|^2 times the absolute phase, turned by the most probable phase of the previous symbol to the phase difference
      const i32 prevIdx = (i32)(std::ranges::max_element(q) - q.begin());
      const cf32 d = v * toDifference[prevIdx];
      if (h2 > 0.0f)
      {
        mConstCarrNormed[fftIdx] = d / h2;
        mConstMeanNormed[fftIdx] = d * (mInvRmsChannel / std::sqrt(h2)); // ~ |H| / RMS(|H|)
      }
      else
      {
        mConstCarrNormed[fftIdx] = mConstMeanNormed[fftIdx] = cf32(0.0f, 0.0f);
      }
    }

    // The absolute phase probabilities of this symbol are the reference of the next symbol
    mPrevious[c] = p;
  }

  // 8. Noise of the data symbols relative to the PRS, averaged over the symbols (used from the next symbol on)
  if (counted > 0)
  {
    mean_filter(mDataNoise, relativeError / (f32)counted, cDataNoiseAlpha);
  }
}
