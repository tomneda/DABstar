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
#include "deep_scan_collector.h"
#include "mot_content_types.h"
#include <QCoreApplication>
#include <QVector>
#include <cmath>
#include <cstdio>

namespace
{
bool check(const char* const iName, const bool iOk)
{
  if (!iOk)
  {
    std::fprintf(stderr, "deep_scan_collector_test FAILED: %s\n", iName);
  }
  return iOk;
}

struct SObject
{
  QByteArray data;
  i32 contentType;
  QString label;
};

void send_slide(ServiceDataSink& ioSink, const QByteArray& iData)
{
  emit ioSink.signal_mot_object(iData, "slide", MOTCTImageJFIF, false);
}

bool test_services()
{
  bool ok = true;
  DeepScanCollector collector;
  QVector<SObject> objects;
  QObject::connect(&collector, &DeepScanCollector::signal_new_mot_object, [&objects](const QByteArray& iData, const i32 iContentType, const QString& iLabel)
  {
    objects.push_back({ iData, iContentType, iLabel });
  });

  ServiceDataSink& sinkA = collector.add_service(0xD210, "Radio A", 12);
  ServiceDataSink& sinkB = collector.add_service(0xD220, "Radio B");
  ok &= check("same sink for a known service", &collector.add_service(0xD210, "Radio A") == &sinkA);
  ok &= check("SPI X-PAD AppTy", sinkA.get_spi_xpad_app_type() == 12 && sinkB.get_spi_xpad_app_type() == -1);

  // the services are received interleaved, the slides are repeated
  send_slide(sinkA, "slide 1");
  send_slide(sinkB, "slide 2");
  send_slide(sinkA, "slide 1");
  send_slide(sinkA, "slide 3");
  send_slide(sinkB, "slide 1"); // the same slide in another service
  send_slide(sinkB, "");
  emit sinkB.signal_mot_object("text", "text", MOTCTTextHTML, false);

  ok &= check("number of new objects", objects.size() == 5);
  ok &= check("label of slide 1", objects.size() == 5 && objects[0].data == "slide 1" && objects[0].label == "Radio A");
  ok &= check("label of slide 2", objects.size() == 5 && objects[1].data == "slide 2" && objects[1].label == "Radio B");
  ok &= check("label of slide 1 in B", objects.size() == 5 && objects[3].data == "slide 1" && objects[3].label == "Radio B");
  ok &= check("content type of text", objects.size() == 5 && objects[4].contentType == MOTCTTextHTML);

  SDlPlusInfo dlPlus;
  emit sinkA.signal_dl_plus(dlPlus); // empty info
  ok &= check("no DL Plus with empty info", collector.get_result().numDlPlus == 0);
  dlPlus.title = "Title";
  emit sinkB.signal_dl_plus(dlPlus);
  emit sinkB.signal_dl_plus(SDlPlusInfo{});
  ok &= check("no DRC by default", collector.get_result().numDrc == 0);
  sinkA.set_drc_present();

  const DeepScanCollector::SResult result = collector.get_result();
  ok &= check("two services", result.services.size() == 2);
  ok &= check("slides of A", result.services.at(0xD210).numSlides == 2);
  ok &= check("slides of B (without text)", result.services.at(0xD220).numSlides == 2);
  ok &= check("different slides of all services", result.numSlides == 3);
  ok &= check("DL Plus only in B", result.numDlPlus == 1 && !result.services.at(0xD210).hasDlPlus && result.services.at(0xD220).hasDlPlus);
  ok &= check("DRC only in A", result.numDrc == 1 && result.services.at(0xD210).hasDrc && !result.services.at(0xD220).hasDrc);
  ok &= check("no audio error rate without frames", !result.audioErrorRate.has_value());

  sinkA.add_audio_frames(150, 0);
  sinkB.add_audio_frames(50, 5);
  ok &= check("audio error rate", std::abs(collector.get_result().audioErrorRate.value_or(-1.0) - 2.5) < 1e-9);

  return ok;
}

bool test_tii()
{
  bool ok = true;

  {
    const DeepScanCollector collector;
    ok &= check("no transmitter without TII", collector.get_result().numTransmitters == 0 && !collector.get_result().strongestTransmitter.has_value());
  }

  {
    DeepScanCollector collector;
    collector.add_tii({ { 5, 3, 1.0f, 0.0f, false } });
    ok &= check("single result is accepted", collector.get_result().numTransmitters == 1);
  }

  DeepScanCollector collector;
  collector.add_tii({ { 10, 1, 4.0f, 0.0f, false }, { 10, 2, 3.0f, 0.0f, false } });
  collector.add_tii({ { 10, 2, 5.0f, 0.0f, false }, { 10, 1, 1.0f, 0.0f, false }, { 0xFF, 2, 9.0f, 0.0f, false } });
  collector.add_tii({ { 33, 7, 50.0f, 0.0f, false } }); // only once -> wrong detection
  collector.add_tii({});
  const DeepScanCollector::SResult result = collector.get_result();
  ok &= check("number of transmitters", result.numTransmitters == 2);
  ok &= check("strongest transmitter", result.strongestTransmitter.has_value() && result.strongestTransmitter->mainId == 10 && result.strongestTransmitter->subId == 2);

  return ok;
}

bool test_start_time()
{
  const QDateTime utc = QDateTime::fromString("2026-01-01T00:00:10Z", Qt::ISODate);
  return check("start time", DeepScanCollector::calc_start_time(utc, 12'000) == QDateTime::fromString("2025-12-31T23:59:58Z", Qt::ISODate));
}
} // namespace

int main(int argc, char** argv)
{
  const QCoreApplication app(argc, argv);

  bool ok = test_services();
  ok &= test_tii();
  ok &= test_start_time();

  return ok ? 0 : 1;
}
