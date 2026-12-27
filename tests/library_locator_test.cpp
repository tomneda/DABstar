#include "library_locator.h"
#include "qt_compat.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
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

bool create_file(const QString& iPath)
{
  QFile file(iPath);
  return file.open(QIODevice::WriteOnly);
}
} // namespace

int main()
{
  QTemporaryDir tmpDir1;
  QTemporaryDir tmpDir2;

  if (!tmpDir1.isValid() || !tmpDir2.isValid())
  {
    std::fprintf(stderr, "could not create temporary folders\n");
    return 1;
  }

  const QString dir1 = tmpDir1.path();
  const QString dir2 = tmpDir2.path();
  const QStringList dirs{ dir1, dir2 };
  const QStringList suffixes{ QSL(".dylib"), QSL(".so") };

  if (!create_file(dir2 + QSL("/librtlsdr.dylib")) ||
      !create_file(dir1 + QSL("/libsdrplay_api.so")) ||
      !create_file(dir1 + QSL("/libhackrf.so")) ||
      !create_file(dir2 + QSL("/libhackrf.dylib")) ||
      !QDir(dir1).mkdir(QSL("libairspy.dylib")))
  {
    std::fprintf(stderr, "could not create test files\n");
    return 1;
  }

  bool ok = true;

  // found in the second folder
  ok &= check("found in later folder", locate_library_in_dirs(QSL("librtlsdr"), dirs, suffixes) == dir2 + QSL("/librtlsdr.dylib"));

  // "lib" prefix is added if missing, second suffix is used
  ok &= check("lib prefix added", locate_library_in_dirs(QSL("sdrplay_api"), dirs, suffixes) == dir1 + QSL("/libsdrplay_api.so"));

  // the folder order has priority over the suffix order
  ok &= check("folder order first", locate_library_in_dirs(QSL("libhackrf"), dirs, suffixes) == dir1 + QSL("/libhackrf.so"));

  // a folder with the library name is not taken
  ok &= check("folder ignored", locate_library_in_dirs(QSL("libairspy"), dirs, suffixes) == QSL("libairspy"));

  // not found returns the name unchanged
  ok &= check("not found", locate_library_in_dirs(QSL("libiio"), dirs, suffixes) == QSL("libiio"));
  ok &= check("no folders", locate_library_in_dirs(QSL("librtlsdr"), {}, suffixes) == QSL("librtlsdr"));

  // Windows installation folder of the SDRplay API: no "lib" prefix, missing folders are skipped
  ok &= check("windows dll", QDir(dir1).mkpath(QSL("SDRplay/API/x64")) &&
                             create_file(dir1 + QSL("/SDRplay/API/x64/sdrplay_api.dll")) &&
                             locate_library_in_dirs(QSL("sdrplay_api"), { dir1 + QSL("/missing/x64"), dir1 + QSL("/SDRplay/API/x64") }, { QSL(".dll") }) ==
                             dir1 + QSL("/SDRplay/API/x64/sdrplay_api.dll"));

#if !defined(Q_OS_MACOS) && !defined(Q_OS_WIN)
  ok &= check("sdrplay passthrough", locate_sdrplay_library() == QSL("sdrplay_api"));
#endif

#ifndef Q_OS_MACOS
  // on other platforms than macOS the name is passed through unchanged
  ok &= check("passthrough", locate_library(QSL("librtlsdr")) == QSL("librtlsdr"));
#endif

  return ok ? 0 : 1;
}
