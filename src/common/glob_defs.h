/*
 * Copyright (c) 2023 by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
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

// Keep this Qt-free as also needed for Qt-free libs

#pragma once

#include "glob_data_types.h"
#include <bit>
#include <complex>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <numbers>
#include <span>
#ifndef _WIN32
  #include <alloca.h> // for make_vla(), on macOS not included indirectly
#endif


// "Mode 1" constants, other modes are not used anymore in the DAB standard
constexpr auto cL        =     76;  // blocks per frame
constexpr auto cK        =   1536;  // number carriers
constexpr auto cTn       =   2656;  // null length
constexpr auto cTF       = 196608;  // samples per frame (T_n + L * T_s)
constexpr auto cTs       =   2552;  // block length
constexpr auto cTu       =   2048;  // useful part, FFT length
constexpr auto cTg       =    504;  // guard length (T_s - T_u)
constexpr auto cCarrDiff =   1000;  // freq. dist. between each OFDM Bin in Hz

constexpr auto cBitsPerSymb       = 2;
constexpr auto cFicPerFrame       = 4;
constexpr auto cFibPerFic         = 3;
constexpr auto c2K            = cK * cBitsPerSymb;           // = 3072 Bits per symbol
constexpr auto cFicSizeVitIn  = c2K * 3 / 4;                 // = 2304 Bits (FIC size before Viterbi)
constexpr auto cFicSizeVitOut     = 768;                         // =  768 Bits (FIC size after Viterbi)
constexpr auto cFibSizeVitOut = cFicSizeVitOut / cFibPerFic; // =  256 Bits (FIB size after Viterbi)

using cf32 = std::complex<f32>;
using ci16 = std::complex<i16>;
using ci8  = std::complex<i8>;
using cu8  = std::complex<u8>;
using TArrayTu = std::array<cf32, cTu>;
using TArrayTn = std::array<cf32, cTn>;

// do not make this as a template as it freed the allocated stack buffer at once after call
#define make_vla(T, iSize) static_cast<T*>(alloca(iSize * sizeof(T))) // vla = variable length array on stack
#define make_vla_span(T, iSize) std::span<T>(make_vla(T, (iSize)), (iSize)) // same as make_vla() but as std::span (iSize is evaluated twice)

template<typename T> inline T conv_rad_to_deg(T iVal)
{
  return iVal * (T)(180.0 / std::numbers::pi);
}

template<typename T> inline T conv_deg_to_rad(T iVal)
{
  return iVal * (T)(std::numbers::pi / 180.0);
}

template<typename T> inline void limit_min_max(T& ioVal, T iMin, T iMax)
{
  if (ioVal < iMin)
  {
    ioVal = iMin;
  }
  else if (ioVal > iMax)
  {
    ioVal = iMax;
  }
}

template<typename T> inline void limit_symmetrically(T& ioVal, const T iLimit)
{
  if (ioVal > iLimit)
  {
    ioVal = iLimit;
  }
  else if (ioVal < -iLimit)
  {
    ioVal = -iLimit;
  }
}

template<typename T> static inline T fixround(f32 v)
{
  return static_cast<T>(std::roundf(v));
}

static inline bool is_indeterminate(f32 x)
{
  return x != x;
}

static inline f32 fast_abs_with_clip_det(cf32 z, bool& oClipped, f32 iClipLimit)
{
  // this is the former jan_abs() from Jan van Katwijk, should be faster than std::abs()... but is it really? (depends on the device)
  f32 re = real(z);
  f32 im = imag(z);

  if (re < 0)
  {
    re = -re;
  }
  if (im < 0)
  {
    im = -im;
  }
  if (re > im)
  {
    if (re > iClipLimit)
    {
      oClipped = true; // only overwrite this!
    }
    return re + 0.5f * im;
  }
  else
  {
    if (im > iClipLimit)
    {
      oClipped = true; // only overwrite this!
    }
    return im + 0.5f * re;
  }
}

inline cf32 norm_to_length_one(const cf32& iVal)
{
  const f32 length = std::abs(iVal);
  return (length == 0.0f ? 0.0f : iVal / length);
}

inline cf32 cmplx_from_phase(const f32 iPhase)
{
  return {std::cos(iPhase), std::sin(iPhase)};
  //return std::exp(cf32(0.0f, iPhase));
}

inline f32 fast_exp(f32 x)
{
  constexpr f32 a = (1 << 23) / 0.69314718f;
  constexpr f32 b = (1 << 23) * (127 - 0.043677448f);
  x = a * x + b;

  // Remove these lines if bounds checking is not needed
  constexpr f32 c = (1 << 23);
  constexpr f32 d = (1 << 23) * 255;
  if (x < c)
  {
    x = 0.0f;
  }
  if (x > d)
  {
    x = d;
  }

  return std::bit_cast<f32>(static_cast<std::uint32_t>(x));
}

// Assumes x > 0 and that it's not a subnormal.
// Results for 0 or negative x won't be -Infinity or NaN
// fast_log abs(rel) : avgError = 2.85911e-06(3.32628e-08), MSE = 4.67298e-06(5.31012e-08), maxError = 1.52588e-05(1.7611e-07)
// This works about 2.3 times faster than std::log() on my machine (i7-6700K)
inline f32 fast_log(f32 x)
{
  constexpr f32 s_log_C0 = -19.645704f;
  constexpr f32 s_log_C1 = 0.767002f;
  constexpr f32 s_log_C2 = 0.3717479f;
  constexpr f32 s_log_C3 = 5.2653985f;
  constexpr f32 s_log_C4 = -(1.0f + s_log_C0) * (1.0f + s_log_C1) / ((1.0f + s_log_C2) * (1.0f + s_log_C3)); //ensures that log(1) == 0
  constexpr f32 s_log_2 = 0.6931472f;
  unsigned int ux = std::bit_cast<unsigned int>(x);
  const int e = static_cast<int>(ux - 0x3f800000) >> 23; //e = exponent part can be negative
  ux |= 0x3f800000;
  ux &= 0x3fffffff; // 1 <= x < 2  after replacing the exponent field
  x = std::bit_cast<f32>(ux);
  const f32 a = (x + s_log_C0) * (x + s_log_C1);
  const f32 b = (x + s_log_C2) * (x + s_log_C3);
  const f32 c = static_cast<f32>(e) + s_log_C4;
  const f32 d = a / b;
  const f32 result = (c + d) * s_log_2;
  return result;
}

inline f32 fast_log10(f32 x)
{
  constexpr f32 cLog10E = 0.4342944819f;  // == 1.0f / std::log(10.0f)
  return fast_log(x) * cLog10E;
}

inline f32 log10_times_10(const f32 iVal)
{
  constexpr f32 cLog10E = 10.0f * 0.4342944819f;
  return cLog10E * fast_log(iVal + 1.0e-20f);
  // return 10.0f * std::log10(iVal + 1.0e-20f);
}

inline f32 log10_times_20(const f32 iVal)
{
  constexpr f32 cLog20E = 20.0f * 0.4342944819f;
  return cLog20E * fast_log(iVal + 1.0e-20f);
  // return 20.0f * std::log10(iVal + 1.0e-20f);
}

inline cf32 abs_log10_with_offset_and_phase(const cf32& iVal)
{
  return fast_log10(std::abs(iVal) + 1.0f) * std::exp(cf32(0.0f, std::arg(iVal)));
  // return std::log10(std::abs(iVal) + 1.0f) * std::exp(cf32(0.0f, std::arg(iVal)));
}

template<typename T> inline f32 abs_log10_with_offset(const T iVal)
{
  return fast_log10(std::abs(iVal) + 1);
  // return std::log10(std::abs(iVal) + 1);
}

inline f32 turn_phase_to_first_quadrant(f32 iPhase)
{
  // following line does not work if a cyclic turn should be detected
  // return std::atan2(std::abs(sin(iPhase)), std::abs(cos(iPhase)));
  if (iPhase < 0.0f)
  {
    iPhase += std::numbers::pi_v<f32>; // fmod will not work as intended with negative values
  }
  return std::fmod(iPhase, std::numbers::pi_v<f32> / 2);
}

// turns the given complex point into first quadrant
inline cf32 turn_complex_phase_to_first_quadrant(const cf32& iValue)
{
  if (real(iValue) < 0.0f)
  {
    if (imag(iValue) < 0.0f)
    {
      return -iValue; // -90° ... -180°
    }
    return {imag(iValue), -real(iValue)}; // 90 ... 180°
  }
  else // real(iValue) >= 0.0f
  {
    if (imag(iValue) < 0.0f)
    {
      return {-imag(iValue), real(iValue)}; // 0° ... -90°
    }
    return iValue; // 0° ... 90°
  }
}

// turns the given complex point by a multiple of 90° into the sector -45° ... 45° around the positive real axis
// (removes a QPSK decision on the axes, see also simd_fold_to_positive_real_axis())
inline cf32 fold_to_positive_real_axis(const cf32& iValue)
{
  if (std::abs(real(iValue)) >= std::abs(imag(iValue)))
  {
    return (real(iValue) > 0.0f ? iValue : -iValue);
  }
  return (imag(iValue) > 0.0f ? cf32(imag(iValue), -real(iValue)) : cf32(-imag(iValue), real(iValue)));
}

template<typename T> inline T calc_adaptive_alpha(const T iAlphaBegin, const T iAlphaFinal, const T iCurValNormed)
{
  assert(iAlphaBegin > 0 && iAlphaFinal > 0);
  const T alphaBeginLog = std::log10(iAlphaBegin);
  const T alphaFinalLog = std::log10(iAlphaFinal);
  T beta = std::abs(iCurValNormed - 1);  // iCurValNormed is expected at 1 in swing-in state
  if (beta > 1) beta = 1;
  const T alphaLog = alphaBeginLog * beta + alphaFinalLog * (1 - beta);
  const T alpha = std::pow((T)10, alphaLog);
  return alpha;
}

template<typename T> inline void mean_filter(T& ioVal, const T iVal, const f32 iAlpha)
{
  ioVal += iAlpha * (iVal - ioVal);
}

// Weight for mean_filter() to avoid the slow swing-in from the start value: the first values are plainly averaged until the final weight is reached
class MeanFilterStartWeight
{
public:
  explicit constexpr MeanFilterStartWeight(const f32 iAlphaFinal) : mAlphaFinal(iAlphaFinal) {}

  constexpr void reset() { mAlpha = 1.0f; mCount = 0; }

  // to be called once per filter step
  [[nodiscard]] constexpr f32 get_next()
  {
    if (mAlpha > mAlphaFinal)
    {
      ++mCount;
      mAlpha = 1.0f / (f32)mCount;
      if (mAlpha < mAlphaFinal) { mAlpha = mAlphaFinal; }
    }
    return mAlpha;
  }

private:
  const f32 mAlphaFinal;
  f32 mAlpha = 1.0f;
  i32 mCount = 0;
};

template<typename T> inline void mean_filter_adaptive(T& ioVal, const T iVal, const T iValFinal, const T iAlphaBegin, const T iAlphaFinal)
{
  assert(iValFinal != 0);
  const T alpha = calc_adaptive_alpha(iAlphaBegin, iAlphaFinal, ioVal / iValFinal);
  ioVal += alpha * (iVal - ioVal);
}

inline void create_blackman_window(const std::span<f32>& oVal)
{
  using T = f32;
  T* const opVal = oVal.data();
  const i32 iWindowWidth = (i32)oVal.size();
#if 0 // The exact(er) version place zeros at the 3rd and 4th side-lobes but result in a discontinuity at the edges and a 6 dB/oct fall-off
  constexpr f64 a0 = 7938.0/18608.0; // 0.426590714
  constexpr f64 a1 = 9240.0/18608.0; // 0.496560619
  constexpr f64 a2 = 1430.0/18608.0; // 0.076848667.

  for (i32 i = 0; i < iWindowWidth; i++)
  {
    opVal[i] = static_cast<T>(a0
                            - a1 * cos((2.0 * std::numbers::pi * i) / (iWindowWidth - 1))
                            + a2 * cos((4.0 * std::numbers::pi * i) / (iWindowWidth - 1)));
  }
#else // The truncated coefficients do not null the sidelobes as well, but have an improved 18 dB/oct fall-off
  for (i32 i = 0; i < iWindowWidth; i++)
  {
    opVal[i] = static_cast<T>(0.42
                            - 0.50 * std::cos((2.0 * std::numbers::pi * i) / (iWindowWidth - 1))
                            + 0.08 * std::cos((4.0 * std::numbers::pi * i) / (iWindowWidth - 1)));
  }
#endif
}

inline void create_flattop_window(const std::span<f32>& oVal)
{
  using T = f32;
  T* const opVal = oVal.data();
  const i32 iWindowWidth = (i32)oVal.size();
  //constexpr f64 a[5] = { 1.000, -1.930, 1.290, -0.388, 0.028 }; // max signal DC gain = 1.0 (sum / iWindowsWidth)
  constexpr f64 a[5] = { 0.21557895, -0.41663158, 0.277263158, -0.083578947, 0.006947368 }; // max. pulse gain is 1.0

  for (i32 i = 0; i < iWindowWidth; i++)
  {
    f64 w = 0.0;
    for (i32 j = 0; j < 5; ++j)
    {
      w += a[j] * std::cos(j * i * 2.0 * std::numbers::pi / (iWindowWidth - 1));
    }
    opVal[i] = static_cast<T>(w);
  }
}

inline i32 get_range_from_bit_depth(i32 iBitDepth)
{
  assert(iBitDepth >= 1 && iBitDepth <= 31);
  i32 range = 1;
  while (--iBitDepth > 0)
  {
    range <<= 1;
  }
  return range;
}

template<i32 FftSize, typename T> inline T fft_shift(const T iIdx)
{
  return (iIdx < 0 ? iIdx + FftSize : iIdx);
}

template <i32 FftSize, typename T> inline T fft_shift_skip_dc(const T iIdx)
{
  return (iIdx < 0 ? iIdx + FftSize : iIdx + 1);
}

inline std::string cmplx_to_polar_str(const cf32& iVal)
{
  std::ostringstream s;
  s << std::fixed << std::setw(7) << std::setprecision(2) << std::abs(iVal) << "/" << std::setw(4) << std::setprecision(0) << conv_rad_to_deg(std::arg(iVal)) << "deg";
  return s.str();
}

template<typename T> inline T constrain_pi(const T iVal)
{
  // constrains iVal to [0, 2*pi[
  constexpr T c2Pi = (T)(2 * std::numbers::pi);
  if (0 <= iVal && iVal < c2Pi) return iVal;
  else if (iVal >= c2Pi)        return fmod(iVal, c2Pi);
  else if (iVal > -c2Pi)        return iVal + c2Pi;
  else                          return c2Pi - fmod(-iVal, c2Pi);
}

