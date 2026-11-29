#include "slide_store.h"

#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <cstdio>
#include <filesystem>
#include <system_error>
#include <vector>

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

  // crosscheck of the flat folder: two slides without flat entry are found and linked
  const SlideStore::SPaths paths2 = SlideStore::get_paths(slsPath, "DR-Deutschland", "DLF", "DR-Deutschland_DLF_4567ef01.png");
  const SlideStore::SPaths paths3 = SlideStore::get_paths(slsPath, "SWR-BW-S", "SWR1", "SWR-BW-S_SWR1_89abcdef.jpg");
  ok &= check("store slide 2", SlideStore::store(paths2, data, false) == SlideStore::EResult::Written);
  ok &= check("store slide 3", SlideStore::store(paths3, data, false) == SlideStore::EResult::Written);

  const std::vector<SlideStore::SPaths> missing = SlideStore::find_missing_flat_links(slsPath);
  ok &= check("two missing flat entries", missing.size() == 2);
  for (const SlideStore::SPaths& m : missing)
  {
    ok &= check("missing entry is slide 2 or 3", (m.byEnsembleService == paths2.byEnsembleService && m.flatHardlinked == paths2.flatHardlinked) ||
                                                 (m.byEnsembleService == paths3.byEnsembleService && m.flatHardlinked == paths3.flatHardlinked));
  }

  ok &= check("two flat entries exist", SlideStore::create_flat_links(missing) == 2);
  ok &= check("slide 2 flat is hard link", is_same_file(paths2.byEnsembleService, paths2.flatHardlinked));
  ok &= check("slide 3 flat is hard link", is_same_file(paths3.byEnsembleService, paths3.flatHardlinked));
  ok &= check("no more missing flat entries", SlideStore::find_missing_flat_links(slsPath).empty());
  ok &= check("already existing entries are counted", SlideStore::create_flat_links(missing) == 2);

  // an entry created meanwhile by someone else (e.g. a newly received slide) is counted as well
  QFile::remove(paths3.flatHardlinked);
  const std::vector<SlideStore::SPaths> missing3 = SlideStore::find_missing_flat_links(slsPath);
  ok &= check("one missing flat entry", missing3.size() == 1);
  ok &= check("entry created meanwhile", SlideStore::store(paths3, data, true) == SlideStore::EResult::AlreadyStored);
  ok &= check("entry created meanwhile is counted", SlideStore::create_flat_links(missing3) == 1);

  // the same file name in two service folders gives one flat entry, both are counted
  const SlideStore::SPaths pathsDup = SlideStore::get_paths(slsPath, "DR-Deutschland", "DLF-Copy", "DR-Deutschland_DLF_4567ef01.png");
  ok &= check("store duplicate name", SlideStore::store(pathsDup, data, false) == SlideStore::EResult::Written);
  QFile::remove(paths2.flatHardlinked);
  const std::vector<SlideStore::SPaths> missingDup = SlideStore::find_missing_flat_links(slsPath);
  ok &= check("duplicate name found twice", missingDup.size() == 2);
  ok &= check("duplicate name counted twice", SlideStore::create_flat_links(missingDup) == 2);

  // no SLS folder at all gives no missing entries
  ok &= check("no SLS folder", SlideStore::find_missing_flat_links(tempDir.path() + "/none/").empty());

  if (!ok)
  {
    return 1;
  }
  std::printf("slide_store_test passed\n");
  return 0;
}
