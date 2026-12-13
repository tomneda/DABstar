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
 * The original copyright information is acknowledged.
 */
#pragma once

#include "dab_constants.h"
#include "phasetable.h"
#include <fftw3.h>
#include <array>

/*
 * Coherent demodulation of the DQPSK carriers, an alternative to the differential demodulation in OfdmDecoder for weak,
 * stationary signals.
 *
 * The channel (amplitude and phase of every carrier) is estimated from the phase reference symbol (PRS), averaged over
 * frames (less if the channel changes from frame to frame, e.g. by drifting transmitters of a single frequency network)
 * and smoothed in the time domain (the impulse response is shorter than the guard interval). Before averaging,
 * the estimate of the previous frames is turned to the timing and the phase of the current frame. Within the frame,
 * the phase drift (frequency offset) and the timing drift (sample clock) are tracked from symbol to symbol. The data
 * symbols are compared with this almost noise-free reference instead of with the noisy previous symbol, and the soft
 * bits of the phase difference are computed from the probabilities of the absolute phases of both symbols. The FIC
 * and the audio need up to 2 dB less SNR than with the differential demodulation (more with echoes). A channel that
 * changes within a frame (mobile reception) makes it worse.
 */
class CoherentDemod
{
public:
  CoherentDemod();
  ~CoherentDemod();

  // Forget the channel estimate (new channel, sync lost, mode switched)
  void reset();

  // iV: the PRS in FFT order (carrier k at index k mod cTu). Updates the channel estimate for the following data symbols of this frame.
  void process_prs(const TArrayTu& iV);

  // True once the channel estimate is usable for the soft bits of the data symbols of this frame
  [[nodiscard]] bool is_ready() const;

  // iV: data symbol iCurOfdmSymbIdx (1 .. cL-1) of the frame of the last PRS,
  // iGuardCorrSum: sum of x[n + cTu] * conj(x[n]) over the guard intervals (n = 0 .. cTg-1) of all data symbols of
  // this frame up to this one, for the frequency offset.
  // iCalcConstellation: also calculate the constellation points of this symbol (only needed for the IQ scope).
  // Has to be called for every data symbol of the frame (also if is_ready() is false, so that the channel can be tracked).
  // Afterwards (if is_ready()) get_soft_bit_real(fftIdx) and get_soft_bit_imag(fftIdx) are the soft bits of the two bits
  // of the carrier in FFT bin fftIdx, scaled to the soft bit range but not limited (> 0: bit 1).
  void demodulate(const TArrayTu& iV, i32 iCurOfdmSymbIdx, const cf32& iGuardCorrSum, bool iCalcConstellation);

  [[nodiscard]] f32 get_soft_bit_real(i32 iFftIdx) const { return mSoftBitRe[iFftIdx]; }
  [[nodiscard]] f32 get_soft_bit_imag(i32 iFftIdx) const { return mSoftBitIm[iFftIdx]; }

  // Constellation point of the carrier in FFT bin fftIdx (only valid after demodulate() with iCalcConstellation and if
  // is_ready()): the channel-corrected phase difference to the previous symbol (pi/4 + n pi/2 like the differential
  // demodulation), normalized to the channel power of this carrier (unit circle) or to the mean channel level of all
  // carriers (shows the different carrier levels).
  [[nodiscard]] cf32 get_constellation_carr_normed(i32 iFftIdx) const { return mConstCarrNormed[iFftIdx]; }
  [[nodiscard]] cf32 get_constellation_mean_normed(i32 iFftIdx) const { return mConstMeanNormed[iFftIdx]; }

private:
  using TArrayK = std::array<cf32, cK>;

  // Carrier number k and FFT bin of carrier c = 0 .. cK-1
  std::array<i32, cK> mCarrier{};
  std::array<i32, cK> mFftBin{};
  TArrayK mPrs{};              // PRS of every carrier

  alignas(64) TArrayTu mFftInBuffer;
  alignas(64) TArrayTu mFftOutBuffer;
  fftwf_plan mFftPlanFwd;
  fftwf_plan mFftPlanBwd;

  // working buffers of _smooth_channel()
  std::array<f32, cTu> mTapPower{};
  std::array<f32, cTu> mTapPowerSorted{};
  std::array<bool, cTu> mTapInWindow{};
  i32 mTapPeak = 0; // strongest tap of the last _find_tap_window()

  std::array<f32, cTu> mSoftBitRe{};
  std::array<f32, cTu> mSoftBitIm{};
  TArrayTu mConstCarrNormed{};
  TArrayTu mConstMeanNormed{};

  i32 mFrames = 0;
  TArrayK mHRaw{};             // estimate of the last PRS only
  TArrayK mHAvg{};             // averaged over frames
  TArrayK mHSmooth{};          // mHAvg smoothed in the time domain
  TArrayK mReference{};        // conj(mHSmooth * mPrs)
  std::array<f32, cK> mNoiseVar{}; // noise power of every carrier
  std::array<f32, cK> mWeight{};   // 2 / mNoiseVar, smoothed
  TArrayK mCross{};            // mHRaw * conj(mHAvg)
  f32 mChannelChange = 0.0f;   // mean tap power of the change of the channel from frame to frame (see _channel_alpha())
  f32 mSnr = 0.0f;             // mean SNR of the PRS, linear
  f32 mInvRmsChannel = 0.0f;   // 1 / RMS of |mHSmooth| over all carriers (for the constellation)

  // Per carrier: probabilities of the four absolute phases of the previous symbol
  std::array<std::array<f32, 4>, cK> mPrevious{};
  // Phase drift since the PRS: common to all carriers, and per carrier number (timing)
  f32 mCommonPhase = 0.0f;
  f32 mTimingPhase = 0.0f;
  // Change of the timing per symbol
  f32 mTimingRate = 0.0f;
  // Noise of the data symbols relative to the noise of the PRS
  f32 mDataNoise = 1.0f;
  TArrayK mSymbol{};           // carriers without channel and PRS
  TArrayK mResidual{};         // mSymbol without the decided phases
  TArrayK mResidualFine{};     // mResidual after removing the timing measured with folding
  TArrayK mRotations{};        // see _rotation()

  void _smooth_channel();
  void _find_tap_window(const TArrayTu& iTime); // mTapPower and mTapInWindow of the impulse response iTime
  [[nodiscard]] f32 _channel_alpha(const cf32& iCommonRotation); // weight of the new PRS in the average of the channel
  void _rotation(f32 iPhase, f32 iSlope, TArrayK& oV) const;
  [[nodiscard]] f32 _timing_rotation(); // Phase per carrier between the new and the averaged estimate
  void _ifft(); // normalized backward FFT from mFftInBuffer to mFftOutBuffer
};
