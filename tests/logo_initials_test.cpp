#include "gui_helpers.h"

#include <cstdio>

namespace
{
bool check(const char* const iLabel, const char* const iExpected)
{
  const QString actual = get_logo_initials(QString::fromUtf8(iLabel));
  if (actual == QString::fromUtf8(iExpected))
  {
    return true;
  }
  std::fprintf(stderr, "'%s': got '%s', expected '%s'\n", iLabel, actual.toUtf8().constData(), iExpected);
  return false;
}
}

int main()
{
  bool ok = true;

  ok &= check("Bayern 3", "B3");
  ok &= check("DLF Kultur", "DK");
  ok &= check("antenne bayern", "AB");
  ok &= check("Radio Bob Rock", "RB");     // at most two letters
  ok &= check("  SWR3  ", "S3");           // single word -> first letter and first digit
  ok &= check("Bayern3", "B3");
  ok &= check("SWR1BW", "S1");
  ok &= check("Antenne", "A");             // single word without digit -> one letter
  ok &= check("1LIVE", "1");
  ok &= check("BR-KLASSIK", "BK");         // non-alphanumeric characters separate words
  ok &= check("(DAB+) Info", "DI");
  ok &= check("Ö3 Österreich", "ÖÖ");
  ok &= check("", "");
  ok &= check("  - ", "");

  // the color key is the first word in lower case
  ok &= (get_logo_color_key(QStringLiteral("Bayern 1")) == get_logo_color_key(QStringLiteral("BAYERN 3")));
  ok &= (get_logo_color_key(QStringLiteral("Bayern 1")) == QStringLiteral("bayern"));
  ok &= (get_logo_color_key(QStringLiteral("Bayern 1")) != get_logo_color_key(QStringLiteral("Antenne Bayern")));
  ok &= (get_logo_color_key(QStringLiteral(" - ")) == QStringLiteral(" - "));

  if (!ok)
  {
    return 1;
  }
  std::printf("logo_initials_test passed\n");
  return 0;
}
