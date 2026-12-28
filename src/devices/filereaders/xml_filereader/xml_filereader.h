/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C) 2013 .. 2019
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

#include <QString>
#include <QFrame>
#include <atomic>
#include "dab_constants.h"
#include "device_handler_if.h"
#include "device_notifier_if.h"
#include "ringbuffer.h"
#include "ui_xmlfiles.h"

class XmlDescriptor;
class XmlReader;

class XmlFileReader final : public IDeviceNotifier, public IDeviceHandler, public Ui_xmlfile_widget
{
Q_OBJECT
public:
  explicit XmlFileReader(const QString&);
  ~XmlFileReader() override;

  i32 getSamples(const std::span<cf32>& oV) override;
  i32 Samples() override;
  bool restartReader(i32) override;
  void stopReader() override;
  void setVFOFrequency(i32) override;
  i32 getVFOFrequency() override;
  void hide() override;
  void show() override;
  bool isHidden() override;
  QWidget* get_widget() override { return &myFrame; }
  bool isFileInput() override;
  void resetBuffer() override;
  QString deviceName() override;
  f32 get_file_duration_s() const override;
  void jump_to_file_pos_per_mill(i32 iPerMill) override;
  void set_file_paused(bool iPaused) override;
  void set_file_fast_mode(bool iFastMode) override;
  void acknowledge_file_progress() override;
  void acknowledge_file_looped() override;
  i64 samplesToRead = 0;
  i64 mFileLength = 0;

private:
  QFrame myFrame;
  std::atomic<bool> running = false;
  RingBuffer<cf32> _I_Buffer;
  FILE* theFile = nullptr;
  XmlDescriptor* theDescriptor = nullptr;
  XmlReader* theReader = nullptr;
  bool mPaused = false;
  bool mFastMode = false;
  i64 compute_nrSamples(XmlDescriptor* f, i32 blockNumber);
  i32 startPoint;

public slots:
  void slot_set_progress(i64, i64);
};


