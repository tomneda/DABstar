#include "path_elider.h"

#include <QFont>
#include <QFontMetrics>
#include <QGuiApplication>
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

const QString cEllipsis(QChar(0x2026));

// width so that exactly iText fits
i32 width_of(const QFontMetrics& iFm, const QString& iText)
{
  return iFm.horizontalAdvance(iText);
}

bool check_elided(const char* const iName, const QFontMetrics& iFm, const QString& iPath, const QString& iExpected)
{
  const QString result = elide_path(iPath, iFm, width_of(iFm, iExpected));
  if (result == iExpected)
  {
    return true;
  }
  std::fprintf(stderr, "%s failed: got '%s', expected '%s'\n", iName, qPrintable(result), qPrintable(iExpected));
  return false;
}
}

int main(int argc, char* argv[])
{
  qputenv("QT_QPA_PLATFORM", "offscreen");
  QGuiApplication app(argc, argv);
  bool ok = true;

  // home path shortening
  ok &= check("home prefix", shorten_home_path(QStringLiteral("/home/tom/dab/a.raw"), QStringLiteral("/home/tom")) == QStringLiteral("~/dab/a.raw"));
  ok &= check("home with trailing slash", shorten_home_path(QStringLiteral("/home/tom/a.raw"), QStringLiteral("/home/tom/")) == QStringLiteral("~/a.raw"));
  ok &= check("home itself", shorten_home_path(QStringLiteral("/home/tom"), QStringLiteral("/home/tom")) == QStringLiteral("~"));
  ok &= check("home no partial match", shorten_home_path(QStringLiteral("/home/tommy/a.raw"), QStringLiteral("/home/tom")) == QStringLiteral("/home/tommy/a.raw"));
  ok &= check("home outside", shorten_home_path(QStringLiteral("/mnt/a.raw"), QStringLiteral("/home/tom")) == QStringLiteral("/mnt/a.raw"));
  ok &= check("home root ignored", shorten_home_path(QStringLiteral("/mnt/a.raw"), QStringLiteral("/")) == QStringLiteral("/mnt/a.raw"));
  ok &= check("home empty ignored", shorten_home_path(QStringLiteral("/mnt/a.raw"), QString()) == QStringLiteral("/mnt/a.raw"));

  const QFontMetrics fm(QFont(QStringLiteral("Sans"), 10));

  // nothing to do if it fits
  const QString unixPath = QStringLiteral("/mnt/data/dab/recordings/2025/munich/file.raw");
  ok &= check("fitting path unchanged", elide_path(unixPath, fm, width_of(fm, unixPath)) == unixPath);

  // Unix paths: the root is kept and folders after it are replaced one by one
  ok &= check_elided("unix 1", fm, unixPath, "/" + cEllipsis + "/dab/recordings/2025/munich/file.raw");
  ok &= check_elided("unix 2", fm, unixPath, "/" + cEllipsis + "/2025/munich/file.raw");
  ok &= check_elided("unix last", fm, unixPath, "/" + cEllipsis + "/file.raw");
  ok &= check_elided("home", fm, QStringLiteral("~/dab/recordings/2025/file.raw"), "~/" + cEllipsis + "/2025/file.raw");
  ok &= check_elided("relative", fm, QStringLiteral("dab/recordings/2025/file.raw"), "dab/" + cEllipsis + "/file.raw");
  ok &= check_elided("trailing separator", fm, QStringLiteral("/mnt/data/dab/recordings/"), "/" + cEllipsis + "/recordings");

  // Windows paths (detected by the backslash, independent of the platform)
  const QString winPath = QStringLiteral("C:\\Users\\tom\\Music\\DAB\\2025\\Munich\\file.raw");
  ok &= check_elided("windows 1", fm, winPath, "C:\\" + cEllipsis + "\\2025\\Munich\\file.raw");
  ok &= check_elided("windows last", fm, winPath, "C:\\" + cEllipsis + "\\file.raw");
  const QString uncPath = QStringLiteral("\\\\server\\share\\dab\\2025\\Munich\\file.raw");
  ok &= check_elided("unc", fm, uncPath, "\\\\server\\share\\" + cEllipsis + "\\Munich\\file.raw");
  ok &= check_elided("unc last", fm, uncPath, "\\\\server\\share\\" + cEllipsis + "\\file.raw");

  // fallback: elided in the middle within the given width
  const QString tooNarrow = elide_path(winPath, fm, width_of(fm, QStringLiteral("C:\\…\\fi")));
  ok &= check("fallback fits", width_of(fm, tooNarrow) <= width_of(fm, QStringLiteral("C:\\…\\fi")));
  ok &= check("fallback elided", tooNarrow.contains(cEllipsis));
  const QString noFolder = elide_path(QStringLiteral("C:\\a_very_long_file_name_without_folder.raw"), fm, 60);
  ok &= check("no folder fits", width_of(fm, noFolder) <= 60 && noFolder.contains(cEllipsis));
  ok &= check("zero width", width_of(fm, elide_path(winPath, fm, 0)) == 0);
  ok &= check("negative width", width_of(fm, elide_path(winPath, fm, -5)) == 0);

  if (!ok)
  {
    return 1;
  }
  std::printf("path_elider_test passed\n");
  return 0;
}
