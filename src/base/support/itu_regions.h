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

#include "glob_data_types.h"
#include <QString>
#include <unordered_map>

class ItuTables
{
public:
  struct SItuEntry
  {
    const char* ITU_Code;
    const char* ISO_Code; // ISO 3166-1 alpha-2 (lower case, used for the flag icon), empty if not known
    const char* Country;
  };

  ItuTables();
  const SItuEntry& find_ITU_entry(u8 iEcc, u8 iCountryId) const;
  // parses the text shown in the ITU column of the ensemble list, e.g. "D(e0/d)", returns nullptr if not parsable or unknown
  [[nodiscard]] const SItuEntry* find_ITU_entry_from_text(const QString& iItuText) const;
  // resource path of the flag image (32x24 pixels) of the ISO code of an entry, empty if no ISO code is given
  [[nodiscard]] static QString get_flag_file_name(const char* iIsoCode);

private:
  // key: (ecc << 8) | countryId
  using TItuMap = std::unordered_map<u16, SItuEntry>;
  TItuMap mItuMap;
};
