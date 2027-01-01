/*
 * Copyright (c) 2026 by Thomas Neder (https://github.com/tomneda)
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

#include "dl_plus.h"
#include "glob_data_types.h"
#include <QByteArray>
#include <QObject>
#include <QString>
#include <atomic>

// Receives the data of one service, if several services are decoded at the same time (see DeepScanCollector).
// If a backend gets such a sink, its results are given to the sink instead of DabRadio (which relates all data to the currently
// played service). There is no audio output in this case. The sink must live longer than the backends using it.
class ServiceDataSink : public QObject
{
  Q_OBJECT
public:
  // iSpiXPadAppTy: X-PAD application type if the audio service carries SPI (EPG) in the X-PAD, else -1
  explicit ServiceDataSink(const i16 iSpiXPadAppTy = -1, QObject* const ipParent = nullptr)
    : QObject(ipParent)
    , mSpiXPadAppTy(iSpiXPadAppTy)
  {}
  ~ServiceDataSink() override = default;

  [[nodiscard]] i16 get_spi_xpad_app_type() const { return mSpiXPadAppTy; }

  // called from the backend thread
  void add_audio_frames(const i32 iNumFrames, const i32 iNumFaultyFrames)
  {
    mNumAudioFrames += iNumFrames;
    mNumFaultyAudioFrames += iNumFaultyFrames;
  }

  void set_drc_present() { mDrcPresent = true; } // called from the backend thread
  [[nodiscard]] bool is_drc_present() const { return mDrcPresent.load(); } // DRC data were signalled in the audio stream

  [[nodiscard]] i64 get_num_audio_frames() const { return mNumAudioFrames.load(); }
  [[nodiscard]] i64 get_num_faulty_audio_frames() const { return mNumFaultyAudioFrames.load(); }

private:
  const i16 mSpiXPadAppTy;
  std::atomic<i64> mNumAudioFrames = 0;
  std::atomic<i64> mNumFaultyAudioFrames = 0;
  std::atomic<bool> mDrcPresent = false;

signals: // emitted by the backends
  void signal_mot_object(const QByteArray& oData, const QString& oName, i32 oContentType, bool oDirElement);
  void signal_dl_plus(const SDlPlusInfo& oInfo);
};
