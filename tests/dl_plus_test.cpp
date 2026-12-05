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
    ok &= check("artist - title", make_dl_plus_display_text(label, *cmd) == QStringLiteral("Artist: Queen • Title: Bohemian Rhapsody"));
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

  // title only
  if (const auto c = parse_dl_plus_command(make_dl_plus(false, false, true, { 1, 13, 16 })); c.has_value())
  {
    ok &= check("title only", make_dl_plus_display_text(label, *c) == QStringLiteral("Title: Bohemian Rhapsody"));
  }
  else
  {
    ok &= check("title only parsed", false);
  }

  // with album
  const QString labelAlbum = QStringLiteral("Queen/Bohemian Rhapsody/A Night at the Opera");
  if (const auto c = parse_dl_plus_command(make_dl_plus(false, false, true, { 4, 0, 4, 1, 6, 16, 2, 24, 19 })); c.has_value())
  {
    ok &= check("with album", make_dl_plus_display_text(labelAlbum, *c) == QStringLiteral("Artist: Queen • Title: Bohemian Rhapsody • Album: A Night at the Opera"));
  }
  else
  {
    ok &= check("album parsed", false);
  }

  // item not running: programme fallback
  const QString labelProg = QStringLiteral("Morning Show with Anna");
  if (const auto c = parse_dl_plus_command(make_dl_plus(false, true, false, { 33, 0, 11, 36, 18, 3, 1, 0, 6 })); c.has_value())
  {
    ok &= check("programme and host", make_dl_plus_display_text(labelProg, *c) == QStringLiteral("Programme: Morning Show • Host: Anna"));
  }
  else
  {
    ok &= check("programme parsed", false);
  }

  // item not running and no programme tags: empty
  if (const auto c = parse_dl_plus_command(make_dl_plus(false, false, false, { 1, 13, 16 })); c.has_value())
  {
    ok &= check("nothing to show", make_dl_plus_display_text(label, *c).isEmpty());
  }
  else
  {
    ok &= check("not running parsed", false);
  }

  // programme is not shown together with a running item
  const QString labelBoth = QStringLiteral("Queen - Radio Ga Ga - Morning Show");
  if (const auto c = parse_dl_plus_command(make_dl_plus(false, false, true, { 4, 0, 4, 1, 8, 10, 33, 22, 11 })); c.has_value())
  {
    ok &= check("item hides programme", make_dl_plus_display_text(labelBoth, *c) == QStringLiteral("Artist: Queen • Title: Radio Ga Ga"));
  }
  else
  {
    ok &= check("item and programme parsed", false);
  }

  // umlauts are counted as characters
  const QString labelUml = QStringLiteral("Die Ärzte - Schrei nach Liebe");
  if (const auto c = parse_dl_plus_command(make_dl_plus(false, false, true, { 4, 0, 8, 1, 12, 16 })); c.has_value())
  {
    ok &= check("umlauts", make_dl_plus_display_text(labelUml, *c) == QStringLiteral("Artist: Die Ärzte • Title: Schrei nach Liebe"));
  }
  else
  {
    ok &= check("umlauts parsed", false);
  }

  // further information: homepage and phone are appended to the item
  //                                  0         1         2         3         4         5
  //                                  0123456789012345678901234567890123456789012345678901234
  const QString labelExtra = QStringLiteral("ABBA: Waterloo - www.radio.de - Hotline 0800 123");
  if (const auto c = parse_dl_plus_command(make_dl_plus(false, false, true, { 4, 0, 3, 1, 6, 7, 39, 17, 11, 41, 40, 7 })); c.has_value())
  {
    ok &= check("item with homepage and hotline", make_dl_plus_display_text(labelExtra, *c) == QStringLiteral("Artist: ABBA • Title: Waterloo • Homepage: www.radio.de • Hotline: 0800 123"));
  }
  else
  {
    ok &= check("extras parsed", false);
  }

  // homepage only, no item and no programme
  if (const auto c = parse_dl_plus_command(make_dl_plus(false, false, false, { 39, 17, 11 })); c.has_value())
  {
    ok &= check("homepage only", make_dl_plus_display_text(labelExtra, *c) == QStringLiteral("Homepage: www.radio.de"));
  }
  else
  {
    ok &= check("homepage parsed", false);
  }

  // band and genre
  const QString labelBand = QStringLiteral("Toto - Africa - Rock");
  if (const auto c = parse_dl_plus_command(make_dl_plus(false, false, true, { 9, 0, 3, 1, 7, 5, 11, 16, 3 })); c.has_value())
  {
    ok &= check("band with genre", make_dl_plus_display_text(labelBand, *c) == QStringLiteral("Band: Toto • Title: Africa • Genre: Rock"));
  }
  else
  {
    ok &= check("band parsed", false);
  }

  // item details are not shown without a running item, the programme is shown instead
  const QString labelNoItem = QStringLiteral("Night Jazz - Rock - news at 12");
  if (const auto c = parse_dl_plus_command(make_dl_plus(false, false, false, { 33, 0, 9, 11, 13, 3, 12, 20, 9 })); c.has_value())
  {
    ok &= check("no item details without item", make_dl_plus_display_text(labelNoItem, *c) == QStringLiteral("Programme: Night Jazz • News: news at 12"));
  }
  else
  {
    ok &= check("no item parsed", false);
  }

  // station names, private and descriptor tags are not shown
  if (const auto c = parse_dl_plus_command(make_dl_plus(false, false, false, { 31, 0, 3, 56, 6, 7, 63, 17, 11 })); c.has_value())
  {
    ok &= check("station name, private and descriptor hidden", make_dl_plus_display_text(labelExtra, *c).isEmpty());
  }
  else
  {
    ok &= check("hidden types parsed", false);
  }

  return ok ? 0 : 1;
}
