/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C)  2015, 2016, 2017, 2018, 2019, 2020, 2021
 *    Jan van Katwijk (J.vanKatwijk@gmail.com)
 *    Lazy Chair Computing
 *
 *    This file is part of the Qt-DAB 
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

#include "ui_techdata.h"
#include "dab_constants.h"
#include "audio_display.h"
#include "ringbuffer.h"
#include <QFrame>
#include <QObject>
#include <QTimer>

class DabRadio;
class QSettings;

class TechData : public QObject, public Ui_technical_data
{
Q_OBJECT
public:
  TechData(DabRadio*, RingBuffer<i16>* ipAudioBuffer);
  ~TechData() override;

  void show_service_data(const SAudioData* ipAD);
  void show_service_data_addon(const SAudioDataAddOns* ipADAO) const;
  void cleanUp();
  void show();
  void hide();
  void setVisible(bool iVisible) { if (iVisible) show(); else hide(); }
  bool isHidden() const;
  [[nodiscard]] QWidget* get_widget() { return &mFrame; }

private:
  static constexpr i32 cDefaultPlotWindowHeight = 560;
  static constexpr i32 cMinPlotWindowHeight     = 450;
  static constexpr const char* cColorWarning = "#D4A030"; // amber: errors which were corrected
  static constexpr const char* cColorError   = "#E05050"; // red: errors with data loss

  DabRadio* const mpRadioInterface;
  RingBuffer<i16>* mpAudioBuffer;
  QFrame mFrame;
  AudioDisplay* mpAudioDisplay = nullptr;
  i32 mSavedPlotWindowHeight = 0;

  bool mIsDabPlus = false;
  i32 mBitRate = 0;     // kbps, 0 = unknown
  i32 mSampleRate = 0;  // Hz, 0 = unknown
  bool mSbrUsed = false;
  bool mPsUsed = false;

  void _update_codec() const;
  void _update_bitrate() const;
  void _show_fm(const SFmInfo& iFmInfo) const;
  void _show_dab(const std::vector<SDabInfo>& iDabInfoVec) const;
  void _set_reception_not_available() const;
  static void _set_error_count(QLabel* ipLbl, i32 iVal, const char* iColor);
  void _update_audio_plot_mode(EAudioPlotMode iMode);

public slots:
  void slot_show_rs_corrections(i32 iRsCorrections, i32 iCrcErrors) const;
  void slot_show_rs_errors(i32 iRsErrors) const;
  void slot_show_language(i32) const;
  void slot_show_sample_rate_and_audio_flags(i32 iSampleRate, bool iSbrUsed, bool iPsUsed);
  void slot_audio_data_available(i32, i32) const;
};


