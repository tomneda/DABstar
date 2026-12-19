/*
 * Copyright (c) 2026 by Thomas Neder (https://github.com/tomneda)
 *
 * DABstar is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2 of the License, or any later version.
 *
 * DABstar is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along with DABstar. If not, write to the Free Software
 * Foundation, Inc. 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */
#include "epg_manager.h"
#include "mot_content_types.h"

#include <QBuffer>
#include <QGuiApplication>
#include <QImage>
#include <cstdio>
#include <zlib.h>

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

QByteArray compress_gzip(const QByteArray& iData)
{
  z_stream stream{};
  deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 15 + 16, 8, Z_DEFAULT_STRATEGY); // +16: GZIP header
  QByteArray output(compressBound((uLong)iData.size()) + 32, '\0');
  stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(iData.constData()));
  stream.avail_in = (uInt)iData.size();
  stream.next_out = reinterpret_cast<Bytef*>(output.data());
  stream.avail_out = (uInt)output.size();
  deflate(&stream, Z_FINISH);
  output.resize((qsizetype)stream.total_out);
  deflateEnd(&stream);
  return output;
}

bool check_name(const char* const iName, const QString& iContentName, const u32 iSId, const u16 iWidth, const u16 iHeight)
{
  const EpgManager::SLogoName n = EpgManager::parse_logo_name(iContentName);
  return check(iName, n.SId == iSId && n.width == iWidth && n.height == iHeight);
}

SMotSpiObject make_logo(const QString& iName, const i32 iSize)
{
  QImage image(iSize, iSize, QImage::Format_ARGB32);
  image.fill(Qt::red);
  QByteArray data;
  QBuffer buffer(&data);
  buffer.open(QIODevice::WriteOnly);
  image.save(&buffer, "PNG");

  SMotSpiObject o;
  o.contentName = iName;
  o.body = data;
  o.contentType = MOTCTImagePNG;
  return o;
}
}

int main(int argc, char** argv)
{
  qputenv("QT_QPA_PLATFORM", "offscreen");
  QGuiApplication app(argc, argv); // QPixmap needs a GUI application
  bool ok = true;

  ok &= check_name("SId and size", "d210_Dlf_128x128.png", 0xD210, 128, 128);
  ok &= check_name("upper case SId", "15DC_sunshine_320x240.png", 0x15DC, 320, 240);
  ok &= check_name("SId with hash", "d3a5-42e3952cf0fda3eb54ce23b6.png", 0xD3A5, 0, 0);
  ok &= check_name("with path", "/logos/1057_80s80s_32x32.png", 0x1057, 32, 32);
  ok &= check_name("hash only", "96c017897d0a42e18e275d665fba90f4.png", 0, 0, 0);
  ok &= check_name("no SId", "siC23602.png", 0, 0, 0);
  ok &= check_name("short name", "pr2.png", 0, 0, 0);

  // without service information the logos are found by the SId in their names, the nearest size is taken
  EpgManager manager;
  ok &= check("no logo", manager.get_logo(0xD210, 64).isNull());
  manager.handle_spi_object(make_logo("d210_Dlf_32x32.png", 32));
  manager.handle_spi_object(make_logo("d210_Dlf_128x128.png", 128));
  manager.handle_spi_object(make_logo("d220_DlfKult_128x128.png", 128));
  ok &= check("logo by name", manager.get_logo(0xD210, 100).width() == 128);
  ok &= check("small logo by name", manager.get_logo(0xD210, 32).width() == 32);
  ok &= check("other SId", manager.get_logo(0xD230, 64).isNull());

  // all services with a received logo are given, also if they are not in the service list (e.g. of another ensemble)
  manager.set_service_list({ { .serviceLabel = "Dlf", .SId = 0xD210, .isAudioChannel = true, .hasSpiEpgData = false } });
  manager.handle_spi_object(make_logo("96c017897d0a42e18e275d665fba90f4.png", 32)); // no SId in the name
  ok &= check("logo services", manager.get_logo_services() == std::map<u32, u8>{ { 0xD210, 0 }, { 0xD220, 0 } });
  ok &= check("logo of a service of another ensemble", manager.get_logo(0xD220, 64).width() == 128);
  ok &= check("no logo services without logos", EpgManager().get_logo_services().empty());

  // GZIP compressed SPI objects (ETSI TS 102 371, 6.4.4)
  {
    QByteArray data;
    for (i32 i = 0; i < 5000; ++i)
    {
      data.append(QByteArray::number(i)); // larger than the internal buffer of the decompression
    }
    const QByteArray compressed = compress_gzip(data);
    const std::optional<QByteArray> decompressed = EpgManager::decompress_gzip(compressed);
    ok &= check("gzip round trip", decompressed.has_value() && *decompressed == data && compressed.size() < data.size());
    ok &= check("gzip truncated", !EpgManager::decompress_gzip(compressed.left(compressed.size() / 2)).has_value());
    ok &= check("gzip garbage", !EpgManager::decompress_gzip(QByteArray("no gzip data")).has_value());
    ok &= check("gzip empty", !EpgManager::decompress_gzip(QByteArray()).has_value());
  }

  // the audio services of the service list are selectable also without programmes, the data services not
  {
    EpgManager services;
    services.set_service_list({ { .serviceLabel = "Zulu ", .SId = 0xD210, .isAudioChannel = true, .hasSpiEpgData = false },
                                { .serviceLabel = "EPG", .SId = 0xE210, .isAudioChannel = false, .hasSpiEpgData = true },
                                { .serviceLabel = "alpha", .SId = 0xD220, .isAudioChannel = true, .hasSpiEpgData = false } });
    ok &= check("no services with programmes", services.get_service_ids().empty());
    ok &= check("selectable audio services sorted by label", services.get_selectable_service_ids() == std::vector<u32>{ 0xD220, 0xD210 });
    ok &= check("no programmes", !services.has_programmes(0xD210) && !services.has_programmes(0xD210, EpgManager::EData::Outdated));
    services.clear();
    ok &= check("no selectable services after clear", services.get_selectable_service_ids().empty());
  }

  if (ok)
  {
    std::printf("all EpgManager tests passed\n");
  }
  return ok ? 0 : 1;
}
