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
#include "packet_assembler.h"
#include "bit_extractors.h"

namespace
{
constexpr i32 cHeaderBits = 24; // packet header, see ETSI EN 300 401 5.3.2.0
constexpr i32 cCrcBits = 16;

// First/Last flags
constexpr i16 cIntermediate = 0b00;
constexpr i16 cLast = 0b01;
constexpr i16 cFirst = 0b10;
constexpr i16 cSingle = 0b11;
}

PacketAssembler::SResult PacketAssembler::add_packet(const std::span<const u8>& iPacketBits)
{
  SResult result;

  if ((i32)iPacketBits.size() < cHeaderBits + cCrcBits)
  {
    return result;
  }

  const u8* const data = iPacketBits.data();
  const i16 continuityIndex = getBits_2(data, 2);
  const i16 firstLast = getBits_2(data, 4);
  const i32 usefulLength = getBits_7(data, 17);

  result.continuityIndex = continuityIndex;

  // A gap in the continuity index means that packets were lost, so a partly assembled data group is incomplete.
  // Resynchronize to the received index and still handle this packet, as it may start a new data group.
  if (!mFirstPacket && continuityIndex != mExpectedIndex)
  {
    result.continuityMismatch = true;
    result.expectedIndex = mExpectedIndex;
    mWithinSeries = false;
    mDataGroupVec.clear();
  }
  mFirstPacket = false;
  mExpectedIndex = (continuityIndex + 1) % 4;

  if (cHeaderBits + usefulLength * 8 + cCrcBits > (i32)iPacketBits.size())
  {
    mWithinSeries = false;
    mDataGroupVec.clear();
    return result;
  }

  switch (firstLast)
  {
  case cFirst: // a pending series without last packet is dropped
    mDataGroupVec.clear();
    _append_payload(iPacketBits, usefulLength);
    mWithinSeries = true;
    break;

  case cSingle: // a pending series without last packet is dropped
    mDataGroupVec.clear();
    _append_payload(iPacketBits, usefulLength);
    mWithinSeries = false;
    result.dataGroupComplete = true;
    break;

  case cIntermediate:
    if (mWithinSeries)
    {
      _append_payload(iPacketBits, usefulLength);
    }
    else
    {
      mDataGroupVec.clear();
    }
    break;

  case cLast:
    if (mWithinSeries)
    {
      _append_payload(iPacketBits, usefulLength);
      result.dataGroupComplete = true;
    }
    else
    {
      mDataGroupVec.clear();
    }
    mWithinSeries = false;
    break;

  default:
    break;
  }

  return result;
}

void PacketAssembler::_append_payload(const std::span<const u8>& iPacketBits, const i32 iUsefulLengthBytes)
{
  const auto payload = iPacketBits.subspan(cHeaderBits, iUsefulLengthBytes * 8);
  mDataGroupVec.insert(mDataGroupVec.end(), payload.begin(), payload.end());
}
