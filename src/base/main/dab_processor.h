/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C) 2015 .. 2020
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
#pragma once
/*
 *  DabProcessor is the embodying of all functionality related
 *  to the actual DAB processing.
 */
#include "dab_constants.h"
#include "sample_reader.h"
#include "phasereference.h"
#include "fic_decoder.h"
#include "msc_handler.h"
#include "device_handler_if.h"
#include "ringbuffer.h"
#include "tii_detector.h"
#include "timesyncer.h"
#include "eti_source_if.h"
#include <fftw3.h>
#include <QThread>
#include <QObject>
#include <QStringList>
#include <vector>
#include <cstdint>
#include <memory>

#ifdef HAVE_SSE_OR_AVX
  #include "ofdm_decoder_simd.h"
#else
  #include "ofdm_decoder.h"
#endif


//#define DO_TIME_MEAS

#ifdef DO_TIME_MEAS
  #include "time_meas.h"
#endif

class DabRadio;
class ServiceDataSink;
class DabParams;
class ProcessParams;
class EtiGenerator;

class DabProcessor : public QThread
{
Q_OBJECT
public:
  DabProcessor(DabRadio* mr, IDeviceHandler* inputDevice, ProcessParams* p);
  ~DabProcessor() override;

  inline IFibDecoder* get_fib_decoder() const { return mpFibDecoder; };

  void start();
  void stop();
  void restart_sync(); // new time sync with fresh averages, but keeps the FIB data and the frequency offset (e.g. after a jump within a file)
  void start_dumping(SNDFILE*);
  void stop_dumping();
  bool start_eti_generator(const QString&);
  void stop_eti_generator();
  void reset_eti_generator();
  void set_scan_mode(bool);
  void add_bb_freq(i32 iFreqOffHz);
  void activate_cir_viewer(bool iActivate);

  void start_fic_dump(FILE*);
  void stop_fic_dump();

  // for the MscHandler
  bool is_service_running(const SDescriptorType& iDT, EProcessFlag iProcessFlag) const;
  bool is_service_running(i32 iSubChId, EProcessFlag iProcessFlag) const;
  bool is_sample_reader_running() const { return mSampleReader.is_running(); }
  void stop_service(i32 iSubChId, EProcessFlag iProcessFlag);
  void stop_all_services(bool iKeepGlobalServices = false);
  bool set_audio_channel(const SAudioData& iAD, RingBuffer<i16>* ipoAudioBuffer, EProcessFlag iProcessFlag);
  bool set_data_channel(const SPacketData& iPD, RingBuffer<u8>*, EProcessFlag iProcessFlag);
  void start_collecting_audio_service(const SAudioData& iAD, ServiceDataSink& ioSink); // without audio output, the sink must live until the services are stopped
  void start_collecting_packet_service(const SPacketData& iPD, ServiceDataSink& ioSink);

  FicDecoder::SFibCounts get_fib_counts() const { return mFicHandler.get_fib_counts(); }
  void reset_fib_counts() { mFicHandler.reset_fib_counts(); }

  void set_sync_on_strongest_peak(bool);
  void set_dc_avoidance_algorithm(bool iUseDcAvoidanceAlgorithm);
  void set_dc_and_iq_correction(bool iDoDcCorr, bool iDoIqCorr);
  void set_tii_processing(bool);
  void set_tii_threshold(u8);
  void set_tii_sub_id(u8);
  void set_tii_collisions(bool);

private:
  DabRadio* const mpRadioInterface;
  IEtiSource* const mpEtiSource; // != nullptr if the input device delivers ETI frames instead of samples
  SampleReader mSampleReader;
  FicDecoder mFicHandler;
  IFibDecoder* const mpFibDecoder;
  MscHandler mMscHandler;
  PhaseReference mPhaseReference;
  TiiDetector mTiiDetector{};
  OfdmDecoder mOfdmDecoder;
  std::unique_ptr<EtiGenerator> mpEtiGenerator; // seldom needed and takes more memory, instance it only on dememand
  std::atomic<bool> mEtiOn{false};
  TimeSyncer mTimeSyncer;
  const f32 mcThreshold;
  const i16 mcTiiFramesToCount;
  u8 mTiiThreshold;
  bool mScanMode = false;
  i16 mTiiCounter = 0;
  bool mEnableTii = false;
  f32 mPhaseOffsetCyclPrefRad = 0.0f;
  f32 mFreqOffsSyncSymb = 0.0f;
  f32 mFreqOffsBBHz = 0.0f;
  i32 mFreqOffsRFHz = 0;
  i32 mTimeSyncAttemptCount = 0;
  i32 mFalseSyncFrameCount = 0; // number of consecutive frames without a recognized sync symbol and without any valid FIB
  i32 mClockOffsetTotalSamples = 0;
  i32 mClockOffsetFrameCount = 0;
  bool mKeepFreqOffset = false; // for the next start of run()
  bool mRfFreqShiftUsed = false;
  bool mAllowRfFreqShift = false;
  f32 mClockErrHz = 0.0f;
  TimeSyncer::EState mTimeSyncerStateLast = TimeSyncer::EState::IDLE;

  RingBuffer<cf32>* mpCirBuffer = nullptr;

  alignas(64) TArrayTn mOfdmBuffer;
  alignas(64) TArrayTu mFftInBuffer;
  alignas(64) TArrayTu mFftOutBuffer;
  fftwf_plan mFftPlan;
  std::vector<i16> mBits;

#ifdef DO_TIME_MEAS
  TimeMeas mTimeMeas{"decode_symbol", 1000};
#endif

  void run() override; // the new QThread
  void _run_eti();
  bool _process_eti_frame(const TEtiFrame& iFrame, std::vector<SEtiSubChannel>& oSubChannels);

  bool _state_wait_for_time_sync_marker();
  bool _state_eval_sync_symbol(i32& oSampleCount, f32 iThreshold);
  void _state_process_rest_of_frame(i32& ioSampleCount);
  f32 _process_ofdm_symbols_1_to_L(i32& ioSampleCount);
  void _process_null_symbol(i32& ioSampleCount);
  bool _is_false_sync_detected();
  void _skip_half_frame();
  void _set_rf_freq_offs_Hz(f32 iFreqHz);
  void _set_bb_freq_offs_Hz(f32 iFreqHz);

public slots:
  void slot_select_carrier_plot_type(ECarrierPlotType iPlotType);
  void slot_select_iq_plot_type(EIqPlotType iPlotType);
  void slot_soft_bit_gen_type(ESoftBitType iSoftBitType);

signals:
  void signal_no_dip_sync_found();
  void signal_dip_sync_found();
  void signal_show_tii(const std::vector<STiiResult>& iTr);
  void signal_show_spectrum(i32);
  void signal_show_clock_err(f32);
  void signal_set_and_show_freq_corr_rf_Hz(i32);
  void signal_show_freq_corr_bb_Hz(i32);
  void signal_linear_peak_and_rms_level(f32, f32);
};
