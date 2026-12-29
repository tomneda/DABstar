/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C) 2015 .. 2017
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

#include "dab_constants.h"
#include "virtual_datahandler.h"
#include "spi_types.h"
#include <array>
#include <chrono>
#include <vector>

class DabRadio;
class ServiceDataSink;
class MotObject;
class MotDirectory;

class MotHandler : public VirtualDataHandler
{
public:
  MotHandler(DabRadio* ipRadio, bool iIsSpi, ServiceDataSink* ipSink = nullptr); // iIsSpi: MOT carousel of an SPI (EPG) service
  ~MotHandler() override;

  void add_MSC_data_group(const std::vector<u8>&) override;
private:
  // we "cache" the most recent single motSlides (not those in a directory)
  struct SMotTable
  {
    u16 transportId;
    i32 orderNumber;
    MotObject* motSlide;
  };

  MotDirectory* mpDirectory = nullptr;
  static constexpr std::chrono::milliseconds cActivityMinInterval{ 100 }; // limits the activity notifications to the GUI

  DabRadio* const mpRadioInterface;
  const bool mIsSpi;
  ServiceDataSink* const mpSink; // see MotObject
  std::array<std::chrono::steady_clock::time_point, Spi::cNumContentKinds> mLastActivityTimes{}; // per SPI content kind
  const std::chrono::steady_clock::time_point mCreationTime = std::chrono::steady_clock::now(); // for the debug log of the reception time
  int mOrderNumber = 0;
  std::array<SMotTable, 15> mMotTable; // TODO: are 55 or 15 the better number?

  void _signal_activity(Spi::EContentKind iKind);
  void setHandle(MotObject*, u16);
  MotObject* getHandle(u16) const;
};


