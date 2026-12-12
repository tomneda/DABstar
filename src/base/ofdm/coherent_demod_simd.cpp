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

#ifdef HAVE_SSE_OR_AVX

#include "coherent_demod_simd.h"
#include <algorithm>
#include <cmath>

// The constants and the algorithm are the same as in coherent_demod.cpp (see there for the explanations)
constexpr f32 cChannelAlpha = 0.15f;
constexpr f32 cChannelChangeAlpha = 0.3f;
constexpr f32 cNoiseAlpha = 0.2f;
constexpr i32 cNoiseSmoothing = 8;
// Lower limit of the noise power: the mean channel power divided by this (40 dB SNR). The PRS of an artificial
// recording without noise repeats exactly, its noise estimate is only rounding noise, which differs by orders of
// magnitude from carrier to carrier: the weights of the carriers would be random, and the noise of the data symbols
// (relative to the PRS noise) would be dominated by the carriers with the smallest estimate, so that most soft bits
// would be almost zero (2026-01-29_171239_12A.uff: 40 % below 8, no audio).
constexpr f32 cMaxSnr = 1.0e4f;
constexpr f32 cTapThreshold = 64.0f;
constexpr i32 cTapMargin = 16;
constexpr f32 cMaxPowerChange = 4.0f;
constexpr f32 cMinCorrelation = 0.25f;
constexpr i32 cTrackingDistance = 256;
constexpr i32 cCoarseTrackingDistance = 32;
constexpr f32 cTimingGain = 0.5f;
constexpr f32 cRateGain = 0.03f;
constexpr f32 cDataNoiseAlpha = 0.05f;
constexpr f32 cMaxLogLikelihood = 15.0f;
constexpr f32 cMinProbability = 1e-15f;
constexpr f32 cMaxTimingRate = 0.001f;
constexpr f32 cLlrScale = 16.0f;

