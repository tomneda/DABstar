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

#include "dl_plus.h"
#include "qt_compat.h"
#include <QStringList>

std::optional<SDlPlusCommand> parse_dl_plus_command(const std::span<const u8>& iDataGroup)
{
  if (iDataGroup.size() < 3)
  {
    return std::nullopt;
  }

  const u8 prefix0 = iDataGroup[0];
  const bool cFlag = (prefix0 & 0x10) != 0;
  const u8 command = prefix0 & 0x0F;

  if (!cFlag || command != 0x02)
  {
    return std::nullopt; // no DL Plus command
  }

  const usize fieldLength = (iDataGroup[1] & 0x0F) + 1;

  if (iDataGroup.size() < 2 + fieldLength)
  {
    return std::nullopt;
  }

  const std::span<const u8> field = iDataGroup.subspan(2, fieldLength);
  const u8 cId = field[0] >> 4;

  if (cId != 0)
  {
    return std::nullopt; // only the DL Plus tags command is supported
  }

  const usize numTags = (field[0] & 0x03) + 1;

  if (field.size() < 1 + 3 * numTags)
  {
    return std::nullopt;
  }

  SDlPlusCommand cmd;
  cmd.toggle = (prefix0 & 0x80) != 0;
  cmd.itemToggle = (field[0] & 0x08) != 0;
  cmd.itemRunning = (field[0] & 0x04) != 0;
  cmd.tags.reserve(numTags);

  for (usize tagIdx = 0; tagIdx < numTags; ++tagIdx)
  {
    const usize base = 1 + 3 * tagIdx;
    SDlPlusTag tag;
    tag.contentType = field[base + 0] & 0x7F;
    tag.start = field[base + 1] & 0x7F;
    tag.lengthMarker = field[base + 2] & 0x7F;
    cmd.tags.push_back(tag);
  }

  return cmd;
}

QString get_dl_plus_tag_text(const QString& iLabel, const SDlPlusTag& iTag)
{
  if (iTag.contentType == (u8)EDlPlusContentType::Dummy)
  {
    return {};
  }

  const i32 length = iTag.lengthMarker + 1;

  if (iTag.start + length > iLabel.size())
  {
    return {};
  }

  return iLabel.mid(iTag.start, length).trimmed();
}

namespace
{
struct SExtraInfo
{
  EDlPlusContentType contentType;
  const char* prefix; // shown in front of the text, empty if the text speaks for itself
};

// further information shown after the main part, in this order
constexpr SExtraInfo cExtraInfos[] =
{
  { EDlPlusContentType::ItemComposition,         "" },
  { EDlPlusContentType::ItemMovement,            "" },
  { EDlPlusContentType::ItemTrackNumber,         "Track " },
  { EDlPlusContentType::ItemBand,                "Band: " },
  { EDlPlusContentType::ItemComposer,            "Composer: " },
  { EDlPlusContentType::ItemConductor,           "Conductor: " },
  { EDlPlusContentType::ItemGenre,               "Genre: " },
  { EDlPlusContentType::ItemComment,             "" },
  { EDlPlusContentType::ProgrammePart,           "" },
  { EDlPlusContentType::ProgrammeNext,           "Next: " },
  { EDlPlusContentType::ProgrammeEditorialStaff, "Editorial: " },
  { EDlPlusContentType::ProgrammeHomepage,       "" },
  { EDlPlusContentType::ProgrammeFrequency,      "Frequency: " },
  { EDlPlusContentType::ProgrammeSubchannel,     "" },
  { EDlPlusContentType::InfoNews,                "News: " },
  { EDlPlusContentType::InfoNewsLocal,           "Local news: " },
  { EDlPlusContentType::InfoTraffic,             "Traffic: " },
  { EDlPlusContentType::InfoWeather,             "Weather: " },
  { EDlPlusContentType::InfoAlarm,               "Alarm: " },
  { EDlPlusContentType::InfoSport,               "Sport: " },
  { EDlPlusContentType::InfoStockmarket,         "Stocks: " },
  { EDlPlusContentType::InfoLottery,             "Lottery: " },
  { EDlPlusContentType::InfoHoroscope,           "Horoscope: " },
  { EDlPlusContentType::InfoDailyDiversion,      "" },
  { EDlPlusContentType::InfoHealth,              "Health: " },
  { EDlPlusContentType::InfoEvent,               "Event: " },
  { EDlPlusContentType::InfoScene,               "Scene: " },
  { EDlPlusContentType::InfoCinema,              "Cinema: " },
  { EDlPlusContentType::InfoStupidityMachine,    "" },
  { EDlPlusContentType::InfoDateTime,            "" },
  { EDlPlusContentType::InfoAdvertisement,       "Ad: " },
  { EDlPlusContentType::InfoUrl,                 "" },
  { EDlPlusContentType::InfoOther,               "" },
  { EDlPlusContentType::PhoneHotline,            "Hotline: " },
  { EDlPlusContentType::PhoneStudio,             "Studio phone: " },
  { EDlPlusContentType::PhoneOther,              "Phone: " },
  { EDlPlusContentType::SmsStudio,               "Studio SMS: " },
  { EDlPlusContentType::SmsOther,                "SMS: " },
  { EDlPlusContentType::EmailHotline,            "Hotline e-mail: " },
  { EDlPlusContentType::EmailStudio,             "Studio e-mail: " },
  { EDlPlusContentType::EmailOther,              "E-mail: " },
  { EDlPlusContentType::MmsOther,                "MMS: " },
  { EDlPlusContentType::Chat,                    "Chat: " },
  { EDlPlusContentType::ChatCentre,              "Chat: " },
  { EDlPlusContentType::VoteQuestion,            "Vote: " },
  { EDlPlusContentType::VoteCentre,              "Vote: " },
};

bool is_item_type(const EDlPlusContentType iContentType)
{
  return iContentType >= EDlPlusContentType::ItemTitle && iContentType <= EDlPlusContentType::ItemGenre;
}
}

