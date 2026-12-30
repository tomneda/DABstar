/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C) 2013 .. 2017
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
#include "sample_reader.h"
#include "dabradio.h"
#include <algorithm>
#include <ctime>

SampleReader::SampleReader(const DabRadio* mr, IDeviceHandler* iTheRig, RingBuffer<cf32>* iSpectrumBuffer)
  : myRadioInterface(mr)
  , theRig(iTheRig)
  , spectrumBuffer(iSpectrumBuffer)
{
  dumpfilePointer.store(nullptr);
  running.store(true);

#ifndef HAVE_SSE_OR_AVX
  for (i32 i = 0; i < INPUT_RATE; i++)
  {
    oscillatorTable[i] = cf32((f32)std::cos(2.0 * std::numbers::pi * i / INPUT_RATE),
                              (f32)std::sin(2.0 * std::numbers::pi * i / INPUT_RATE));
  }
#endif

  connect(this, &SampleReader::signal_show_spectrum, mr, &DabRadio::slot_show_spectrum);
  connect(this, &SampleReader::signal_show_cir     , mr, &DabRadio::slot_show_cir);
}

void SampleReader::set_running(bool b)
{
  running.store(b);

  // with (looped) file input the while loop will hang, so skip this, deleting the buffer does not make sense here either
  if (!theRig->isFileInput())
  {
    theRig->resetBuffer();

    // in the case resetBuffer() is not implemented, read out the remaining buffer
    i32 readSampleSize = 0;
    do
    {
      readSampleSize = theRig->getSamples(mSampleBuffer);
    }
    while(readSampleSize >= (i32)mSampleBuffer.size()); // repeat if full buffer could be read-in as there could be more
  }
}

void SampleReader::clear()
{
  i32 available = theRig->Samples();

  while (available > 0)
  {
    const i32 count = std::min(available, (i32)mSampleBuffer.size());
    theRig->getSamples(std::span(mSampleBuffer).first(count));
    available -= count;
  }

  sLevel = cInitialLevel;
}

// Read and throw away the samples of the settle time after a (re-)tune. The LO of some devices needs some time to
// swing-in and the sample stream may still contain samples of the formerly tuned frequency. Sleeping instead of
// reading would not work: devices which deliver their samples in the GUI thread (rtl_tcp) do not produce anything
// while that thread is blocked, so the stale samples would only pile up in the socket and be decoded afterwards.
void SampleReader::discard_samples(const i32 iSampleCnt)
{
  if (theRig->isFileInput()) // no LO to settle here and we do not want to skip the begin of the file
  {
    return;
  }

  i32 remainingCnt = iSampleCnt;

  while (running.load() && remainingCnt > 0)
  {
    const i32 chunkSize = std::min(remainingCnt, (i32)mSampleBuffer.size());
    get_samples(mSampleBuffer, 0, chunkSize, 0, false); // no spectrum display of the settle phase
    remainingCnt -= chunkSize;
  }
}

cf32 SampleReader::get_sample(const f32 iPhaseOffset)
{
  get_samples(mSampleBuffer, 0, 1, iPhaseOffset, true); // show spectrum while scanning
  return mSampleBuffer[0];
}

