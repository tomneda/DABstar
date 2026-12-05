#include "dl_plus.h"

#include <QString>
#include <cstdio>
#include <vector>

namespace
{
bool check(const char* const iName, const bool iCondition)
{
  if (iCondition)
  {
    return true;
  }
  std::fprintf(stderr, "%s failed\n", iName);
  return false;
}

// builds a DL Plus data group (without CRC), iTags contains 3 bytes per tag
std::vector<u8> make_dl_plus(const bool iToggle, const bool iItemToggle, const bool iItemRunning, const std::vector<u8>& iTags)
{
  const u8 numTags = (u8)(iTags.size() / 3);
  std::vector<u8> dg;
  dg.push_back((u8)((iToggle ? 0x80 : 0x00) | 0x60 | 0x10 | 0x02)); // T, F=1, L=1, C=1, command DL Plus
  dg.push_back((u8)(iTags.size() & 0x0F)); // field length - 1 = 1 + 3 * numTags - 1
  dg.push_back((u8)((iItemToggle ? 0x08 : 0x00) | (iItemRunning ? 0x04 : 0x00) | (numTags - 1))); // CId = 0
  dg.insert(dg.end(), iTags.begin(), iTags.end());
  return dg;
}
}

int main()
{
  bool ok = true;

  //                        0         1         2
  //                        0123456789012345678901234567
  const QString label = QStringLiteral("Now: Queen - Bohemian Rhapsody");
  // artist "Queen" at 5 (length 5), title "Bohemian Rhapsody" at 13 (length 17)
  const std::vector<u8> dgTitleArtist = make_dl_plus(true, false, true, { 1, 13, 16, 4, 5, 4 });

  const auto cmd = parse_dl_plus_command(dgTitleArtist);
  ok &= check("valid command is parsed", cmd.has_value());
  if (cmd.has_value())
  {
    ok &= check("toggle", cmd->toggle);
    ok &= check("item toggle", !cmd->itemToggle);
    ok &= check("item running", cmd->itemRunning);
    ok &= check("two tags", cmd->tags.size() == 2);
    ok &= check("tag 0 content", cmd->tags.size() == 2 && cmd->tags[0].contentType == 1 && cmd->tags[0].start == 13 && cmd->tags[0].lengthMarker == 16);
  }

  // rejected commands
  std::vector<u8> dgBad = dgTitleArtist;
  dgBad[2] |= 0x10; // CId = 1
  ok &= check("CId != 0 is rejected", !parse_dl_plus_command(dgBad).has_value());
  dgBad = dgTitleArtist;
  dgBad[0] = (u8)((dgBad[0] & 0xF0) | 0x01); // clear display command
  ok &= check("other command is rejected", !parse_dl_plus_command(dgBad).has_value());
  dgBad = dgTitleArtist;
  dgBad[0] &= (u8)~0x10; // no C flag
  ok &= check("text segment is rejected", !parse_dl_plus_command(dgBad).has_value());
  dgBad = dgTitleArtist;
  dgBad.pop_back();
  ok &= check("too short data group is rejected", !parse_dl_plus_command(dgBad).has_value());
  dgBad = dgTitleArtist;
  dgBad[1] = 2; // field length 3 is too short for two tags
  ok &= check("too short field for tags is rejected", !parse_dl_plus_command(dgBad).has_value());

  // single tags
  ok &= check("dummy tag is ignored", get_dl_plus_tag_text(label, SDlPlusTag{ 0, 5, 4 }).isEmpty());
  ok &= check("tag outside label is ignored", get_dl_plus_tag_text(label, SDlPlusTag{ 1, 20, 20 }).isEmpty());
  ok &= check("tag at label end", get_dl_plus_tag_text(label, SDlPlusTag{ 1, 13, 16 }) == QStringLiteral("Bohemian Rhapsody"));
  ok &= check("tag text is trimmed", get_dl_plus_tag_text(label, SDlPlusTag{ 4, 4, 6 }) == QStringLiteral("Queen"));

  // artist and title
  if (cmd.has_value())
  {
    const SDlPlusInfo info = make_dl_plus_info(label, *cmd);
    ok &= check("artist", info.artist == QStringLiteral("Queen"));
    ok &= check("title", info.title == QStringLiteral("Bohemian Rhapsody"));
    ok &= check("no others", info.others.empty());
    ok &= check("not empty", !info.is_empty());
  }

  // album, homepage and hotline: album and hotline in others, homepage in an own field
  //                                  0         1         2         3         4         5
  //                                  0123456789012345678901234567890123456789012345678901234
  const QString labelExtra = QStringLiteral("ABBA: Waterloo - www.radio.de - Hotline 0800 123");
  if (const auto c = parse_dl_plus_command(make_dl_plus(false, false, true, { 4, 0, 3, 1, 6, 7, 39, 17, 11, 41, 40, 7 })); c.has_value())
  {
    const SDlPlusInfo info = make_dl_plus_info(labelExtra, *c);
    ok &= check("extra artist", info.artist == QStringLiteral("ABBA"));
    ok &= check("extra title", info.title == QStringLiteral("Waterloo"));
    ok &= check("homepage", info.homepage == QStringLiteral("www.radio.de"));
    ok &= check("hotline in others", info.others.size() == 1 && info.others[0] == SDlPlusKeyText{ QStringLiteral("Hotline"), QStringLiteral("0800 123") });
  }
  else
  {
    ok &= check("extras parsed", false);
  }

  // INFO.URL as homepage fallback
  if (const auto c = parse_dl_plus_command(make_dl_plus(false, false, false, { 29, 17, 11 })); c.has_value())
  {
    const SDlPlusInfo info = make_dl_plus_info(labelExtra, *c);
    ok &= check("info url as homepage", info.homepage == QStringLiteral("www.radio.de") && info.others.empty());
  }
  else
  {
    ok &= check("info url parsed", false);
  }

  // band and composition as fallback, genre in others
  const QString labelBand = QStringLiteral("Toto - Africa - Rock");
  if (const auto c = parse_dl_plus_command(make_dl_plus(false, false, true, { 9, 0, 3, 5, 7, 5, 11, 16, 3 })); c.has_value())
  {
    const SDlPlusInfo info = make_dl_plus_info(labelBand, *c);
    ok &= check("band as artist", info.artist == QStringLiteral("Toto"));
    ok &= check("composition as title", info.title == QStringLiteral("Africa"));
    ok &= check("genre in others", info.others.size() == 1 && info.others[0].key == QStringLiteral("Genre") && info.others[0].text == QStringLiteral("Rock"));
  }
  else
  {
    ok &= check("band parsed", false);
  }

  // album in others, ordered before the hotline
  const QString labelAlbum = QStringLiteral("Queen/Bohemian Rhapsody/A Night at the Opera");
  if (const auto c = parse_dl_plus_command(make_dl_plus(false, false, true, { 4, 0, 4, 1, 6, 16, 2, 24, 19 })); c.has_value())
  {
    const SDlPlusInfo info = make_dl_plus_info(labelAlbum, *c);
    ok &= check("album in others", info.others.size() == 1 && info.others[0] == SDlPlusKeyText{ QStringLiteral("Album"), QStringLiteral("A Night at the Opera") });
  }
  else
  {
    ok &= check("album parsed", false);
  }

  // item not running: no item fields, programme and host, item details are dropped
  const QString labelProg = QStringLiteral("Morning Show with Anna");
  if (const auto c = parse_dl_plus_command(make_dl_plus(false, true, false, { 33, 0, 11, 36, 18, 3, 1, 0, 6 })); c.has_value())
  {
    const SDlPlusInfo info = make_dl_plus_info(labelProg, *c);
    ok &= check("no artist without item", info.artist.isEmpty() && info.title.isEmpty());
    ok &= check("programme", info.programme == QStringLiteral("Morning Show"));
    ok &= check("host", info.host == QStringLiteral("Anna"));
    ok &= check("programme not in others without item", info.others.empty());
  }
  else
  {
    ok &= check("programme parsed", false);
  }

  // item running: programme is part of the others
  const QString labelBoth = QStringLiteral("Queen - Radio Ga Ga - Morning Show");
  if (const auto c = parse_dl_plus_command(make_dl_plus(false, false, true, { 4, 0, 4, 1, 8, 10, 33, 22, 11 })); c.has_value())
  {
    const SDlPlusInfo info = make_dl_plus_info(labelBoth, *c);
    ok &= check("programme with item", info.programme == QStringLiteral("Morning Show"));
    ok &= check("programme in others with item", info.others.size() == 1 && info.others[0].key == QStringLiteral("Programme"));
  }
  else
  {
    ok &= check("item and programme parsed", false);
  }

  // station names, private and descriptor tags are not used
  if (const auto c = parse_dl_plus_command(make_dl_plus(false, false, false, { 31, 0, 3, 56, 6, 7, 63, 17, 11 })); c.has_value())
  {
    ok &= check("station name, private and descriptor hidden", make_dl_plus_info(labelExtra, *c).is_empty());
  }
  else
  {
    ok &= check("hidden types parsed", false);
  }

  // umlauts are counted as characters
  const QString labelUml = QStringLiteral("Die Ärzte - Schrei nach Liebe");
  if (const auto c = parse_dl_plus_command(make_dl_plus(false, false, true, { 4, 0, 8, 1, 12, 16 })); c.has_value())
  {
    const SDlPlusInfo info = make_dl_plus_info(labelUml, *c);
    ok &= check("umlauts", info.artist == QStringLiteral("Die Ärzte") && info.title == QStringLiteral("Schrei nach Liebe"));
  }
  else
  {
    ok &= check("umlauts parsed", false);
  }

  ok &= check("default info is empty", SDlPlusInfo{}.is_empty());

  return ok ? 0 : 1;
}
