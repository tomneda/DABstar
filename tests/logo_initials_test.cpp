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
  ok &= check("  SWR3  ", "S");            // single word -> one letter
  ok &= check("BR-KLASSIK", "BK");         // non-alphanumeric characters separate words
  ok &= check("(DAB+) Info", "DI");
  ok &= check("Ö3 Österreich", "ÖÖ");
  ok &= check("", "");
  ok &= check("  - ", "");

  if (!ok)
  {
    return 1;
  }
  std::printf("logo_initials_test passed\n");
  return 0;
}
