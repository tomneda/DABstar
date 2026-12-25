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

#include "glob_data_types.h"
#include "dab_constants.h"
#include <QComboBox>
#include <QObject>
#include <QString>
#include <QSettings>
#include <QTableWidget>
#include <QFile>
#include <QtXml>
#include <cstdio>

class BandHandler : public QObject
{
Q_OBJECT
public:
  enum class EBand
  {
    BAND_III,
    L_BAND,
    A_BAND
  };

  struct SDabFrequencies
  {
    QString channel;
    i32 fKHz;
    bool skip;
  };

  BandHandler(const QString&, QSettings*);
  ~BandHandler() override;

  void saveSettings();
  void setupChannels(QComboBox* s, EBand iBand);
  void setup_skipList(const QString&);
  i32 get_frequency_Hz(const QString& Channel) const;
  // returns the DAB channel (Band III or L-Band) nearest to the given frequency, empty if no channel is near enough
  static QString get_channel_name(i32 iFreqkHz);
  // returns the DAB channels of the ensembles, or the EId if there is no (known) frequency; iNumPerLine = 0: no line breaks
  static QString get_dab_info_str(const std::vector<SDabInfo>& iDabInfoVec, i32 iNumPerLine = 0);
  i32 firstChannel() const;
  i32 nextChannel(i32) const;
  // i32 prevChannel(i32);
  void show();
  void hide();
  bool isHidden() const;
  QVector<SDabFrequencies> get_channel_entry_list() const;

public slots:
  void slot_cell_selected(i32, i32) const;

private:
  static constexpr i32 cChannelFreqTolerancekHz = 100; // the channels are at least 1568 kHz apart
  QSettings* dabSettings;
  QString fileName;
  SDabFrequencies* selectedBand;
  QTableWidget theTable;

  // i32 lastOf(SDabFrequencies *) const;
  void default_skipList() const;
  void file_skipList(const QString&) const;
  void updateEntry(const QString&) const;
};
