/*
 * This file was original taken from AbracaDABra and is adapted by Thomas Neder
 * (https://github.com/tomneda)
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 * This file is part of the AbracaDABra project
 *
 * MIT License
 *
  * Copyright (c) 2019-2023 Petr Kopecký <xkejpi (at) gmail (dot) com>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#pragma once

#include <QObject>
#include <QAudioDevice>
#include "audiofifo.h"
#include "audio_leveler.h"
#include "audio_effects.h"

class AudioIODevice;

class IAudioOutput : public QObject
{
  Q_OBJECT

public:
  ~IAudioOutput() override = default;

  virtual const AudioIODevice* get_audio_io_device() const = 0;
  virtual QList<QAudioDevice> get_audio_device_list() const = 0;

public slots:
  virtual void slot_start(SAudioFifo* iBuffer) = 0;
  virtual void slot_restart(SAudioFifo* iBuffer) = 0;
  virtual void slot_stop() = 0;
  virtual void slot_set_mute(bool iActive) = 0;
  virtual void slot_set_test_tone(bool iActive) = 0;
  virtual void slot_set_peak_level_delay(i32 iDelaySteps) = 0;
  virtual void slot_set_audio_leveler_params(const SAudioLevelerParams& iParams) = 0;
  virtual void slot_set_audio_effects_params(const SAudioEffectsParams& iParams) = 0;
  virtual void slot_set_volume(i32 value) = 0;
  virtual void slot_set_audio_device(const QByteArray& deviceId) = 0;

signals:
  void signal_audio_devices_list(const QList<QAudioDevice>& deviceList);
  void signal_audio_device_changed(const QByteArray& id);
};
