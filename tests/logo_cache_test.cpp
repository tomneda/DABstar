#include "logo_cache.h"

#include <QGuiApplication>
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

QImage make_logo(const QColor& iColor, const i32 iWidth, const i32 iHeight)
{
  QImage img(iWidth, iHeight, QImage::Format_ARGB32);
  img.fill(iColor);
  return img;
}
}

int main(int argc, char** argv)
{
  QGuiApplication app(argc, argv);
  QTemporaryDir tmpDir;
  bool ok = check("temporary directory", tmpDir.isValid());

  const QString dir = tmpDir.filePath("logos");
  const QImage red = make_logo(QColor(200, 30, 30, 160), 128, 128); // semi transparent to check the lossless PNG round trip
  const QImage wide = make_logo(Qt::blue, 112, 32);

  ok &= check("file name", LogoCache::file_name(0xE0, 0xD210) == "e0_d210.png");

  {
    LogoCache cache(dir);
    ok &= check("unknown logo is null", cache.get(0xE0, 0xD210).isNull());
    ok &= check("store new logo", cache.store(0xE0, 0xD210, red));
    ok &= check("store unchanged logo", !cache.store(0xE0, 0xD210, red));
    ok &= check("stored logo is square", cache.get(0xE0, 0xD210).size() == QSize(LogoCache::cLogoSize, LogoCache::cLogoSize));
    ok &= check("store wide logo", cache.store(0xE0, 0xD220, wide));
    ok &= check("null logo is not stored", !cache.store(0xE0, 0xD230, QImage()));
  }

  {
    const QImage same = make_logo(QColor(10, 20, 30, 200), LogoCache::cLogoSize, LogoCache::cLogoSize);
    ok &= check("logo of the right size is unchanged", LogoCache::to_square(same) == same);
  }

  {
    LogoCache cache(dir); // like after a restart
    ok &= check("logo known after restart", !cache.get(0xE0, 0xD210).isNull());
    ok &= check("unchanged after restart", !cache.store(0xE0, 0xD210, red));
    ok &= check("other ECC is another logo", cache.get(0xE1, 0xD210).isNull());
    ok &= check("changed logo is stored", cache.store(0xE0, 0xD210, make_logo(Qt::green, 128, 128)));
  }

  if (!ok)
  {
    return 1;
  }
  std::printf("logo_cache_test passed\n");
  return 0;
}
