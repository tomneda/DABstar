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

// Assembles the MSC data groups out of the packets of one packet address (see ETSI EN 300 401 5.3.2) and checks the continuity index.
// It has no dependencies to the GUI or the DAB backend, so it can be tested on its own.

#include "glob_data_types.h"
#include <span>
#include <vector>

class PacketAssembler
{
public:
  struct SResult
  {
    bool continuityMismatch = false; // a packet of this address was lost before, a partly assembled data group was dropped
    bool dataGroupComplete = false;  // get_data_group() contains a complete data group
    i16 continuityIndex = 0;         // received continuity index
    i16 expectedIndex = 0;           // expected continuity index (only valid on continuityMismatch)
  };

  PacketAssembler() = default;
  ~PacketAssembler() = default;

  // iPacketBits is one packet (one bit per byte) with the given packet address, the packet CRC must have been checked before
  SResult add_packet(const std::span<const u8>& iPacketBits);

  const std::vector<u8>& get_data_group() const { return mDataGroupVec; } // one bit per byte

private:
  i16 mExpectedIndex = 0;
  bool mFirstPacket = true;    // no continuity check possible on the first packet
  bool mWithinSeries = false;  // a first packet was received, waiting for intermediate and last packets
  std::vector<u8> mDataGroupVec;

  void _append_payload(const std::span<const u8>& iPacketBits, i32 iUsefulLengthBytes);
};
