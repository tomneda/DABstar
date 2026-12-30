/*
 * Test of the version comparison for the update check (AppVersion).
 *
 * A beta uses a patch number from 90 on, so it is newer than the former release and older than the final one.
 */
#include "appversion.h"

#include <cstdio>
#include <cstdlib>

namespace
{
bool check(const bool iOk, const char * const iText)
{
  std::printf("%s: %s\n", iOk ? "OK  " : "FAIL", iText);
  return iOk;
}
}

int main()
{
  bool ok = true;

  ok &= check(AppVersion("7.3.90") > AppVersion("V7.3.0"), "a beta is newer than the former release");
  ok &= check(AppVersion("V7.4.0") > AppVersion("7.3.90"), "the final release is newer than its beta");
  ok &= check(AppVersion("7.3.91") > AppVersion("7.3.90"), "the next beta is newer");
  ok &= check(AppVersion("V8.0.0") > AppVersion("7.99.99"), "the next major version is newer");
  ok &= check(AppVersion("7.3.90") < AppVersion("8.0.0"), "the former major version is older");
  ok &= check(AppVersion("V4.0.0") != AppVersion("8.0.0"), "different major versions are not equal");
  ok &= check(AppVersion("V7.3.0") == AppVersion("7.3.0"), "the prefix does not matter");
  ok &= check(!AppVersion("abc").isValid(), "a text without version is invalid");

  ok &= check(AppVersion("7.3.90").toDisplayString() == "V7.3.90 beta", "a beta is shown as beta");
  ok &= check(AppVersion("7.4.0").toDisplayString() == "V7.4.0", "a release is not shown as beta");

  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
