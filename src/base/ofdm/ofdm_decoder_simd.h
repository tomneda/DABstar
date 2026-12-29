/*
 * Copyright (c) 2025 by Thomas Neder (https://github.com/tomneda)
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
#pragma once

#ifdef HAVE_SSE_OR_AVX

#include "dab_constants.h"
#include "glob_enums.h"
#include "freq_interleaver.h"
#include "ringbuffer.h"
#include "phasetable.h"
#include "simd_extensions.h"
#include "coherent_demod_simd.h"
#include <QObject>
#include <vector>
#include <atomic>

class DabRadio;

class OfdmDecoder : public QObject
{
Q_OBJECT
public:
  OfdmDecoder(DabRadio*, RingBuffer<cf32>* iqBuffer, RingBuffer<f32>* ipCarrBuffer);
  ~OfdmDecoder() override = default;

  struct SLcdData
  {
    i32 CurOfdmSymbolNo;
    f32 MER;
    f32 SNR;
    f32 MeanSigmaSqFreqCorr;
    f32 TestData1;
    f32 TestData2;
    bool CoherentReady; // coherent demodulation is selected and its channel estimate is ready
  };

  void reset();
  void store_null_symbol_with_tii(const TArrayTu& iV);
  void store_null_symbol_without_tii(const TArrayTu& iV);
  void store_reference_symbol_0(const TArrayTu& iFftBuffer);
  void decode_symbol(const TArrayTu& iV, const u16 iCurOfdmSymbIdx, const f32 iPhaseCorr, const f32 iClockErr, const cf32& iGuardCorrSum, std::vector<i16>& oBits);

  void set_select_carrier_plot_type(ECarrierPlotType iPlotType);
  void set_select_iq_plot_type(EIqPlotType iPlotType);
  void set_soft_bit_gen_type(ESoftBitType iSoftBitType);

  inline void set_dc_offset(cf32 iDcOffset) { mDcAdc = iDcOffset; };
private:

  DabRadio* const mpRadioInterface;
  FreqInterleaver mFreqInterleaver{};

  RingBuffer<cf32>* const mpIqBuffer;
  RingBuffer<f32>* const mpCarrBuffer;

  std::atomic<ECarrierPlotType> mCarrierPlotType{ ECarrierPlotType::DEFAULT };
  std::atomic<EIqPlotType> mIqPlotType{ EIqPlotType::DEFAULT };
  std::atomic<ESoftBitType> mSoftBitType{ ESoftBitType::DEFAULT };

  i32 mShowCntStatistics = 0;
  i32 mShowCntIqScope = 0;
  i32 mNextShownOfdmSymbIdx = 1;
  std::vector<cf32> mIqVector;
  std::vector<f32> mCarrVector;
  std::array<i16, cK> mMapNomToRealCarrIdx{};
  std::array<i16, cK> mMapNomToFftIdx{};
  std::array<cf32, cK> mPRSBuffer{};

  SimdVec<cf32> mSimdVecFftBinPhaseCorr{2, 1};
  SimdVec<cf32> mSimdVecFftBinRaw{0};
  SimdVec<cf32> mSimdVecPhaseReferenceNormed{0};
  SimdVec<cf32> mSimdVecNomCarrier{0};
  SimdVec<cf32> mSimdVecPhaseReference{0};
  SimdVec<f32> mSimdVecFftBinWrapped{0};
  SimdVec<f32> mSimdVecFftBinPhaseCorrArg{0};
  SimdVec<f32> mSimdVecFftBinLevel{0};
  SimdVec<f32> mSimdVecFftBinPower{1};
  SimdVec<f32> mSimdVecFftBinPhaseCorrReal{0};
  SimdVec<f32> mSimdVecFftBinPhaseCorrImag{0};
  SimdVec<f32> mSimdVecTemp1Float{2};
  SimdVec<f32> mSimdVecTemp2Float{0};
  SimdVec<f32> mSimdVecDecodingReal{0};
  SimdVec<f32> mSimdVecDecodingImag{0};
  SimdVec<f32> mSimdVecMeanNullPowerWithoutTII{1};
  SimdVec<f32> mSimdVecStdDevSqPhaseVec{1};
  SimdVec<f32> mSimdVecMeanLevel{1};
  SimdVec<f32> mSimdVecMeanPower{1};
  SimdVec<f32> mSimdVecMeanNettoPower{0};
  SimdVec<f32> mSimdVecSigmaSq{3};
  SimdVec<f32> mSimdVecMeanSigmaSq{1};
  SimdVec<f32> mSimdVecMeanNullLevel{0};
  SimdVec<f32> mSimdVecIntegAbsPhase{0};
  SimdVec<f32> mSimdVecPhaseErr{0};
  SimdVec<f32> mSimdVecPhaseConst{0};

  CoherentDemod mCoherentDemod; // uses mFreqInterleaver, has to be constructed after it
  bool mCoherentFrame = false;  // coherent demodulation selected for the current frame (chosen at its PRS)

  MeanFilterStartWeight mNullPowerWeight{ 0.05f }; // otherwise the SNR would be too high for the first seconds
  f32 mMeanPowerOvrAll = 1.0f;
  f32 mAbsNullLevelMin = 0.0f;
  f32 mAbsNullLevelGain = 0.0f;
  f32 mMeanValue = 1.0f;
  f32 mMeanSigmaSqFreqCorr = 0.0f;
  cf32 mDcAdc{ 0.0f, 0.0f };
  cf32 mDcFft{ 0.0f, 0.0f };
  cf32 mDcFftLast{ 0.0f, 0.0f };

  // phase correction LUT to speed up process (there are no (good) SIMD commands for that)
  static constexpr f32 cPhaseShiftLimit = 20.0f;

  // mLcdData has always be visible due to address access in another thread.
  // It isn't even thread safe but due to slow access this shouldn't be any matter
  SLcdData mLcdData{};

  void _eval_null_symbol_statistics(const TArrayTu& iV);
  void _reset_null_symbol_statistics();
  void _display_iq_and_carr_vectors(bool iUseCoherent);

  static cf32 _interpolate_2d_plane(const cf32& iStart, const cf32& iEnd, f32 iPar);

signals:
  void signal_slot_show_iq(i32, f32);
  void signal_show_lcd_data(const SLcdData&);
};

Q_DECLARE_METATYPE(OfdmDecoder::SLcdData)

#endif // HAVE_SSE_OR_AVX

