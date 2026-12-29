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
 *    This file is part of the Qt-DAB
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
#include "dab_constants.h"
#include "dabradio.h"
#include "data_processor.h"
#include "virtual_datahandler.h"
#include "ip_datahandler.h"
#include "mot_handler.h"
#include "journaline_datahandler.h"
#include "tdc_datahandler.h"
#include "bit_extractors.h"
#include "crc.h"
#include <algorithm>

// The main function of this class is to assemble the MSCdatagroups and dispatch to the appropriate handler
DataProcessor::DataProcessor(DabRadio* ipDR, const SPacketData* const ipPD, RingBuffer<u8>* const ipDataBuffer, ServiceDataSink* const ipSink)
  : mpDabRadio(ipDR)
  , mBitRate(ipPD->bitRate)
  , mDSCTy(ipPD->DSCTy)
  , mAppType(ipPD->appTypeVec[0]) // TODO: only first element
  , mPacketAddress(ipPD->PacketAddress)
  , mDGflag(ipPD->DGflag)
  , mFEC_scheme(ipPD->FEC_scheme)
  , mpDataBuffer(ipDataBuffer)
{
  if (ipSink != nullptr && mDSCTy != cDSCTyMot)
  {
    mpDataHandler.reset(new VirtualDataHandler); // only MOT objects are collected for a sink, the other handlers need the GUI
    return;
  }

  switch (mDSCTy)
  {
  case 5:
    if (mAppType == 0x44a)
    {
      qInfo() << "Create Journaline (DSCTy 5, AppType 0x44a) data handler";
      mpDataHandler.reset(new JournalineDataHandler(ipDR));
      break;
    }
    else if (mAppType == 1500)
    {
      qInfo() << "Create ADV (DSCTy 5, AppType 1500) data handler (not implemented)";
      //my_dataHandler = new adv_dataHandler(ipDR, dataBuffer, appType);
      mpDataHandler.reset(new VirtualDataHandler);
      break;
    }
    else if (mAppType == 4)
    {
      qInfo() << "Create TDC (DSCTy 5, AppType 4) data handler";
      mpDataHandler.reset(new tdc_dataHandler(ipDR, mpDataBuffer, mAppType));
      break;
    }
    else
    {
      qWarning() << "DSCTy 5 with AppType" << mAppType << "not supported";
      mpDataHandler.reset(new VirtualDataHandler);
    }
    break;

  case 44:
    qInfo() << "Create Journaline (DSCTy 44) data handler";
    mpDataHandler.reset(new JournalineDataHandler(ipDR));
    break;

  case 59:
    qInfo() << "Create IP (DSCTy 59) data handler";
    mpDataHandler.reset(new IpDataHandler(ipDR, mpDataBuffer));
    break;

  case cDSCTyMot:
  {
    const bool isSpi = std::ranges::find(ipPD->appTypeVec, cUserAppTypeSpi) != ipPD->appTypeVec.cend();
    qInfo() << "Create MOT (DSCTy 60) data handler" << (isSpi ? "for SPI (EPG)" : "");
    mpDataHandler.reset(new MotHandler(ipDR, isSpi, ipSink));
    break;
  }

  default:
    qWarning() << "DSCTy " << mDSCTy << " not supported";
    mpDataHandler.reset(new VirtualDataHandler);
    break;
  }
}

void DataProcessor::add_to_frame(const std::vector<u8>& outV)
{
  //	There is - obviously - some exception, that is
  //	when the DG flag is on and there are no datagroups for DSCTy5

  if ((this->mDSCTy == 5) && (this->mDGflag))
  {  // no datagroups
    _handle_TDC_async_stream(outV);
  }
  else
  {
    _handle_packets(outV);
  }
}

// While for a full mix data and audio there will be a single packet in a
// data compartment, for an empty mix, there may be many more
void DataProcessor::_handle_packets(const std::span<const u8>& iBits)
{
  std::span<const u8> bits = iBits;

  while (true)
  {
    const i32 lengthBits = (i32)bits.size();
    const i32 pLengthBits = (getBits_2(bits.data(), 0) + 1) * 24 * 8;

    if (lengthBits < pLengthBits)
    {  // be on the safe side
      qWarning() << "Packet lengthBits too short" << lengthBits << "bits" << pLengthBits << "needed";
      mPacketLostSinceLastGood = true;
      return;
    }

    _handle_packet(bits.first(pLengthBits));

    bits = bits.subspan(pLengthBits);

    if (bits.size() < 2)
    {
      if (!bits.empty())
      {
        qWarning() << "Packet lengthBits not zero with" << bits.size() << "bits";
      }
      return;
    }
  }
}

// Handle a single DAB packet:
// Note, although not yet encountered, the standard says that there may be multiple streams, to be identified by the address.
// For the time being we only handle a single stream!!!!
void DataProcessor::_handle_packet(const std::span<const u8>& iPacketBits)
{
  // check the CRC first, as a corrupted header could lead to a wrong address or continuity index
  if (!check_CRC_bits(iPacketBits))
  {
    mPacketLostSinceLastGood = true; // the address is unknown, so it may have been one of our packets
    return;
  }

  // see TS 300 401 5.3.2.0
  const i16 address = getBits(iPacketBits.data(), 6, 10);

  if (mPacketAddress != address)
  {
    return;
  }

  const PacketAssembler::SResult result = mPacketAssembler.add_packet(iPacketBits);

  // A mismatch after a dropped packet is the expected consequence of bad reception, only an unexplained gap is of interest.
  if (result.continuityMismatch && !mPacketLostSinceLastGood)
  {
    qDebug() << "Continuity index mismatch without preceding packet loss" << result.continuityIndex << "!=" << result.expectedIndex << "address" << address;
  }
  mPacketLostSinceLastGood = false;

  if (result.dataGroupComplete)
  {
    mpDataHandler->add_MSC_data_group(mPacketAssembler.get_data_group());
  }
}

//	Really no idea what to do here
void DataProcessor::_handle_TDC_async_stream(const std::span<const u8>& iBits)
{
  const u8* const data = iBits.data();
  i16 packetLength = (getBits_2(data, 0) + 1) * 24;
  i16 continuityIndex = getBits_2(data, 2);
  i16 firstLast = getBits_2(data, 4);
  i16 address = getBits(data, 6, 10);
  u16 command = getBits_1(data, 16);
  i16 usefulLength = getBits_7(data, 17);

  (void)packetLength;
  (void)continuityIndex;
  (void)firstLast;
  (void)address;
  (void)command;
  (void)usefulLength;

  if (packetLength * 8 > (i32)iBits.size() || !check_CRC_bits(iBits.first(packetLength * 8)))
  {
    return;
  }
}

//