QString make_dl_plus_display_text(const QString& iLabel, const SDlPlusCommand& iCmd)
{
  const auto find_text = [&iLabel, &iCmd](const EDlPlusContentType iContentType)
  {
    for (const SDlPlusTag& tag : iCmd.tags)
    {
      if (tag.contentType == (u8)iContentType)
      {
        const QString text = get_dl_plus_tag_text(iLabel, tag);
        if (!text.isEmpty())
        {
          return text;
        }
      }
    }
    return QString();
  };

  QStringList parts;
  QString mainText;

  if (iCmd.itemRunning)
  {
    QString artist = find_text(EDlPlusContentType::ItemArtist);
    if (artist.isEmpty())
    {
      artist = find_text(EDlPlusContentType::ItemBand);
    }
    QString title = find_text(EDlPlusContentType::ItemTitle);
    if (title.isEmpty())
    {
      title = find_text(EDlPlusContentType::ItemComposition);
    }

    if (!artist.isEmpty() || !title.isEmpty())
    {
      mainText = artist;
      if (!artist.isEmpty() && !title.isEmpty())
      {
        mainText += QSL(" – ");
      }
      mainText += title;

      const QString album = find_text(EDlPlusContentType::ItemAlbum);
      if (!album.isEmpty())
      {
        mainText += QSL(" (") + album + QSL(")");
      }
      parts.append(mainText);
    }
  }

  if (mainText.isEmpty())
  {
    const QString programme = find_text(EDlPlusContentType::ProgrammeNow);
    const QString host = find_text(EDlPlusContentType::ProgrammeHost);
    if (!programme.isEmpty())
    {
      parts.append(programme);
    }
    if (!host.isEmpty())
    {
      parts.append(host);
    }
  }

  QStringList shownTexts = parts; // avoid showing the same text twice (e.g. band already used as artist)
  if (!mainText.isEmpty())
  {
    shownTexts.append(find_text(EDlPlusContentType::ItemArtist));
    shownTexts.append(find_text(EDlPlusContentType::ItemBand));
    shownTexts.append(find_text(EDlPlusContentType::ItemTitle));
    shownTexts.append(find_text(EDlPlusContentType::ItemComposition));
  }

  for (const SExtraInfo& extra : cExtraInfos)
  {
    if (is_item_type(extra.contentType) && (!iCmd.itemRunning || mainText.isEmpty()))
    {
      continue; // item details only together with a running item
    }

    for (const SDlPlusTag& tag : iCmd.tags)
    {
      if (tag.contentType != (u8)extra.contentType)
      {
        continue;
      }
      const QString text = get_dl_plus_tag_text(iLabel, tag);
      if (!text.isEmpty() && !shownTexts.contains(text))
      {
        shownTexts.append(text);
        parts.append(QString::fromUtf8(extra.prefix) + text);
      }
    }
  }

  return parts.join(QSL(" • "));
}
