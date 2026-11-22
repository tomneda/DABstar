/*
 * Copyright (c) 2023 by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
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
#include <cassert> // needed by bit_extractors.h

static inline u8 getBits_1(const u8* d, i32 offset)
{
  return (d[offset]);
}

static inline u8 getBits_2(const u8* d, i32 offset)
{
  u8 res = d[offset];
  res <<= 1;
  res |= d[offset + 1];
  return res;
}

static inline u8 getBits_3(const u8* d, i32 offset)
{
  u8 res = d[offset];
  res <<= 1;
  res |= d[offset + 1];
  res <<= 1;
  res |= d[offset + 2];
  return res;
}

static inline u8 getBits_4(const u8* d, i32 offset)
{
  u8 res = d[offset];
  res <<= 1;
  res |= d[offset + 1];
  res <<= 1;
  res |= d[offset + 2];
  res <<= 1;
  res |= d[offset + 3];
  return res;
}

static inline u8 getBits_5(const u8* d, i32 offset)
{
  u8 res = d[offset];
  res <<= 1;
  res |= d[offset + 1];
  res <<= 1;
  res |= d[offset + 2];
  res <<= 1;
  res |= d[offset + 3];
  res <<= 1;
  res |= d[offset + 4];
  return res;
}

static inline u8 getBits_6(const u8* d, i32 offset)
{
  u8 res = d[offset];
  res <<= 1;
  res |= d[offset + 1];
  res <<= 1;
  res |= d[offset + 2];
  res <<= 1;
  res |= d[offset + 3];
  res <<= 1;
  res |= d[offset + 4];
  res <<= 1;
  res |= d[offset + 5];
  return res;
}

static inline u8 getBits_7(const u8* d, i32 offset)
{
  u8 res = d[offset];
  res <<= 1;
  res |= d[offset + 1];
  res <<= 1;
  res |= d[offset + 2];
  res <<= 1;
  res |= d[offset + 3];
  res <<= 1;
  res |= d[offset + 4];
  res <<= 1;
  res |= d[offset + 5];
  res <<= 1;
  res |= d[offset + 6];
  return res;
}

static inline u8 getBits_8(const u8* d, i32 offset)
{
  u8 res = d[offset];
  res <<= 1;
  res |= d[offset + 1];
  res <<= 1;
  res |= d[offset + 2];
  res <<= 1;
  res |= d[offset + 3];
  res <<= 1;
  res |= d[offset + 4];
  res <<= 1;
  res |= d[offset + 5];
  res <<= 1;
  res |= d[offset + 6];
  res <<= 1;
  res |= d[offset + 7];
  return res;
}

// generic, up to 16 bits
static inline u16 getBits(const u8* d, i32 offset, i16 size)
{
  assert(size <= 16);
  u16 res = 0;

  for (i16 i = 0; i < size; i++)
  {
    res <<= 1;
    res |= (d[offset + i]) /*& 01*/; // we rely that only the LSBit is defined
  }
  return res;
}

// generic, up to 32 bits
static inline u32 getLBits(const u8* d, i32 offset, i16 amount)
{
  assert(amount <= 32);
  u32 res = 0;

  for (i16 i = 0; i < amount; i++)
  {
    res <<= 1;
    res |= (d[offset + i] /*& 01*/); // we rely that only the LSBit is defined
  }
  return res;
}

template<typename T>
static inline bool check_get_bits(T& ioNewExpected, const u8* const ipData, const i32 iOffset, const i16 iNumBits) // returns true if data changed
{
  const u32 actual = getLBits(ipData, iOffset, iNumBits);
  if (actual != ioNewExpected)
  {
    ioNewExpected = actual;
    return true;
  }
  return false;
}

// ---------------------------------------------------------------------------
// Byte-packed big-endian bit extraction (each array element holds 8 bits)
// NOTE: the functions above work on BIT arrays (one bit per element).
//       This function works on BYTE arrays (eight bits per element).
// ---------------------------------------------------------------------------

// Extracts iNumBits bits from a big-endian byte stream ipData.
// iBitOffset: 0-based bit offset counting from the MSB of ipData[0].
// Returns the extracted value (1..32 bits).
static inline u32 extract_bits_from_byte_stream(const u8* const ipData, const i32 iBitOffset, const i32 iNumBits)
{
  assert(ipData != nullptr);
  assert(iBitOffset >= 0);
  assert(iNumBits >= 1);
  assert(iNumBits <= 32); // guarantees at most 5 bytes are loaded into accum (40 bits << 64 bits), so no u64 overflow possible

  u64 accum = 0;
  const i32 firstByte = iBitOffset / 8;
  const i32 lastByte = (iBitOffset + iNumBits - 1) / 8;
  for (i32 i = firstByte; i <= lastByte; ++i)
  {
    accum = (accum << 8) | ipData[i];
  }
  const i32 shift = (lastByte + 1) * 8 - (iBitOffset + iNumBits);
  return static_cast<u32>((accum >> shift) & ((1ULL << iNumBits) - 1));
}

