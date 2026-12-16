/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C) 2014 .. 2017
 *    Jan van Katwijk (J.vanKatwijk@gmail.com)
 *    Lazy Chair Computing
 *
 *    This file is part of the Qt-DAB program
 *
 *    Qt-DAB is free software; you can redistribute it and/or modify
 *    it under the terms of the GNU General Public License as published by
 *    the Free Software Foundation; either version 2 of the License, or
 *    (at your option) any later version.
 *
 *    Qt-DAB is distributed in the hope that it will be useful,
 *    but WITHOUT ANY WARRANTY; without even the implied warranty of
 *    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *    GNU General Public License for more details.
 *
 *    You should have received a copy of the GNU General Public License
 *    along with Qt-DAB; if not, write to the Free Software
 *    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */
#include "phasereference.h"
#include <QVector>
#include "dabradio.h"
#include <vector>
#ifdef HAVE_SSE_OR_AVX
  #include <volk/volk.h>
#endif

/**
  * \class PhaseReference
  * Implements the correlation that is used to identify
  * the "first" element (following the cyclic prefix) of
  * the first non-null block of a frame
  * The reference symbol is taken from PhaseTable::mRefTable.
  */

PhaseReference::PhaseReference(const DabRadio* const ipRadio, const ProcessParams* const ipParam)
  : mpResponse(ipParam->responseBuffer)
{
  mFftPlanFwd = fftwf_plan_dft_1d(cTu, (fftwf_complex*)mFftInBuffer.data(), (fftwf_complex*)mFftOutBuffer.data(), FFTW_FORWARD, FFTW_MEASURE);
  mFftPlanBwd = fftwf_plan_dft_1d(cTu, (fftwf_complex*)mFftInBuffer.data(), (fftwf_complex*)mFftOutBuffer.data(), FFTW_BACKWARD, FFTW_MEASURE);

  mIndices.reserve(32);
  mCorrPeakValues.fill(0.0f);
  mMeanCorrPeakValues.fill(0.0f);

  // Prepare a table for the coarse frequency synchronization.
  _calculate_relative_phase(mFftInBuffer, PhaseTable::cRefTable);

  fftwf_execute(mFftPlanBwd);

#ifdef HAVE_SSE_OR_AVX
  volk_32fc_conjugate_32fc_a(mRefArgConj.data(), mFftOutBuffer.data(), cTu);
#else
  for (i32 i = 0; i < cTu; ++i)
  {
    mRefArgConj[i] = std::conj(mFftOutBuffer[i]);
  }
#endif

  connect(this, &PhaseReference::signal_show_correlation, ipRadio, &DabRadio::slot_show_correlation);
}

PhaseReference::~PhaseReference()
{
  fftwf_destroy_plan(mFftPlanBwd);
  fftwf_destroy_plan(mFftPlanFwd);
}

/**
  * \brief findIndex
  * the vector v contains "cTu" samples that are believed to
  * belong to the first non-null block of a DAB frame.
  * We correlate the data in this vector with the predefined
  * data, and if the maximum exceeds a threshold value,
  * we believe that that indicates the first sample we were
  * looking for.
  */

