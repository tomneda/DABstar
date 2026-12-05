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
#include <QMetaType>
#include <QString>
#include <optional>
#include <span>
#include <vector>

// content types, ETSI TS 102 980 Annex A (identical to the RDS RT+ content types)
enum class EDlPlusContentType : u8
{
  Dummy                     = 0,
  ItemTitle                 = 1,
  ItemAlbum                 = 2,
  ItemTrackNumber           = 3,
  ItemArtist                = 4,
  ItemComposition           = 5,
  ItemMovement              = 6,
  ItemConductor             = 7,
  ItemComposer              = 8,
  ItemBand                  = 9,
  ItemComment               = 10,
  ItemGenre                 = 11,
  InfoNews                  = 12,
  InfoNewsLocal             = 13,
  InfoStockmarket           = 14,
  InfoSport                 = 15,
  InfoLottery               = 16,
  InfoHoroscope             = 17,
  InfoDailyDiversion        = 18,
  InfoHealth                = 19,
  InfoEvent                 = 20,
  InfoScene                 = 21,
  InfoCinema                = 22,
  InfoStupidityMachine      = 23,
  InfoDateTime              = 24,
  InfoWeather               = 25,
  InfoTraffic               = 26,
  InfoAlarm                 = 27,
  InfoAdvertisement         = 28,
  InfoUrl                   = 29,
  InfoOther                 = 30,
  StationNameShort          = 31,
  StationNameLong           = 32,
  ProgrammeNow              = 33,
  ProgrammeNext             = 34,
  ProgrammePart             = 35,
  ProgrammeHost             = 36,
  ProgrammeEditorialStaff   = 37,
  ProgrammeFrequency        = 38,
  ProgrammeHomepage         = 39,
  ProgrammeSubchannel       = 40,
  PhoneHotline              = 41,
  PhoneStudio               = 42,
  PhoneOther                = 43,
  SmsStudio                 = 44,
  SmsOther                  = 45,
  EmailHotline              = 46,
  EmailStudio               = 47,
  EmailOther                = 48,
  MmsOther                  = 49,
  Chat                      = 50,
  ChatCentre                = 51,
  VoteQuestion              = 52,
  VoteCentre                = 53,
  // 54, 55 reserved for future use
  Private1                  = 56,
  Private2                  = 57,
  Private3                  = 58,
  DescriptorPlace           = 59,
  DescriptorAppointment     = 60,
  DescriptorIdentifier      = 61,
  DescriptorPurchase        = 62,
  DescriptorGetData         = 63,
};

struct SDlPlusTag
{
  u8 contentType = 0;  // see EDlPlusContentType
  u8 start = 0;        // index of the first character within the DL message
  u8 lengthMarker = 0; // length of the object minus 1
  bool operator==(const SDlPlusTag&) const = default;
};

struct SDlPlusCommand
{
  bool toggle = false;      // toggle bit of the DL data group, relates the command to the DL message with the same toggle bit
  bool itemToggle = false;  // changes with every new item (e.g. song)
  bool itemRunning = false; // an item is currently running
  std::vector<SDlPlusTag> tags;
  bool operator==(const SDlPlusCommand&) const = default;
};

// iDataGroup: the complete DL data group without the CRC (2 bytes prefix followed by the DL Plus command field)
// returns std::nullopt if it is no (valid) DL Plus tags command
std::optional<SDlPlusCommand> parse_dl_plus_command(const std::span<const u8>& iDataGroup);

// returns the trimmed substring of iLabel the tag points to, or an empty string if the tag is invalid or a dummy
QString get_dl_plus_tag_text(const QString& iLabel, const SDlPlusTag& iTag);

struct SDlPlusKeyText
{
  QString key;  // readable name of the content type, e.g. "Album"
  QString text;
  bool operator==(const SDlPlusKeyText&) const = default;
};

struct SDlPlusInfo
{
  QString artist;    // ITEM.ARTIST (fallback ITEM.BAND), only for a running item
  QString title;     // ITEM.TITLE (fallback ITEM.COMPOSITION), only for a running item
  QString programme; // PROGRAMME.NOW
  QString host;      // PROGRAMME.HOST
  QString homepage;  // PROGRAMME.HOMEPAGE (fallback INFO.URL)
  std::vector<SDlPlusKeyText> others; // all further information in a fixed order, without the texts shown above
  bool operator==(const SDlPlusInfo&) const = default;
  [[nodiscard]] bool is_empty() const;
};

Q_DECLARE_METATYPE(SDlPlusInfo)

// collects the tagged substrings of iLabel:
// - item details (artist, title, album, ...) are only used for a running item
// - programme and host are part of "others" only if artist or title is shown (otherwise they are shown instead of them)
// - station names (shown elsewhere), private and descriptor tags (machine readable data) are not used
SDlPlusInfo make_dl_plus_info(const QString& iLabel, const SDlPlusCommand& iCmd);