void SampleReader::get_samples(TArrayTn& oV, const i32 iStartIdx, i32 iNoSamples, const f32 iFreqOffsetBBHz, const bool iShowSpec)
{
  assert((signed)oV.size() >= iStartIdx + iNoSamples);

  const std::span<cf32> samples = std::span(oV).subspan(iStartIdx, iNoSamples);
  cf32* const buffer = samples.data();

  while (running.load() && theRig->Samples() < iNoSamples)
  {
    usleep(1000);
  }

  if (!running.load()) throw 20; // stops the DAB processor

  iNoSamples = theRig->getSamples(samples);

  // it is the suspicion that sometimes the iNoSamples == 0 so sLevel becomes nan below
  if (iNoSamples <= 0)
  {
    qCritical("getSamples: no samples read");
    return;
  }

  if (dumpfilePointer.load() != nullptr)
  {
    _dump_samples_to_file(samples.first(iNoSamples));
  }

  assert(iNoSamples > 0);
  assert(iNoSamples <= cTn);

#ifdef HAVE_SSE_OR_AVX
  f32 singleFloat; // no special alignment and no initialization necessary
  u32 index;       // --"--

  // Perform DC removal if wanted
  if (mDoDcOrIqCorr)
  {
    constexpr f32 ALPHA = 1.0f / INPUT_RATE;
    const f32 alphaN = ALPHA * iNoSamples;
    volk_32fc_deinterleave_32f_x2_u(mVolkFloat1, mVolkFloat2, buffer, iNoSamples);
    volk_32f_accumulator_s32f_a(&singleFloat, mVolkFloat1, iNoSamples);
    mean_filter(meanI, singleFloat / iNoSamples, alphaN);
    volk_32f_accumulator_s32f_a(&singleFloat, mVolkFloat2, iNoSamples);
    mean_filter(meanQ, singleFloat / iNoSamples, alphaN);
    volk_32f_s32f_add_32f_a(mVolkFloat1, mVolkFloat1, -meanI, iNoSamples); // v_i - meanI
    volk_32f_s32f_add_32f_a(mVolkFloat2, mVolkFloat2, -meanQ, iNoSamples); // v_q - meanQ

    if (mDoIqCorr)
    {
      volk_32f_x2_multiply_32f_a(mVolkFloat3, mVolkFloat1, mVolkFloat1, iNoSamples); // x_i * x_i
      volk_32f_accumulator_s32f_a(&singleFloat, mVolkFloat3, iNoSamples);
      mean_filter(meanII, singleFloat / iNoSamples, alphaN);
      volk_32f_x2_multiply_32f_a(mVolkFloat3, mVolkFloat1, mVolkFloat2, iNoSamples); // x_i * x_q
      volk_32f_accumulator_s32f_a(&singleFloat, mVolkFloat3, iNoSamples);
      mean_filter(meanIQ, singleFloat / iNoSamples, alphaN);
      const f32 phi = meanIQ / meanII;
      volk_32f_s32f_multiply_32f_a(mVolkFloat3, mVolkFloat1, -phi, iNoSamples); // -phi * x_i
      volk_32f_x2_add_32f_a(mVolkFloat3, mVolkFloat3, mVolkFloat2, iNoSamples); // x_q_corr
      volk_32f_x2_multiply_32f_a(mVolkFloat4, mVolkFloat3, mVolkFloat3, iNoSamples); // x_q_corr * x_q_corr
      volk_32f_accumulator_s32f_a(&singleFloat, mVolkFloat4, iNoSamples);
      mean_filter(meanQQ, singleFloat / iNoSamples, alphaN);
      const f32 gainQ = std::sqrt(meanII / meanQQ);
      volk_32f_s32f_multiply_32f_a(mVolkFloat2, mVolkFloat3, gainQ, iNoSamples); // x_q_corr * gainQ
      // qDebug() << "PhiFact" << phi << "gainQ" << gainQ; // << "meanII" << meanII << "meanQQ" << meanQQ << "meanIQ" << meanIQ << "iNoSamples" << iNoSamples;
    }

    volk_32f_x2_interleave_32fc_u(buffer, mVolkFloat1, mVolkFloat2, iNoSamples);
  }

  // The mixing has no effect on the absolute level detection, so do it beforehand
  volk_32fc_magnitude_32f_u(mVolkFloat1, buffer, iNoSamples); // v_abs = std::abs(v);
  volk_32f_index_max_32u_a(&index, mVolkFloat1, iNoSamples); // index of peak
  if (mVolkFloat1[index] > peakLevel) peakLevel = mVolkFloat1[index]; // if (v_abs > peakLevel) peakLevel = v_abs;
  volk_32f_accumulator_s32f_a(&singleFloat, mVolkFloat1, iNoSamples);
  mean_filter(sLevel, singleFloat / iNoSamples, 0.00001f * iNoSamples);

  // use the non-frequency corrected sample data for CIR analyzer
  if (cirBuffer != nullptr)
  {
    for (i32 i = 0; i < iNoSamples; i++)
    {
      if(mWholeFrameIndex < CIR_BUFF_SIZE)
      {
        mWholeFrameBuff[mWholeFrameIndex++] = buffer[i];
      }
      mWholeFrameCount += 1;
      if ((mWholeFrameCount >= (2048*96*6)) && (mWholeFrameIndex >= CIR_BUFF_SIZE)) // 6 frames
      {
        cirBuffer->put_data_into_ring_buffer(mWholeFrameBuff, CIR_BUFF_SIZE);
        emit signal_show_cir(CIR_BUFF_SIZE);
        mWholeFrameIndex = 0;
        mWholeFrameCount = 0;
      }
    }
  }

  // use the non-frequency corrected sample data for the spectrum as it could jump widely with +/-35 kHz with weak signals
  if (specBuffIdx < SPEC_BUFF_SIZE)
  {
    i32 count = SPEC_BUFF_SIZE - specBuffIdx;
    if (count > iNoSamples) count = iNoSamples;
    memcpy(&specBuff[specBuffIdx], buffer, count * sizeof(cf32));
    specBuffIdx += count;
  }

  // adjust frequency. We need Hz accuracy
  const cf32 phase_inc = cmplx_from_phase(F_2_M_PI * -iFreqOffsetBBHz / INPUT_RATE);
  volk_32fc_s32fc_x2_rotator2_32fc_u(buffer, buffer, &phase_inc, &phase, iNoSamples);

#else
  const i32 FreqOffsetBBHz = std::round(iFreqOffsetBBHz);
  for (i32 i = 0; i < iNoSamples; i++)
  {
    cf32 v = buffer[i];

    // Perform DC removal if wanted
    if (mDoDcOrIqCorr)
    {
      const f32 v_i = real(v);
      const f32 v_q = imag(v);
      constexpr f32 ALPHA = 1.0f / INPUT_RATE / 1.00f /*s*/;
      mean_filter(meanI, v_i, ALPHA);
      mean_filter(meanQ, v_q, ALPHA);

      // Perform IQ correction if wanted
      if (mDoIqCorr)
      {
        const f32 x_i = v_i - meanI;
        const f32 x_q = v_q - meanQ;
        mean_filter(meanII, x_i * x_i, ALPHA);
        mean_filter(meanIQ, x_i * x_q, ALPHA);
        const f32 phi = meanIQ / meanII;
        const f32 x_q_corr = x_q - phi * x_i;
        mean_filter(meanQQ, x_q_corr * x_q_corr, ALPHA);
        const f32 gainQ = std::sqrt(meanII / meanQQ);
        v = cf32(x_i, x_q_corr * gainQ);
      }
      else
      {
        v = cf32(v_i - meanI, v_q - meanQ);
      }
    }

    // The mixing has no effect on the absolute level detection, so do it beforehand
    const f32 v_abs = std::abs(v);
    if (v_abs > peakLevel) peakLevel = v_abs;
    mean_filter(sLevel, v_abs, 0.00001f);

    // use the non-frequency corrected sample data for CIR analyzer
    if (cirBuffer != nullptr)
    {
      if(mWholeFrameIndex < CIR_BUFF_SIZE)
      {
        mWholeFrameBuff[mWholeFrameIndex++] = v;
      }
      mWholeFrameCount += 1;
      if ((mWholeFrameCount >= (2048*96*6)) && (mWholeFrameIndex >= CIR_BUFF_SIZE)) // 6 frames
      {
        cirBuffer->put_data_into_ring_buffer(mWholeFrameBuff, CIR_BUFF_SIZE);
        emit signal_show_cir(CIR_BUFF_SIZE);
        mWholeFrameIndex = 0;
        mWholeFrameCount = 0;
      }
    }

    // use the non-frequency corrected sample data for the spectrum as it could jump widely with +/-35 kHz with weak signals
    if (specBuffIdx < SPEC_BUFF_SIZE)
    {
      specBuff[specBuffIdx] = v;
      ++specBuffIdx;
    }

    // adjust frequency. We need Hz accuracy
    // Note that "phase" itself might be negative
    currentPhase -= FreqOffsetBBHz;
    currentPhase = (currentPhase + INPUT_RATE) % INPUT_RATE;
    assert(currentPhase >= 0);  // could happen with currentPhase < -INPUT_RATE

    // we mix after the IQ/DC compensation as these effects are only related to the ADC properties
    buffer[i] = v * oscillatorTable[currentPhase];
  }
#endif

  sampleCount += iNoSamples;

  if (sampleCount > INPUT_RATE / 4 && iShowSpec && specBuffIdx >= SPEC_BUFF_SIZE)
  {
    if (spectrumBuffer != nullptr)
    {
      spectrumBuffer->put_data_into_ring_buffer(specBuff.data(), SPEC_BUFF_SIZE);
      emit signal_show_spectrum(SPEC_BUFF_SIZE);
    }
    specBuffIdx = 0;
    sampleCount = 0;
  }
}

