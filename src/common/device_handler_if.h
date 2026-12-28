/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C) 2014 .. 2020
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
#pragma  once

#include "glob_defs.h"
#include <QString>
#include <span>

class QWidget;
class IEtiSource;

class IDeviceHandler
{
public:
  virtual ~IDeviceHandler() = default;

  virtual bool restartReader(i32 freq) = 0;
  virtual void stopReader() = 0;
  virtual void setVFOFrequency(i32) = 0;
  virtual i32 getVFOFrequency() = 0;
  virtual i32 getSamples(const std::span<cf32>& oV) = 0;
  virtual i32 Samples() = 0;
  virtual void resetBuffer() = 0;
  virtual void hide() = 0;
  virtual void show() = 0;
  virtual bool isHidden() = 0;
  virtual QString deviceName() = 0;

  virtual void setVisible(bool iVisible) { if (iVisible) show(); else hide(); }
  virtual QWidget* get_widget() { return nullptr; }
  virtual bool isFileInput() {return false;};
  virtual bool should_be_visible() const { return false; } // should the device be visible at startup?
  virtual bool hasDump() {return false;};
  virtual bool startDumping() {return false;};
  virtual void stopDumping() {};

  // only used by file readers, the play position is shown and controlled in the main window
  virtual f32 get_file_duration_s() const { return 0.0f; }
  virtual void jump_to_file_pos_per_mill(i32 /*iPerMill*/) {}
  virtual void set_file_paused(bool /*iPaused*/) {}
  virtual void set_file_fast_mode(bool /*iFastMode*/) {} // play as fast as possible instead of in real time
  virtual void acknowledge_file_progress() {}            // to be called after each handled signal_file_progress
  virtual void acknowledge_file_looped() {}              // to be called after each handled signal_file_looped

  // only used by devices which deliver ETI frames instead of IQ samples
  virtual IEtiSource* get_eti_source() { return nullptr; }
};
