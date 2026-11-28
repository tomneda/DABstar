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
  ok &= check("path by ensemble", paths.byEnsemble == slsPath + "by_ensemble/DR-Deutschland/" + fileName);
  ok &= check("path flat", paths.flat == slsPath + "flat/" + fileName);

  const QByteArray data("slide data");

  // first store writes the file and creates the two other views
  ok &= check("first store written", SlideStore::store(paths, data) == SlideStore::EResult::Written);
  ok &= check("content by ensemble/service", read_file(paths.byEnsembleService) == data);
  ok &= check("content by ensemble", read_file(paths.byEnsemble) == data);
  ok &= check("content flat", read_file(paths.flat) == data);

  // on file systems with hard link support (the temp folder normally) all views are the same file
  ok &= check("by ensemble is hard link", is_same_file(paths.byEnsembleService, paths.byEnsemble));
  ok &= check("flat is hard link", is_same_file(paths.byEnsembleService, paths.flat));

  // second store does not write again
  ok &= check("second store already stored", SlideStore::store(paths, data) == SlideStore::EResult::AlreadyStored);

  // a missing view is created again
  QFile::remove(paths.flat);
  ok &= check("store with missing view already stored", SlideStore::store(paths, data) == SlideStore::EResult::AlreadyStored);
  ok &= check("missing view recreated", read_file(paths.flat) == data);

  // a missing slide file is written again, existing views are kept
  QFile::remove(paths.byEnsembleService);
  ok &= check("store with missing file written", SlideStore::store(paths, data) == SlideStore::EResult::Written);
  ok &= check("missing file rewritten", read_file(paths.byEnsembleService) == data);
  ok &= check("view kept", read_file(paths.byEnsemble) == data);

  if (!ok)
  {
    return 1;
  }
  std::printf("slide_store_test passed\n");
  return 0;
}