i32 PhaseReference::correlate_with_phase_ref_and_find_max_peak(const TArrayTn& iV, const f32 iThreshold)
{
  // memcpy() is considerable faster than std::copy on my i7-6700K (nearly twice as fast for size == 2048)
  memcpy(mFftInBuffer.data(), iV.data(), mFftInBuffer.size() * sizeof(cf32));

  fftwf_execute(mFftPlanFwd);

  // into the frequency domain, now correlate
#ifdef HAVE_SSE_OR_AVX
  volk_32fc_x2_multiply_conjugate_32fc_a(mFftInBuffer.data(), mFftOutBuffer.data(), PhaseTable::cRefTable.data(), cTu);
#else
  for (i32 i = 0; i < cTu; ++i)
  {
    mFftInBuffer[i] = mFftOutBuffer[i] * conj(PhaseTable::cRefTable[i]);
  }
#endif

  // and, again, back into the time domain
  fftwf_execute(mFftPlanBwd);

  // We compute the average and the max signal values
  f32 sum = 0.0f;

#ifdef HAVE_SSE_OR_AVX
  volk_32fc_magnitude_32f_a(mCorrPeakValues.data(), mFftOutBuffer.data(), cTu);
  volk_32f_x2_add_32f_a(mMeanCorrPeakValues.data(), mMeanCorrPeakValues.data(), mCorrPeakValues.data(), cTu);
  volk_32f_accumulator_s32f_a(&sum, mCorrPeakValues.data(), cTu);
#else
  for (i32 i = 0; i < cTu; ++i)
  {
    const f32 absVal = std::abs(mFftOutBuffer[i]);
    mCorrPeakValues[i] = absVal;
    mMeanCorrPeakValues[i] += absVal;
    sum += absVal;
  }
#endif

  sum /= (f32)(cTu);
  if (sum == 0.0f)
  {
    return -1; // avoid zero divide in case signal iV is 0
  }

  const f32 threshold = iThreshold * sum; // absolute threshold, avoids a division per sample
  mIndices.clear();
  i32 maxIndex = -1;
  f32 maxL = -1000.0f;
  constexpr i16 cGapSearchWidth = 10;

  for (i16 i = 0; i < cTu; ++i)
  {
    if (mCorrPeakValues[i] > threshold)
    {
      bool foundOne = true;

      for (i16 j = 1; (j < cGapSearchWidth) && (i + j < cTu); ++j)
      {
        if (mCorrPeakValues[i + j] > mCorrPeakValues[i])
        {
          foundOne = false;
          break;
        }
      }

      if (foundOne)
      {
        mIndices.push_back(i);

        if (mCorrPeakValues[i] > maxL)
        {
          maxL = mCorrPeakValues[i];
          maxIndex = i;
        }
        i += cGapSearchWidth;
      }
    }
  }

  if (maxL < threshold)
  {
    return -1; // no (relevant) peak found
  }

  // display correlation spectrum
  if (mpResponse != nullptr)
  {
    ++mDisplayCounter;

    if (mDisplayCounter > cFramesPerSecond / 2)
    {
#ifdef HAVE_SSE_OR_AVX
      volk_32f_s32f_multiply_32f_a(mMeanCorrPeakValues.data(), mMeanCorrPeakValues.data(), 1.0f / (cFramesPerSecond / 2 + 1), cTu);
#else
      for (i32 i = 0; i < cTu; ++i)
      {
        mMeanCorrPeakValues[i] /= (cFramesPerSecond / 2 + 1);
      }
#endif
      mpResponse->put_data_into_ring_buffer(mMeanCorrPeakValues.data(), (i32)mMeanCorrPeakValues.size());
      emit signal_show_correlation(threshold, mIndices);
      mDisplayCounter = 0;
    }
  }

  /* Tomneda: original Qt-DAB returns maximum found peak "maxIndex", but
   * I receive a channel here with up to 5 different transmitters where the nearest (earliest) does not have the maximum power.
   * The maximum peak is either the second or forth transmitter. So the maximum peak search had also decided for a quite delayed signal.
   * So I added a search for the maximum peak over the threshold.
   */
  if (mSyncOnStrongestPeak)
  {
    assert(maxIndex >= 0);
    return maxIndex > 1500 ? -1 : maxIndex;
  }
  else
  {
    /* See equation 1 in
       "OFDM receivers - impact on coverage of inter-symbol interference and FFT window positioning"
    */
    assert(!mIndices.isEmpty());
    const i32 count = (i32)mIndices.size();
    const i32 start = mIndices[0];
    const i32 end = mIndices[count - 1];
    if (start > 1500)
      return -1;
    if (end - start <= cTg) // No need to use "Maximum C/I" if all peaks are in the guard interval
      return start;
    maxIndex = -1;
    f32 minCI = 1e38f;
    for (i32 j = 0; j < count; j++)
    {
      for (i32 l = 0; l < 2; l++)
      {
        const i32 pos = mIndices[j] - l * cTg;
        if (pos < start) continue;
        f32 Ci = 0.0f; // the total power of the effective useful signal
        f32 Ii = 0.0f; // the total effective interfering power

        for (i32 i = 0; i < count; i++)
        {
          f32 wi; // the weighting coefficient
          const i32 k = mIndices[i];
          const f32 absVal = mCorrPeakValues[k];
          const f32 power = absVal * absVal;
          if (k < pos) // before the guard interval
          {
            wi = (f32)(cTu + k - pos) / cTu;
          }
          else if (k > pos + cTg) // after the guard interval
          {
            wi = (f32)(cTu + cTg + pos - k) / cTu;
          }
          else // in the guard interval
          {
            wi = 1.0f;
          }
          wi *= wi;
          Ci += wi * power;
          Ii += (1.0f - wi) * power;
        }
        if (Ii / Ci < minCI)
        {
          minCI = Ii / Ci;
          maxIndex = pos;
        }
      }
    }
    return maxIndex;
  }
}

