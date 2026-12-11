#include "gui_helpers.h"

#include <QString>
#include <cstdio>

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
}

int main()
{
  bool ok = true;

  ok &= check("web address", make_link_target(QStringLiteral("www.radio.de")) == QStringLiteral("https://www.radio.de"));
  ok &= check("with scheme", make_link_target(QStringLiteral("http://radio.de/x")) == QStringLiteral("http://radio.de/x"));
  ok &= check("e-mail", make_link_target(QStringLiteral("studio@radio.de")) == QStringLiteral("mailto:studio@radio.de"));

  ok &= check("url in the middle", find_first_link_word(QStringLiteral("More at www.radio.de and on air")) == QStringLiteral("www.radio.de"));
  ok &= check("first of two", find_first_link_word(QStringLiteral("ab.de cd.com")) == QStringLiteral("ab.de"));
  ok &= check("upper case", find_first_link_word(QStringLiteral("JETZT AUF RADIO.DE")) == QStringLiteral("RADIO.DE"));
  ok &= check("e-mail word", find_first_link_word(QStringLiteral("Mail to studio@radio.de")).isEmpty());
  ok &= check("e-mail before url", find_first_link_word(QStringLiteral("studio@radio.de or www.radio.de")) == QStringLiteral("www.radio.de"));
  ok &= check("no link", find_first_link_word(QStringLiteral("Queen - Bohemian Rhapsody")).isEmpty());
  ok &= check("null characters", find_first_link_word(QStringLiteral("www.radio.de") + QChar('\0') + QChar('\0')) == QStringLiteral("www.radio.de"));
  ok &= check("empty", find_first_link_word(QString()).isEmpty());

  return ok ? 0 : 1;
}
