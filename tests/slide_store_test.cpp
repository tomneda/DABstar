#include "slide_store.h"

#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <cstdio>
#include <filesystem>
#include <system_error>

namespace
{
bool check(const char* const iName, const bool iCondition)
{
  if (!iCondition)
  {
    std::fprintf(stderr, "failed: %s\n", iName);
  }
  return iCondition;
}

QByteArray read_file(const QString& iPath)
{
  QFile file(iPath);
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

bool is_same_file(const QString& iPath1, const QString& iPath2)
{
  std::error_code ec;
  return std::filesystem::equivalent(QFileInfo(iPath1).filesystemAbsoluteFilePath(), QFileInfo(iPath2).filesystemAbsoluteFilePath(), ec) && !ec;
}
}

int main()
{
  bool ok = true;

  QTemporaryDir tempDir;
  if (!check("temporary directory", tempDir.isValid()))
  {
    return 1;
  }

  const QString slsPath = tempDir.path() + "/SLS/";
  const QString fileName = "DR-Deutschland_SWR3_0123abcd.jpg";
  const SlideStore::SPaths paths = SlideStore::get_paths(slsPath, "DR-Deutschland", "SWR3", fileName);

  ok &= check("path by ensemble/service", paths.byEnsembleService == slsPath + "by_ensemble_service/DR-Deutschland/SWR3/" + fileName);
  ok &= check("path flat hardlinked", paths.flatHardlinked == slsPath + "flat_hardlinked/" + fileName);

  const QByteArray data("slide data");

  // store without flat link writes only the file itself
  ok &= check("store without link written", SlideStore::store(paths, data, false) == SlideStore::EResult::Written);
  ok &= check("content by ensemble/service", read_file(paths.byEnsembleService) == data);
  ok &= check("no flat link", !QFile::exists(paths.flatHardlinked));
  ok &= check("no by_ensemble folder", !QFileInfo::exists(slsPath + "by_ensemble"));

  // store with flat link does not write again but creates the link
  ok &= check("store with link already stored", SlideStore::store(paths, data, true) == SlideStore::EResult::AlreadyStored);
  ok &= check("content flat hardlinked", read_file(paths.flatHardlinked) == data);

  // on file systems with hard link support (the temp folder normally) both entries are the same file
  ok &= check("flat is hard link", is_same_file(paths.byEnsembleService, paths.flatHardlinked));

  // a missing link is created again
  QFile::remove(paths.flatHardlinked);
  ok &= check("store with missing link already stored", SlideStore::store(paths, data, true) == SlideStore::EResult::AlreadyStored);
  ok &= check("missing link recreated", read_file(paths.flatHardlinked) == data);

  // a missing slide file is written again, the existing link is kept
  QFile::remove(paths.byEnsembleService);
  ok &= check("store with missing file written", SlideStore::store(paths, data, true) == SlideStore::EResult::Written);
  ok &= check("missing file rewritten", read_file(paths.byEnsembleService) == data);
  ok &= check("link kept", read_file(paths.flatHardlinked) == data);

  if (!ok)
  {
    return 1;
  }
  std::printf("slide_store_test passed\n");
  return 0;
}
