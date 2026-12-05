#include "marquee_label.h"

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

  const QString shortText = QStringLiteral("Queen");
  const QString longText = QStringLiteral("Queen – Bohemian Rhapsody (A Night at the Opera, 2011 Remaster)");

  MarqueeLabel label;
  const i32 width = label.fontMetrics().horizontalAdvance(shortText) + 20;
  label.resize(width, 20);
  label.show();

  label.set_text(shortText);
  ok &= check("text is kept", label.get_text() == shortText);
  ok &= check("short text does not scroll", !label.is_scrolling());
  ok &= check("minimum width does not depend on the text", label.minimumSizeHint().width() == 0);

  label.set_text(longText);
  ok &= check("long text scrolls", label.is_scrolling());
  ok &= check("starts at offset 0", label.get_offset() == 0.0f);

  label.step(1000); // still in the start pause
  ok &= check("offset 0 during start pause", label.get_offset() == 0.0f);

  label.step(2000); // end of the start pause
  label.step(1000);
  const f32 offset1 = label.get_offset();
  ok &= check("offset grows while scrolling", offset1 > 0.0f);

  const i32 maxOffset = label.fontMetrics().horizontalAdvance(longText) - label.contentsRect().width();
  for (i32 i = 0; i < 1000 && label.get_offset() < (f32)maxOffset; ++i)
  {
    label.step(30);
  }
  ok &= check("offset stops at the text end", label.get_offset() == (f32)maxOffset);

  label.step(1000); // end pause
  ok &= check("offset kept during end pause", label.get_offset() == (f32)maxOffset);

  for (i32 i = 0; i < 1000 && label.get_offset() > 0.0f; ++i)
  {
    label.step(30);
  }
  ok &= check("scrolls back to the start", label.get_offset() == 0.0f);

  label.set_text(longText);
  ok &= check("same text does not restart", label.get_offset() == 0.0f && label.is_scrolling());

  label.resize(label.fontMetrics().horizontalAdvance(longText) + 20, 20);
  ok &= check("no scrolling after enlarging", !label.is_scrolling());

  label.resize(width, 20);
  ok &= check("scrolling again after shrinking", label.is_scrolling());

  label.set_placeholder_text(QStringLiteral("–"));
  label.set_text(QString());
  ok &= check("placeholder does not scroll", !label.is_scrolling());
  label.repaint(); // paints the placeholder
  label.set_text(longText);
  ok &= check("text scrolls again after placeholder", label.is_scrolling());

  label.hide();
  ok &= check("no timer while hidden", !label.is_scrolling());

  label.show();
  ok &= check("timer again after showing", label.is_scrolling());

  return ok ? 0 : 1;
}
