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
#include "itu_regions.h"

#include <QFile>
#include <cstdio>
#include <cstring>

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

bool has_iso(const ItuTables::SItuEntry* const ipEntry, const char* const iIso)
{
  return ipEntry != nullptr && std::strcmp(ipEntry->ISO_Code, iIso) == 0;
}
} // namespace

int main()
{
  const ItuTables itu;
  bool ok = true;

  ok &= check("Germany", has_iso(itu.find_ITU_entry_from_text("D(e0/d)"), "de"));
  ok &= check("Germany second country id", has_iso(itu.find_ITU_entry_from_text("D(e0/1)"), "de"));
  ok &= check("Netherlands", has_iso(itu.find_ITU_entry_from_text("HOL(e3/8)"), "nl"));
  ok &= check("United Kingdom", has_iso(itu.find_ITU_entry_from_text("G(e1/c)"), "gb"));
  ok &= check("Australia (lower case ITU code)", has_iso(itu.find_ITU_entry_from_text("acc(f0/1)"), "au"));
  ok &= check("upper case hex digits", has_iso(itu.find_ITU_entry_from_text("D(E0/D)"), "de"));
  ok &= check("no data", itu.find_ITU_entry_from_text("-") == nullptr);
  ok &= check("empty text", itu.find_ITU_entry_from_text("") == nullptr);
  ok &= check("unknown ECC", itu.find_ITU_entry_from_text("---(00/1)") == nullptr);
  ok &= check("same ISO code as direct lookup", std::strcmp(itu.find_ITU_entry(0xE0, 0x0A).ISO_Code, "at") == 0);
  ok &= check("unknown direct lookup has no ISO code", itu.find_ITU_entry(0x00, 0x01).ISO_Code[0] == '\0');

  ok &= check("flag file name", ItuTables::get_flag_file_name("de") == ":/res/flags/de.png");
  ok &= check("no flag file name without ISO code", ItuTables::get_flag_file_name("").isEmpty() && ItuTables::get_flag_file_name(nullptr).isEmpty());

  // each ISO code used in the table needs a flag file
  for (u32 ecc = 0; ecc <= 0xFF; ++ecc)
  {
    for (u32 cId = 0; cId <= 0xF; ++cId)
    {
      const char* const pIso = itu.find_ITU_entry((u8)ecc, (u8)cId).ISO_Code;
      if (pIso[0] == '\0')
      {
        continue;
      }
      const QString fileName = QString(DABSTAR_SOURCE_DIR "/res/flags/%1.png").arg(QString::fromLatin1(pIso));
      if (!QFile::exists(fileName))
      {
        std::fprintf(stderr, "missing flag file: %s\n", qPrintable(fileName));
        ok = false;
      }
    }
  }

  if (!ok)
  {
    return 1;
  }

  std::printf("itu_regions_test passed\n");
  return 0;
}
