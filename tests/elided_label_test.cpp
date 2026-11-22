#include "elided_label.h"

#include <QApplication>
#include <QFontMetrics>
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
}

int main(int argc, char* argv[])
{
  qputenv("QT_QPA_PLATFORM", "offscreen");
  QApplication app(argc, argv);
  bool ok = true;

  const QString shortName = QStringLiteral("Wendelstein");
  const QString longName = QStringLiteral("Caiazzo/Masseria San Giovanni-Contrada Santa Maria (RAI=Castel Campagnano)");

  ElidedLabel label;
  label.set_min_width_for_text(shortName);
  const i32 minWidth = label.minimumWidth();
  ok &= check("minimum width fits reference text", minWidth >= label.fontMetrics().horizontalAdvance(shortName));

  label.resize(minWidth, 20);
  label.show(); // resize events are only delivered immediately to a visible widget
  label.set_full_text(shortName);
  ok &= check("short text is shown unchanged", label.text() == shortName);

  label.set_full_text(longName);
  ok &= check("full text is kept", label.get_full_text() == longName);
  ok &= check("long text is elided", label.text() != longName && label.text().endsWith(QChar(0x2026)));
  ok &= check("elided text fits", label.fontMetrics().horizontalAdvance(label.text()) <= label.contentsRect().width());

  label.resize(label.fontMetrics().horizontalAdvance(longName) + 20, 20);
  ok &= check("long text is shown after enlarging", label.text() == longName);

  label.resize(minWidth, 20);
  ok &= check("long text is elided again after shrinking", label.text() != longName);

  label.set_full_text(QString());
  ok &= check("empty text", label.text().isEmpty());

  if (!ok)
  {
    return 1;
  }
  std::printf("elided_label_test passed\n");
  return 0;
}
