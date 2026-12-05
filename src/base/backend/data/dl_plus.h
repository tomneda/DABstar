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

// Dynamic Label Plus (DL Plus) according to ETSI TS 102 980.
// A DL Plus command is a special Dynamic Label data group (C flag set, command 0b0010) which carries tags pointing to
// substrings (e.g. title and artist) of the Dynamic Label message with the same toggle bit.

#pragma once

#include "glob_data_types.h"
#include <QString>
#include <optional>
#include <span>
#include <vector>

// content types, ETSI TS 102 980 Annex A (only the ones used here are listed)
enum class EDlPlusContentType : u8
{
  Dummy          = 0,
  ItemTitle      = 1,
  ItemAlbum      = 2,
  ItemArtist     = 4,
  ProgrammeNow   = 33,
  ProgrammeHost  = 36,
};

struct SDlPlusTag
{
  u8 contentType = 0;  // see EDlPlusContentType
  u8 start = 0;        // index of the first character within the DL message
  u8 lengthMarker = 0; // length of the object minus 1
};

struct SDlPlusCommand
{
  bool toggle = false;      // toggle bit of the DL data group, relates the command to the DL message with the same toggle bit
  bool itemToggle = false;  // changes with every new item (e.g. song)
  bool itemRunning = false; // an item is currently running
  std::vector<SDlPlusTag> tags;
};

// iDataGroup: the complete DL data group without the CRC (2 bytes prefix followed by the DL Plus command field)
// returns std::nullopt if it is no (valid) DL Plus tags command
std::optional<SDlPlusCommand> parse_dl_plus_command(const std::span<const u8>& iDataGroup);

// returns the trimmed substring of iLabel the tag points to, or an empty string if the tag is invalid or a dummy
QString get_dl_plus_tag_text(const QString& iLabel, const SDlPlusTag& iTag);

// builds a short display text from the tagged substrings of iLabel:
// "Artist – Title (Album)" for a running item, otherwise "Programme • Host", otherwise an empty string
QString make_dl_plus_display_text(const QString& iLabel, const SDlPlusCommand& iCmd);
