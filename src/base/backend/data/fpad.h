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

// F-PAD (Fixed Programme Associated Data) according to ETSI EN 300 401, clause 7.4.1.
// The F-PAD consists of the two last bytes of the PAD: byte L-1 (here L1) and byte L (here L0).
//   L1: b7..b6 F-PAD type, b5..b4 X-PAD indicator, b3..b0 Byte L indicator (only for F-PAD type 00)
//   L0: content depends on the Byte L indicator, b1 is the CI flag
// For the Byte L indicator 0001, L0 b7..b2 carries the DRC (Dynamic Range Control) data of the audio frame:
// a gain value in steps of 0.25 dB which is applied to the next audio frame.

#pragma once

#include "glob_data_types.h"

namespace FPad
{
constexpr u8 cByteLIndDrc = 0x1;

constexpr u8 get_fpad_type(const u8 iL1) { return (iL1 >> 6) & 0x3; }
constexpr u8 get_byte_l_indicator(const u8 iL1) { return iL1 & 0xF; }

// true if the byte L (L0) carries DRC data (only defined for F-PAD type 00)
constexpr bool is_drc_signalled(const u8 iL1) { return get_fpad_type(iL1) == 0x0 && get_byte_l_indicator(iL1) == cByteLIndDrc; }

// 6 bit DRC value in steps of 0.25 dB (only valid if is_drc_signalled() is true)
constexpr u8 get_drc_value(const u8 iL0) { return (iL0 >> 2) & 0x3F; }

// Size in bytes of the ScF-CRC field which lies between the X-PAD and the F-PAD in a DAB (MPEG Layer II) audio frame,
// see ETSI TS 103 466, clause B.3. It depends on the bit rate per channel, only with 24 kHz sample rate it is fixed.
constexpr i16 get_scf_crc_size(const i32 iBitRateKbps, const bool iIsMono, const i32 iSampleRate)
{
  if (iSampleRate == 24000)
  {
    return 4;
  }
  const i32 bitRatePerChannel = iIsMono ? iBitRateKbps : iBitRateKbps / 2;
  return bitRatePerChannel >= 56 ? 4 : 2;
}
}