void SampleReader::_dump_samples_to_file(const std::span<const cf32>& iV)
{
  const f32 scaleFactor = (INT16_MAX >> 2) / sLevel; // scale to 14 bit mean dynamic range

  for (const cf32& v : iV)
  {
    dumpBuffer[2 * dumpIndex + 0] = (i16)(real(v) * scaleFactor);
    dumpBuffer[2 * dumpIndex + 1] = (i16)(imag(v) * scaleFactor);

    if (++dumpIndex >= DUMP_SIZE / 2)
    {
      sf_writef_short(dumpfilePointer.load(), dumpBuffer.data(), dumpIndex);
      dumpIndex = 0;
    }
  }
}

void SampleReader::start_dumping(SNDFILE* f)
{
  dumpIndex = 0;
  dumpfilePointer.store(f);
}

void SampleReader::stop_dumping()
{
  dumpfilePointer.store(nullptr);
}

void SampleReader::get_linear_peak_level_and_clear(f32& oLevelPeak, f32& oLevelMean)
{
  oLevelMean = sLevel;
  oLevelPeak = peakLevel;
  peakLevel = 0;
}

void SampleReader::set_dc_and_iq_correction(const bool iDoDcCorr, const bool iDoIqCorr)
{
  if (!iDoDcCorr && !iDoIqCorr)
  {
    meanI = 0.0f;
    meanQ = 0.0f;
    meanII = 1.0f;
    meanQQ = 1.0f;
    meanIQ = 0.0f;
  }
  mDoDcOrIqCorr = iDoDcCorr | iDoIqCorr;
  mDoIqCorr = iDoIqCorr;
}

void SampleReader::set_cir_buffer(RingBuffer<cf32>* iCirBuffer)
{
  cirBuffer = iCirBuffer;
}
