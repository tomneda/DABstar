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

  if (iCmd.itemRunning)
  {
    const QString artist = find_text(EDlPlusContentType::ItemArtist);
    const QString title = find_text(EDlPlusContentType::ItemTitle);

    if (!artist.isEmpty() || !title.isEmpty())
    {
      QString text = artist;
      if (!artist.isEmpty() && !title.isEmpty())
      {
        text += QSL(" – ");
      }
      text += title;

      const QString album = find_text(EDlPlusContentType::ItemAlbum);
      if (!album.isEmpty())
      {
        text += QSL(" (") + album + QSL(")");
      }
      return text;
    }
  }

  const QString programme = find_text(EDlPlusContentType::ProgrammeNow);
  const QString host = find_text(EDlPlusContentType::ProgrammeHost);

  if (!programme.isEmpty() && !host.isEmpty())
  {
    return programme + QSL(" • ") + host;
  }

  return programme.isEmpty() ? host : programme;
}