CoherentDemod::CoherentDemod(const FreqInterleaver& iFreqInterleaver, const TArrayTu& iRefTable)
{
  // FFTW_MEASURE overwrites the buffers while planning, so the plans have to be created before the buffers are used
  // (the same plans as in PhaseReference, so they are taken from the FFTW wisdom)
  mFftPlanFwd = fftwf_plan_dft_1d(cTu, (fftwf_complex*)mFftInBuffer.data(), (fftwf_complex*)mFftOutBuffer.data(), FFTW_FORWARD, FFTW_MEASURE);
  mFftPlanBwd = fftwf_plan_dft_1d(cTu, (fftwf_complex*)mFftInBuffer.data(), (fftwf_complex*)mFftOutBuffer.data(), FFTW_BACKWARD, FFTW_MEASURE);

  // Tables of the carriers in the order of the nominal carrier index (the order of the soft bits): FFT bin, frequency
  // index, carrier number k and PRS phase.
  // carrier number k of the frequency index c = 0 .. cK-1 (lowest frequency first, no carrier at k = 0)
  auto carrier_of_freq_idx = [](const i32 iC) { return iC < cK / 2 ? iC - cK / 2 : iC - cK / 2 + 1; };

  for (i16 nomCarrIdx = 0; nomCarrIdx < cK; ++nomCarrIdx)
  {
    const i16 k = iFreqInterleaver.map_k_to_fft_bin(nomCarrIdx); // -cK/2 .. cK/2 without 0
    assert(k != 0 && k >= -cK / 2 && k <= cK / 2);
    const i16 fftBin = (k < 0 ? k + cTu : k);
    const i16 freqIdx = (k < 0 ? k + cK / 2 : k + cK / 2 - 1);
    assert(carrier_of_freq_idx(freqIdx) == k);
    mFftBin[nomCarrIdx] = fftBin;
    mFreqToNom[freqIdx] = nomCarrIdx;
    mCarrier[nomCarrIdx] = (f32)k;
    mPrs[nomCarrIdx] = iRefTable[fftBin];
  }

  // carrier pairs with a fixed distance (the gap at k = 0 makes the distance of the pairs across it one larger, they are not used)
  auto make_pairs = [&](const i32 iDistance, std::vector<i16>& oLow, std::vector<i16>& oHigh)
  {
    for (i32 c = 0; c + iDistance < cK; ++c)
    {
      if (carrier_of_freq_idx(c + iDistance) - carrier_of_freq_idx(c) == iDistance)
      {
        oLow.push_back(mFreqToNom[c]);
        oHigh.push_back(mFreqToNom[c + iDistance]);
      }
    }
  };
  make_pairs(cTrackingDistance, mPairLowFine, mPairHighFine);
  make_pairs(cCoarseTrackingDistance, mPairLowCoarse, mPairHighCoarse);

  // Constant inputs of the vector operations
  mPairLow.fill_zeros();
  mPairHigh.fill_zeros();
  mOnes.fill(cf32(1.0f, 0.0f));
  mHAvg.fill_zeros();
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

void CoherentDemod::_phasor(const f32 iPhase, const f32 iSlope, SimdVec<cf32>& oV)
{
  // oV[i] = exp(j (iPhase + iSlope * k)) with the carrier number k of carrier i. Multiplied conjugated with a carrier,
  // it removes a common phase and a timing offset (phase growing linearly with k), like _rotation() in coherent_demod.cpp.
  mPhase.set_multiply_vector_and_scalar_each_element(mCarrier, iSlope);
  mPhase.modify_add_scalar_each_element(iPhase);
  oV.set_unit_phasor_each_element(mPhase);
}

void CoherentDemod::reset()
{
  // The next PRS starts a new channel estimate
  mFrames = 0;
  mTimingRate = 0.0f;
  mDataNoise = 1.0f;
}

void CoherentDemod::process_prs(const SimdVec<cf32>& iV)
{
  // 1. Raw channel estimate of every carrier (received PRS times the conjugated known PRS) and the powers of the new
  //    and the averaged estimate
  mHRaw.set_multiply_conj_each_element(iV, mPrs);
  mTmp1.set_squared_magnitude_each_element(mHRaw);
  const f32 rawPower = mTmp1.get_sum_of_elements();
  mTmp1.set_squared_magnitude_each_element(mHAvg);
  const f32 avgPower = mTmp1.get_sum_of_elements();

  // 2. A large change of the power (gain changed, other channel) starts a new average
  if (mFrames > 0 && (rawPower > cMaxPowerChange * avgPower || cMaxPowerChange * rawPower < avgPower))
  {
    mFrames = 0;
  }

  // First frame of an average: the raw estimate is taken as it is (is_ready() stays false for this frame)
  if (mFrames == 0)
  {
    mHAvg.set_copy(mHRaw);
    mFrames = 1;
    _smooth_channel();
    return;
  }

  // 3. Turn the average to the timing and the phase of this frame
  const f32 phasePerCarrier = _timing_rotation();
  _phasor(0.0f, phasePerCarrier, mPhasor);
  mHAvg.set_multiply_each_element(mHAvg, mPhasor);
  const cf32 common = mHRaw.get_conj_dot_product(mHAvg); // sum of mHRaw * conj(mHAvg)
  const cf32 commonRotation = norm_to_length_one(common); // oscillator phase change since the last PRS

  // 4. A different channel hardly correlates with the average
  if (std::abs(common) < cMinCorrelation * std::sqrt(rawPower * avgPower))
  {
    mHAvg.set_copy(mHRaw);
    mFrames = 1;
    _smooth_channel();
    return;
  }

  // 5. Weights of the averages. Equal weights for the first frames, then exponential with a weight that follows the changes of the channel
  const f32 channelAlpha = _channel_alpha(commonRotation);
  const f32 alpha = std::max(channelAlpha, 1.0f / (f32)(mFrames + 1));
  const f32 remaining = std::max(channelAlpha / (2.0f - channelAlpha), 1.0f / (f32)mFrames);
  const f32 noiseScale = 1.0f / (1.0f + remaining);
  const f32 beta = std::max(cNoiseAlpha, 1.0f / (f32)mFrames);

  // 6. Turn the average to the oscillator phase of this frame, average the noise power of the difference between the
  //    new and the averaged estimate over the frames (beta), then add the new estimate to the average (alpha)
  mHAvg.modify_multiply_scalar_each_element(commonRotation);
  mTmpCmplx.set_subtract_each_element(mHRaw, mHAvg);
  mTmp1.set_squared_magnitude_each_element(mTmpCmplx);
  mTmp1.modify_multiply_scalar_each_element(noiseScale); // noise power of the difference of the new and the averaged estimate
  if (mFrames == 1)
  {
    mNoiseVar.set_copy(mTmp1);
  }
  else
  {
    mNoiseVar.modify_mean_filter_each_element(mTmp1, beta);
  }
  mHAvg.modify_mean_filter_each_element(mHRaw, alpha);
  ++mFrames;

  // 7. Remove most of the noise of the average in the time domain: gives mHSmooth and mReference for the data symbols
  _smooth_channel();
  // 8. Weights of the carriers and SNR from the noise power
  _update_weights();
}

void CoherentDemod::_update_weights()
{
  // Noise power, averaged over neighbouring carriers (in frequency order). The soft bits of a carrier are weighted with 2 / noise power.
  mNoisePrefixSum[0] = 0.0;
  for (i32 c = 0; c < cK; ++c)
  {
    mNoisePrefixSum[c + 1] = mNoisePrefixSum[c] + (f64)mNoiseVar[mFreqToNom[c]];
  }

  // Channel power |H|^2 of every carrier: the amplitude of the decided phase in demodulate()
  mH2.set_squared_magnitude_each_element(mHSmooth);

  const f32 signalSum = mH2.get_sum_of_elements();
  const f32 minNoise = signalSum / ((f32)cK * cMaxSnr); // see cMaxSnr
  f32 noiseSum = 0.0f;
  mErrCount = 0;
  for (i32 c = 0; c < cK; ++c)
  {
    const i32 first = std::max(0, c - cNoiseSmoothing);
    const i32 last = std::min(cK - 1, c + cNoiseSmoothing);
    const f32 n = std::max((f32)((mNoisePrefixSum[last + 1] - mNoisePrefixSum[first]) / (f64)(last - first + 1)), minNoise);
    const i16 i = mFreqToNom[c];
    const f32 w = (n > 0.0f ? 2.0f / n : 0.0f);
    const f32 h2 = mH2[i];
    mWeight[i] = w;
    // Scale of the squared distance to the nearest phase, so that it is the noise relative to the PRS noise
    if (h2 > 0.0f && w > 0.0f)
    {
      mErrScale[i] = w / (2.0f * h2);
      ++mErrCount;
    }
    else
    {
      mErrScale[i] = 0.0f;
    }
    noiseSum += n;
  }
  // Mean SNR of the PRS (reliability of the timing measurement) and the scale of the constellation
  mSnr = (noiseSum > 0.0f ? signalSum / noiseSum : 0.0f);
  mInvRmsChannel = (signalSum > 0.0f ? 1.0f / std::sqrt(signalSum / (f32)cK) : 0.0f);
}

f32 CoherentDemod::_timing_rotation()
{
  // Cross-spectrum of the new and the averaged estimate, its IFFT has the maximum at the timing difference
  mCross.set_multiply_conj_each_element(mHRaw, mHAvg);

  // The IFFT of the cross-spectrum is the cross-correlation of both impulse responses over the time lag
  mFftInBuffer.fill(cf32(0.0f, 0.0f));
  for (i32 i = 0; i < cK; ++i)
  {
    mFftInBuffer[mFftBin[i]] = mCross[i];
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
  const i32 lag = (peak < cTu / 2 ? peak : peak - cTu);
  constexpr f32 step = F_2_M_PI / (f32)cTu;

  // Fraction of a sample: ternary search for the maximum of the correlation within the main lobe
  auto correlation = [this](const f32 iSlope)
  {
    _phasor(0.0f, iSlope, mPhasor);
    return std::norm(mCross.get_conj_dot_product(mPhasor)); // sum of mCross * exp(-j iSlope k)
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
  // Taps above the noise anywhere in the cyclic impulse response, each with a margin (see coherent_demod.cpp)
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
  // Kalman gain 1 - r / s for a channel that changes from frame to frame (see coherent_demod.cpp): r is the noise of
  // the taps of the new estimate outside the impulse response window, s the power of the change within it.
  // Impulse response of the new estimate and its tap window:
  mFftInBuffer.fill(cf32(0.0f, 0.0f));
  for (i32 i = 0; i < cK; ++i)
  {
    mFftInBuffer[mFftBin[i]] = mHRaw[i];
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
  for (i32 i = 0; i < cK; ++i)
  {
    mFftInBuffer[mFftBin[i]] = mHRaw[i] - mHAvg[i] * iCommonRotation;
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
  // About cChannelAlpha for a static channel, up to 1 if the channel changes much more than the noise
  return std::clamp(1.0f - noise / mChannelChange, cChannelAlpha, 1.0f);
}

void CoherentDemod::_smooth_channel()
{
  // The impulse response is short compared to cTu: keep only its taps (once per frame, the FFT order is needed)
  mFftInBuffer.fill(cf32(0.0f, 0.0f));
  for (i32 i = 0; i < cK; ++i)
  {
    mFftInBuffer[mFftBin[i]] = mHAvg[i];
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
  for (i32 i = 0; i < cK; ++i)
  {
    mHSmooth[i] = mFftOutBuffer[mFftBin[i]];
  }

  // Divide by the response of a single path at the strongest tap to the same window (band edges and the centre
  // carrier, see coherent_demod.cpp)
  mFftInBuffer.fill(cf32(0.0f, 0.0f));
  for (i32 i = 0; i < cK; ++i)
  {
    mPhasor[i] = cmplx_from_phase(-F_2_M_PI * (f32)((mFftBin[i] * mTapPeak) % cTu) / (f32)cTu);
    mFftInBuffer[mFftBin[i]] = mPhasor[i];
  }
  _ifft();
  for (i32 n = 0; n < cTu; ++n)
  {
    mFftInBuffer[n] = (mTapInWindow[n] ? mFftOutBuffer[n] : cf32(0.0f, 0.0f));
  }
  fftwf_execute(mFftPlanFwd);
  for (i32 i = 0; i < cK; ++i)
  {
    const f32 flat = std::real(mFftOutBuffer[mFftBin[i]] * std::conj(mPhasor[i]));
    if (flat > 0.1f)
    {
      mHSmooth[i] /= flat;
    }
    // Multiplied with a received carrier, this removes the channel phase and the PRS phase (and weights with |H|^2)
    mReference[i] = std::conj(mHSmooth[i] * mPrs[i]);
  }
}

f32 CoherentDemod::_slope(const SimdVec<cf32>& iResidual, const std::vector<i16>& iLow, const std::vector<i16>& iHigh, const i32 iDistance, const bool iFold)
{
  // Mean phase difference of the carriers iDistance apart, per carrier. The unused end of mPairLow/mPairHigh stays 0.
  // iFold: the phase difference of each pair is folded into +-pi/4 as well (see coherent_demod.cpp).
  // Gather the pairs into contiguous vectors for the vector operations
  const u32 n = (u32)iLow.size();
  for (u32 j = 0; j < n; ++j)
  {
    mPairLow[j] = iResidual[iLow[j]];
    mPairHigh[j] = iResidual[iHigh[j]];
  }
  // Without folding: the phase of the sum of iResidual[high] * conj(iResidual[low])
  if (!iFold)
  {
    return std::arg(mPairHigh.get_conj_dot_product(mPairLow, n)) / (f32)iDistance;
  }
  // With folding: each difference is folded before summing
  mPairHigh.set_multiply_conj_each_element(mPairHigh, mPairLow);
  mPairHigh.set_fold_to_positive_real_axis_each_element(mPairHigh);
  return std::arg(mPairHigh.get_conj_dot_product(mOnes, n)) / (f32)iDistance; // sum of the folded differences
}

void CoherentDemod::demodulate(const SimdVec<cf32>& iV, const i32 iCurOfdmSymbIdx, const cf32& iGuardCorrSum, const bool iCalcConstellation)
{
  if (!is_ready())
  {
    return; // the differential demodulation is used until the channel estimate is ready
  }

  // Start of the frame (first data symbol after the PRS)
  if (iCurOfdmSymbIdx == 1)
  {
    // The previous symbol is the PRS, it is known
    mQ[0].fill(1.0f);
    mQ[1].fill_zeros();
    mQ[2].fill_zeros();
    mQ[3].fill_zeros();
    mCommonPhase = 0.0f;
    mTimingPhase = 0.0f;
  }

  // 1. Prediction for this symbol: the guard interval correlation gives the common phase change per symbol, the
  //    timing grows by the timing rate.
  // 2. Remove the channel, the PRS and iCurOfdmSymbIdx * pi/4 with the predicted phase and timing drift (see coherent_demod.cpp).
  //    mSymbol is |H|^2 times one of the four absolute phases plus noise.
  mCommonPhase += std::arg(iGuardCorrSum) * (f32)cTs / (f32)cTu;
  mTimingPhase += mTimingRate;
  _phasor(mCommonPhase + (f32)iCurOfdmSymbIdx * F_M_PI_4, mTimingPhase, mPhasor);
  mTmpCmplx.set_multiply_each_element(iV, mReference);
  mSymbol.set_multiply_conj_each_element(mTmpCmplx, mPhasor);

  // mResidual: what is left after removing the nearest of the four phases, weighted with the reliability of the carrier
  mFolded.set_fold_to_positive_real_axis_each_element(mSymbol);
  mResidual.set_multiply_real_each_element(mFolded, mWeight);

  // 3. Measure the rest of the timing (the error of the prediction).
  // Timing: carriers far apart are precise, carriers closer together resolve the ambiguity of the decisions
  const f32 coarse = _slope(mResidual, mPairLowCoarse, mPairHighCoarse, cCoarseTrackingDistance, true);
  constexpr f32 step = F_M_PI_2 / (f32)cTrackingDistance;
  f32 measuredFolded = _slope(mResidual, mPairLowFine, mPairHighFine, cTrackingDistance, true);
  measuredFolded += step * std::round((coarse - measuredFolded) / step);

  // 4. Refine the measurement: the rest after removing the measured timing again without folding (less noise at low SNR, see coherent_demod.cpp)
  _phasor(0.0f, measuredFolded, mPhasor);
  mTmpCmplx.set_multiply_conj_each_element(mSymbol, mPhasor);
  mFolded.set_fold_to_positive_real_axis_each_element(mTmpCmplx);
  mResidualFine.set_multiply_real_each_element(mFolded, mWeight);
  const f32 measured = measuredFolded + _slope(mResidualFine, mPairLowFine, mPairHighFine, cTrackingDistance, false);

  // 5. Track the timing and the common phase. The timing changes slowly, its measurement is noisy at low SNR, so
  //    only a part of it is corrected, weighted with the reliability.
  const f32 dataSnr = mSnr / std::max(1.0f, mDataNoise);
  const f32 reliability = dataSnr / (dataSnr + 2.0f);
  const f32 a = reliability * cTimingGain * measured;
  _phasor(0.0f, a, mPhasor);
  const f32 phase = std::arg(mResidual.get_conj_dot_product(mPhasor)); // rest of the common phase: sum of mResidual * exp(-j a k)

  // Both corrections are kept for the following symbols of this frame, the timing rate also for the following frames
  mTimingPhase += a;
  mCommonPhase += phase;
  mTimingRate += reliability * cRateGain * measuredFolded; // the rate follows the folded measurement only
  limit_symmetrically(mTimingRate, cMaxTimingRate);

  // v = mSymbol * exp(-j (phase + a k)) ~ |H|^2 times the absolute phase 0, pi/2, pi or 3 pi/2 of each carrier
  mV.set_multiply_conj_each_element(mSymbol, mPhasor);
  mV.modify_multiply_scalar_each_element(cmplx_from_phase(-phase));

  // 6. Noise of the data symbols (distance to the nearest phases) relative to the noise of the PRS. The weights are
  //    lowered by the averaged factor of the previous symbols (interference between symbols isn't in the PRS noise).
  const f32 noiseFactor = std::max(1.0f, mDataNoise);
  mFolded.set_fold_to_positive_real_axis_each_element(mV);
  mFolded.store_to_real_and_imag_each_element(mRe, mIm);
  mRe.set_subtract_each_element(mRe, mH2);                  // the nearest phase is at |H|^2 on the positive real axis
  mTmp1.set_squared_magnitude_of_elements(mRe, mIm);
  const f32 relativeError = mTmp1.get_dot_product(mErrScale);

  // 7. Soft bits.
  // Log-likelihoods w Re(v), w Im(v) of the absolute phases, scaled down if necessary
  mV.store_to_real_and_imag_each_element(mRe, mIm);
  mW.set_multiply_vector_and_scalar_each_element(mWeight, 1.0f / noiseFactor);
  mX.set_multiply_each_element(mRe, mW);
  mY.set_multiply_each_element(mIm, mW);
  mTmp1.set_abs_each_element(mX);
  mTmp2.set_abs_each_element(mY);
  mTmp1.set_max_each_element(mTmp1, mTmp2);
  mTmp1.modify_clamp_each_element(cMaxLogLikelihood, 1e30f);
  mTmp2.set_reciprocal_each_element(mTmp1);
  mTmp2.modify_multiply_scalar_each_element(cMaxLogLikelihood); // min(1, cMaxLogLikelihood / largest)
  mX.modify_multiply_each_element(mTmp2);
  mY.modify_multiply_each_element(mTmp2);

  // Probabilities of the absolute phases 0, pi/2, pi, 3 pi/2
  mP[0].set_exp_each_element(mX);
  mP[1].set_exp_each_element(mY);
  mP[2].set_reciprocal_each_element(mP[0]);
  mP[3].set_reciprocal_each_element(mP[1]);
  mTmp1.set_add_each_element(mP[0], mP[1]);
  mTmp1.set_add_each_element(mTmp1, mP[2]);
  mTmp1.set_add_each_element(mTmp1, mP[3]);
  mTmp2.set_reciprocal_each_element(mTmp1);
  for (auto& p : mP)
  {
    p.modify_multiply_each_element(mTmp2);
    p.modify_clamp_each_element(cMinProbability, 1.0f);
  }

  if (iCalcConstellation)
  {
    _calc_constellation(); // needs mQ of the previous symbol
  }

  // Probabilities of the phase differences n * pi/2 + pi/4 to the previous symbol (which is what DQPSK transmits):
  // pd[n] = sum_m q[m] p[(m + n) & 3] with the absolute phase probabilities q of the previous symbol (no hard decisions)
  for (i32 n = 0; n < 4; ++n)
  {
    mPd[n].set_multiply_each_element(mQ[0], mP[n]);
    for (i32 m = 1; m < 4; ++m)
    {
      mPd[n].modify_add_product_each_element(mQ[m], mP[(m + n) & 3]);
    }
  }

  // Log-likelihood ratios (> 0: bit 0) scaled to the soft bits (> 0: bit 1).
  // pi/4 and 7 pi/4 have a positive real part, pi/4 and 3 pi/4 a positive imaginary part.
  constexpr f32 tiny = 1e-30f;
  mTmp1.set_add_each_element(mPd[0], mPd[3]);
  mTmp2.set_add_each_element(mPd[1], mPd[2]);
  mTmp1.modify_add_scalar_each_element(tiny);
  mTmp2.modify_add_scalar_each_element(tiny);
  mTmp1.set_divide_each_element(mTmp1, mTmp2);
  mSoftBitRe.set_ln_each_element(mTmp1);
  mSoftBitRe.modify_multiply_scalar_each_element(-cLlrScale);

  mTmp1.set_add_each_element(mPd[0], mPd[1]);
  mTmp2.set_add_each_element(mPd[2], mPd[3]);
  mTmp1.modify_add_scalar_each_element(tiny);
  mTmp2.modify_add_scalar_each_element(tiny);
  mTmp1.set_divide_each_element(mTmp1, mTmp2);
  mSoftBitIm.set_ln_each_element(mTmp1);
  mSoftBitIm.modify_multiply_scalar_each_element(-cLlrScale);

  // The absolute phase probabilities of this symbol are the reference of the next symbol
  for (i32 m = 0; m < 4; ++m)
  {
    mQ[m].set_copy(mP[m]);
  }

  // 8. Noise of the data symbols relative to the PRS, averaged over the symbols (used from the next symbol on)
  if (mErrCount > 0)
  {
    mean_filter(mDataNoise, relativeError / (f32)mErrCount, cDataNoiseAlpha);
  }
}

void CoherentDemod::_calc_constellation()
{
  // exp(j (pi/4 - m pi/2)) for the most probable previous phase m
  static const cf32 toDifference[4] = { {  F_SQRT1_2,  F_SQRT1_2 }, {  F_SQRT1_2, -F_SQRT1_2 },
                                        { -F_SQRT1_2, -F_SQRT1_2 }, { -F_SQRT1_2,  F_SQRT1_2 } };

  for (i32 i = 0; i < cK; ++i)
  {
    i32 prevIdx = 0;
    for (i32 m = 1; m < 4; ++m)
    {
      if (mQ[m][i] > mQ[prevIdx][i]) prevIdx = m;
    }
    const cf32 d = mV[i] * toDifference[prevIdx]; // ~ |H|^2 times the phase difference
    const f32 h2 = mH2[i];
    if (h2 > 0.0f)
    {
      mConstCarrNormed[i] = d / h2;
      mConstMeanNormed[i] = d * (mInvRmsChannel / std::sqrt(h2)); // ~ |H| / RMS(|H|)
    }
    else
    {
      mConstCarrNormed[i] = mConstMeanNormed[i] = cf32(0.0f, 0.0f);
    }
  }
}

#endif // HAVE_SSE_OR_AVX
