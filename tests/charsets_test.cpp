#include "charsets.h"

#include <cstdio>

namespace
{
bool check(const char* const iName, const QString& iActual, const QString& iExpected)
{
  if (iActual == iExpected)
  {
    return true;
  }
  std::fprintf(stderr, "%s: got '%s', expected '%s'\n", iName, qPrintable(iActual), qPrintable(iExpected));
  return false;
}

QString from_hex(const char* const iHex, const ECharacterSet iCharset)
{
  return to_QString_using_charset(QByteArray::fromHex(iHex), iCharset);
}
}

int main()
{
  bool ok = true;

  const QString umlauts = QString::fromUtf8("äöüÄÖÜß");
  ok &= check("EBU Latin", from_hex("91 97 99 d1 d7 d9 8d", ECharacterSet::EbuLatin), umlauts);
  ok &= check("EBU Latin null-terminated", to_QString_using_charset("S\x99" "d", ECharacterSet::EbuLatin), QString::fromUtf8("Süd"));
  ok &= check("UTF-8", from_hex("c3a4 c3b6 c3bc c384 c396 c39c c39f", ECharacterSet::UnicodeUtf8), umlauts);

  constexpr ECharacterSet cUcs2 = ECharacterSet::UnicodeUcs2;
  ok &= check("UCS-2", from_hex("00e4 00f6 00fc 00c4 00d6 00dc 00df", cUcs2), umlauts);
  ok &= check("UCS-2 above U+00FF", from_hex("0141 03a9 20ac", cUcs2), QString::fromUtf8("ŁΩ€"));
  ok &= check("UCS-2 filled with zeros", from_hex("0053 00fc 0064 0000 0000 0000 0000 0000", cUcs2), QString::fromUtf8("Süd"));
  ok &= check("UCS-2 with BOM", from_hex("feff 00fc", cUcs2), QString::fromUtf8("ü"));
  ok &= check("UCS-2 odd size", from_hex("00fc 00", cUcs2), QString::fromUtf8("ü"));
  ok &= check("UCS-2 empty", from_hex("", cUcs2), QString());

  // the size is given in bytes, nothing behind may be read
  const QByteArray label = QByteArray::fromHex("0052 0061 0064 0069 006f 0020 00dc 0031 0058 0058");
  ok &= check("UCS-2 full label", to_QString_using_charset(label.constData(), cUcs2, 16), QString::fromUtf8("Radio Ü1"));

  return ok ? 0 : 1;
}