//  The "best" approach for computing the coarse frequency offset is to
//  look at the spectrum of symbol 0 and relate that with the spectrum as
//  it should be, i.e. the refTable.
//  However, since there might be a pretty large phase offset between the
//  incoming data and the reference table data, we correlate the phase
//  differences between the subsequent carriers rather than the values in
//  the segments themselves. It seems to work pretty well.
//  The phase differences are computed once
i32 PhaseReference::estimate_carrier_offset_from_sync_symbol_0(const TArrayTu& iV)
{
  i32 index = IDX_NOT_FOUND;
  f32 max = 0;
  f32 avg = 0;

  // Step 1: Get complex difference between consecutive bins
  _calculate_relative_phase(mFftInBuffer, iV);

  // Step 2: Get IFFT so we can do correlation in frequency domain via product in time domain
  fftwf_execute(mFftPlanBwd);

  // Step 3: Conjugate product in time domain
  //         NOTE: cRefArg is already the conjugate
#ifdef HAVE_SSE_OR_AVX
  volk_32fc_x2_multiply_32fc_a(mFftInBuffer.data(), mFftOutBuffer.data(), mRefArgConj.data(), cTu);
#else
  for (i32 i = 0; i < cTu; ++i)
  {
    mFftInBuffer[i] = mFftOutBuffer[i] * mRefArgConj[i];
  }
#endif

  // Step 4: Get FFT to get correlation in frequency domain
  fftwf_execute(mFftPlanFwd);

  // Step 5: Find the peak in our maximum coarse frequency error window
  for (i32 i = -cSearchRange / 2; i <= cSearchRange / 2; ++i)
  {
    const f32 value = std::abs(mFftOutBuffer[(cTu + i) % cTu]);
    if (value > max)
    {
      max = value;
      index = i;
    }
    avg += value;
  }
  avg /= (cSearchRange + 1);

  // Step 6: Return if peak is too small
  if (max < avg * 5)
  {
    return IDX_NOT_FOUND;
  }

  // Step 7: Determine the coarse frequency offset
  // We get the frequency offset in terms of FFT bins which we convert to normalized Hz
  // Interpolate peak between neighboring fft bins based on magnitude for more accurate estimate
  f32 peak[3];
  f32 peak_sum = 0.0f;
  for (i32 i = 0; i < 3; ++i)
  {
    peak[i] = std::abs(mFftOutBuffer[(cTu + index + i - 1) % cTu]);
    peak_sum += peak[i];
  }
  const f32 offset = index + (peak[2] - peak[0]) / peak_sum;
  return (int32_t)(offset * cCarrDiff);
}

void PhaseReference::set_sync_on_strongest_peak(bool sync)
{
  mSyncOnStrongestPeak = sync;
}

void PhaseReference::_calculate_relative_phase(TArrayTu& oArg, const TArrayTu& iFft) const
{
#ifdef HAVE_SSE_OR_AVX
  volk_32fc_x2_multiply_conjugate_32fc(oArg.data(), iFft.data() + 1, iFft.data(), cTu - 1); // do not use the aligned variant with this +1 offset
#else
  for (i32 i = 0; i < cTu - 1; ++i)
  {
    oArg[i] = std::conj(iFft[i]) * iFft[i + 1];
  }
#endif
  oArg[cTu - 1] = {0, 0};
}
