/*
 * This file is adapted by Thomas Neder (https://github.com/tomneda)
 *
 * This project was originally forked from the project Qt-DAB by Jan van Katwijk. See https://github.com/JvanKatwijk/qt-dab.
 * Due to massive changes it got the new name DABstar. See: https://github.com/tomneda/DABstar
 *
 * The original copyright information is preserved below and is acknowledged.
 */

/*
 *    Copyright (C) 2013 .. 2020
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
#include <array>
#include <cassert>

namespace PhaseTableDetail
{
  struct SPhaseTableElement
  {
    i32 kmin;
    i32 kmax;
    i32 i;
    i32 n;
  };

  // Mode I, EN 300 401 table 39. Each row covers 32 carriers: k' = kmin, the phase is pi/2 * (h[i][k - k'] + n).
  inline constexpr std::array<SPhaseTableElement, 48> cModeI_table {{
    { -768,  -737,  0, 1 },
    { -736,  -705,  1, 2 },
    { -704,  -673,  2, 0 },
    { -672,  -641,  3, 1 },
    { -640,  -609,  0, 3 },
    { -608,  -577,  1, 2 },
    { -576,  -545,  2, 2 },
    { -544,  -513,  3, 3 },
    { -512,  -481,  0, 2 },
    { -480,  -449,  1, 1 },
    { -448,  -417,  2, 2 },
    { -416,  -385,  3, 3 },
    { -384,  -353,  0, 1 },
    { -352,  -321,  1, 2 },
    { -320,  -289,  2, 3 },
    { -288,  -257,  3, 3 },
    { -256,  -225,  0, 2 },
    { -224,  -193,  1, 2 },
    { -192,  -161,  2, 2 },
    { -160,  -129,  3, 1 },
    { -128,  -97,   0, 1 },
    { -96,   -65,   1, 3 },
    { -64,   -33,   2, 1 },
    { -32,   -1,    3, 2 },
    { 1,     32,    0, 3 },
    { 33,    64,    3, 1 },
    { 65,    96,    2, 1 },
    { 97,    128,   1, 1 },
    { 129,   160,   0, 2 },
    { 161,   192,   3, 2 },
    { 193,   224,   2, 1 },
    { 225,   256,   1, 0 },
    { 257,   288,   0, 2 },
    { 289,   320,   3, 2 },
    { 321,   352,   2, 3 },
    { 353,   384,   1, 3 },
    { 385,   416,   0, 0 },
    { 417,   448,   3, 2 },
    { 449,   480,   2, 1 },
    { 481,   512,   1, 3 },
    { 513,   544,   0, 3 },
    { 545,   576,   3, 3 },
    { 577,   608,   2, 3 },
    { 609,   640,   1, 0 },
    { 641,   672,   0, 3 },
    { 673,   704,   3, 0 },
    { 705,   736,   2, 1 },
    { 737,   768,   1, 1 }
  }};

  // EN 300 401 table 40, values in units of pi/2
  inline constexpr i8 cH[4][32] = {
    { 0, 2, 0, 0, 0, 0, 1, 1, 2, 0, 0, 0, 2, 2, 1, 1, 0, 2, 0, 0, 0, 0, 1, 1, 2, 0, 0, 0, 2, 2, 1, 1 },
    { 0, 3, 2, 3, 0, 1, 3, 0, 2, 1, 2, 3, 2, 3, 3, 0, 0, 3, 2, 3, 0, 1, 3, 0, 2, 1, 2, 3, 2, 3, 3, 0 },
    { 0, 0, 0, 2, 0, 2, 1, 3, 2, 2, 0, 2, 2, 0, 1, 3, 0, 0, 0, 2, 0, 2, 1, 3, 2, 2, 0, 2, 2, 0, 1, 3 },
    { 0, 1, 2, 1, 0, 3, 3, 2, 2, 3, 2, 1, 2, 1, 3, 2, 0, 1, 2, 1, 0, 3, 3, 2, 2, 3, 2, 1, 2, 1, 3, 2 }
  };

  // exp(j * q * pi/2) for q = 0..3, exact values without trigonometry
  inline constexpr cf32 cQpsk[4] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };

  // phase of carrier iK in units of pi/2 (0..3)
  constexpr i32 get_quadrant(const i32 iK)
  {
    assert(iK != 0 && iK >= -cK / 2 && iK <= cK / 2);

    // the carrier k = 0 is not in the table, so the rows for k > 0 start at k = 1
    const i32 row = (iK < 0 ? (iK + cK / 2) / 32 : cK / 64 + (iK - 1) / 32);
    const SPhaseTableElement& e = cModeI_table[row];
    assert(e.kmin <= iK && iK <= e.kmax);

    return (cH[e.i][iK - e.kmin] + e.n) & 3;
  }

  // the phase reference symbol in the frequency domain, DC and the unused carriers are zero
  constexpr TArrayTu make_ref_table()
  {
    TArrayTu table{};

    for (i32 i = 1; i <= cK / 2; i++) // skip DC
    {
      table[0   + i] = cQpsk[get_quadrant(i)];
      table[cTu - i] = cQpsk[get_quadrant(-i)];
    }
    return table;
  }
}

// The table is calculated at compile time and exists only once, independent of the number of derived objects.
class PhaseTable
{
public:
  alignas(64) static constexpr TArrayTu cRefTable = PhaseTableDetail::make_ref_table();
};
