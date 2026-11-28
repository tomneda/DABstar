#include "mot_file_type.h"
#include "mot_content_types.h"

#include <QBuffer>
#include <QGuiApplication>
#include <QImage>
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

QByteArray make_image(const char* const iFormat)
{
  QImage img(8, 8, QImage::Format_RGB32);
  img.fill(Qt::red);
  QByteArray data;
  QBuffer buffer(&data);
  buffer.open(QIODevice::WriteOnly);
  img.save(&buffer, iFormat);
  return data;
}
}

int main(int argc, char** argv)
{
  QGuiApplication app(argc, argv);
  bool ok = true;

  // a 1x1 pixel GIF (Qt can read but not write GIF)
  const QByteArray gif = QByteArray::fromHex("47494638396101000100800000ffffff00000021f90401000000002c00000000010001000002024401003b");

  // pictures sent with a wrong content type are detected by their content
  ok &= check("png as transport", get_mot_file_extension(make_image("PNG"), MOTCTTransportHeaderUpdate) == "png");
  ok &= check("jpeg as text", get_mot_file_extension(make_image("JPEG"), MOTCTTextASCII) == "jpg");
  ok &= check("bmp", get_mot_file_extension(make_image("BMP"), MOTCTGeneralDataObjectTransfer) == "bmp");
  ok &= check("gif", get_mot_file_extension(gif, MOTCTTextLatin1) == "gif");

  // no picture: the content type is used
  const QByteArray text("Hello DAB");
  ok &= check("ascii text", get_mot_file_extension(text, MOTCTTextASCII) == "txt");
  ok &= check("latin1 text", get_mot_file_extension(text, MOTCTTextLatin1) == "txt");
  ok &= check("html", get_mot_file_extension("<html></html>", MOTCTTextHTML) == "html");
  ok &= check("pdf", get_mot_file_extension("%PDF-1.4", MOTCTTextPDF) == "pdf");
  ok &= check("unknown transport", get_mot_file_extension(text, MOTCTTransportHeaderUpdate).isEmpty());
  ok &= check("empty data", get_mot_file_extension(QByteArray(), MOTCTTransportHeaderOnly).isEmpty());

  if (!ok)
  {
    return 1;
  }
  std::printf("mot_file_type_test passed\n");
  return 0;
}
