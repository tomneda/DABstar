#include "epg_cache.h"
#include "mot_content_types.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <cstdio>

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

SMotSpiObject make_object(const QString& iName, const QByteArray& iBody, const i32 iContentType)
{
  SMotSpiObject o;
  o.contentName = iName;
  o.body = iBody;
  o.contentType = iContentType;
  o.scopeId = QByteArray::fromHex("e0d210");
  o.scopeStart = QByteArray::fromHex("01020304");
  o.profileSubset = QByteArray::fromHex("01");
  return o;
}

bool equal(const SMotSpiObject& iA, const SMotSpiObject& iB)
{
  return iA.body == iB.body && iA.contentName == iB.contentName && iA.contentType == iB.contentType && iA.scopeId == iB.scopeId
      && iA.scopeStart == iB.scopeStart && iA.scopeEnd == iB.scopeEnd && iA.profileSubset == iB.profileSubset
      && iA.isCompressed == iB.isCompressed && iA.isEncrypted == iB.isEncrypted;
}

const SMotSpiObject* find(const std::vector<SMotSpiObject>& iObjects, const QString& iName)
{
  for (const auto& o : iObjects)
  {
    if (o.contentName == iName)
    {
      return &o;
    }
  }
  return nullptr;
}
}

int main(int argc, char** argv)
{
  QCoreApplication app(argc, argv);
  QTemporaryDir tmpDir;
  bool ok = check("temporary directory", tmpDir.isValid());

  const QString dir = tmpDir.filePath("epg_cache");
  const QDateTime now = QDateTime::currentDateTimeUtc();
  const SMotSpiObject si = make_object("SI", QByteArray("\x03\x10service-info", 14), MOTCTApplication + 0x00);
  const SMotSpiObject pi = make_object("w20261128d1234_PI", QByteArray("\x02\x10programmes", 12), MOTCTApplication + 0x02);
  const SMotSpiObject logo = make_object("/logos/abc 32x32.png", QByteArray("\x89PNG-data", 9), MOTCTImagePNG);

  ok &= check("dir name", EpgCache::ensemble_dir_name(0xE0, 0x10B1) == "e0_10b1");
  ok &= check("serialize round trip", EpgCache::deserialize(EpgCache::serialize(pi)).has_value()
                                        && equal(*EpgCache::deserialize(EpgCache::serialize(pi)), pi));
  ok &= check("truncated data invalid", !EpgCache::deserialize(EpgCache::serialize(pi).chopped(1)).has_value());
  ok &= check("garbage invalid", !EpgCache::deserialize(QByteArray("garbage")).has_value());

  {
    SMotSpiObject other = si;
    other.scopeId = QByteArray::fromHex("e1d210");
    ok &= check("scope separates file names", EpgCache::object_file_name(si) != EpgCache::object_file_name(other));
  }

  {
    SMotSpiObject encrypted = pi;
    encrypted.isEncrypted = true;
    ok &= check("encrypted not cacheable", !EpgCache::is_cacheable(encrypted));
    ok &= check("audio not cacheable", !EpgCache::is_cacheable(make_object("x", "y", MOTCTAudioMPEG1Layer2)));
    ok &= check("no name not cacheable", !EpgCache::is_cacheable(make_object("", "y", MOTCTApplication + 0x02)));
  }

  {
    EpgCache cache(dir);
    ok &= check("store without ensemble", !cache.store(pi, now));
    ok &= check("empty ensemble", cache.open_ensemble(0xE0, 0x10B1, now).empty());
    ok &= check("is open", cache.is_open_for(0xE0, 0x10B1) && !cache.is_open_for(0xE1, 0x10B1));
    ok &= check("store SI", cache.store(si, now));
    ok &= check("store PI", cache.store(pi, now));
    ok &= check("store logo", cache.store(logo, now));
    ok &= check("store unchanged", !cache.store(pi, now));

    SMotSpiObject changed = pi;
    changed.body.append("more");
    ok &= check("store changed", cache.store(changed, now));
    ok &= check("store original again", cache.store(pi, now));

    cache.close_ensemble();
    ok &= check("closed", !cache.is_open() && !cache.store(pi, now));

    ok &= check("other ensemble empty", cache.open_ensemble(0xE0, 0x10B2, now).empty());
  }

  {
    EpgCache cache(dir); // like after a restart
    const std::vector<SMotSpiObject> objects = cache.open_ensemble(0xE0, 0x10B1, now);
    ok &= check("three objects after restart", objects.size() == 3);
    ok &= check("SI after restart", find(objects, "SI") != nullptr && equal(*find(objects, "SI"), si));
    ok &= check("PI after restart", find(objects, pi.contentName) != nullptr && equal(*find(objects, pi.contentName), pi));
    ok &= check("logo after restart", find(objects, logo.contentName) != nullptr && equal(*find(objects, logo.contentName), logo));
    ok &= check("unchanged after restart", !cache.store(si, now));

    // keep the SI from expiring by receiving it again later
    ok &= check("refresh unchanged SI", !cache.store(si, now.addDays(10)));
  }

  {
    EpgCache cache(dir);
    const std::vector<SMotSpiObject> objects = cache.open_ensemble(0xE0, 0x10B1, now.addDays(EpgCache::cMaxAgeDays + 2));
    ok &= check("only refreshed object left", objects.size() == 1 && objects.front().contentName == "SI");
  }

  {
    const QString ensDir = QDir(dir).filePath(EpgCache::ensemble_dir_name(0xE0, 0x10B1));
    QFile file(QDir(ensDir).filePath(EpgCache::object_file_name(si)));
    ok &= check("corrupt file", file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write("corrupt") == 7);
    file.close();

    EpgCache cache(dir);
    ok &= check("corrupt file ignored", cache.open_ensemble(0xE0, 0x10B1, now).empty());
    ok &= check("corrupt file deleted", !file.exists());
    cache.close_ensemble();
    cache.remove_expired(now);
    ok &= check("empty dir removed", !QDir(ensDir).exists());
  }

  if (!ok)
  {
    return 1;
  }
  std::printf("epg_cache_test passed\n");
  return 0;
}
