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
#include "band_handler.h"
#include <cstdio>

namespace
{
bool check(const char* const iName, const bool iCondition)
{
  if (!iCondition)
  {
    std::fprintf(stderr, "FAILED: %s\n", iName);
  }
  return iCondition;
}
} // namespace

int main()
{
  bool ok = true;

  ok &= check("Band III channel", BandHandler::get_channel_name(225648) == "12B");
  ok &= check("first Band III channel", BandHandler::get_channel_name(174928) == "05A");
  ok &= check("last Band III channel", BandHandler::get_channel_name(239200) == "13F");
  ok &= check("L-Band channel", BandHandler::get_channel_name(1452960) == "LA");
  ok &= check("last L-Band channel", BandHandler::get_channel_name(1478640) == "LP");
  ok &= check("within tolerance above", BandHandler::get_channel_name(225648 + 100) == "12B");
  ok &= check("within tolerance below", BandHandler::get_channel_name(225648 - 100) == "12B");
  ok &= check("outside tolerance", BandHandler::get_channel_name(225648 + 101).isEmpty());
  ok &= check("between channels", BandHandler::get_channel_name(226500).isEmpty());
  ok &= check("no frequency", BandHandler::get_channel_name(0).isEmpty());
  ok &= check("negative frequency", BandHandler::get_channel_name(-225648).isEmpty());
  ok &= check("FM frequency", BandHandler::get_channel_name(100000).isEmpty());

  if (!ok)
  {
    return 1;
  }

  std::printf("band_handler_test passed\n");
  return 0;
}
