#include "epg_xmltv.h"
#include "qt_compat.h"

#include <QTimeZone>
#include <QXmlStreamReader>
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

Spi::SProgramme make_programme(const QString& iName, const QDateTime& iStartUtc, const i32 iDurationSec)
{
  Spi::SProgramme p;
  p.names.mediumName = iName;
  p.startTime = iStartUtc;
  p.durationSec = iDurationSec;
  p.ltoMinutes = 60;
  return p;
}
}

int main()
{
  bool ok = true;
  const QDateTime start(QDate(2026, 11, 17), QTime(23, 0, 0), utc_time_zone());

  ok &= check("channel id", EpgXmltv::channel_id(0xE0, 0xD210) == "d210.e0.dab");
  ok &= check("channel id without ECC", EpgXmltv::channel_id(0, 0xD210) == "d210.dab");
  ok &= check("time positive offset", EpgXmltv::format_time(start, 60) == "20261118000000 +0100");
  ok &= check("time negative offset", EpgXmltv::format_time(start, -210) == "20261117193000 -0330");
  ok &= check("time UTC", EpgXmltv::format_time(start, 0) == "20261117230000 +0000");

  EpgXmltv::SChannel ch;
  ch.id = EpgXmltv::channel_id(0xE0, 0xD210);
  ch.displayNames = { "Dlf", "Deutschlandfunk" };

  Spi::SProgramme news = make_programme("Nachrichten & Wetter <kurz>", start, 300);
  news.shortDescription = "short";
  news.longDescription = QString::fromUtf8("Überblick – 5 € ✓");
  ch.programmes.push_back(news);

  Spi::SProgramme noDuration = make_programme("Open end", start.addSecs(300), -1);
  ch.programmes.push_back(noDuration);

  ch.programmes.push_back(make_programme("No time", QDateTime(), 300)); // dropped
  ch.programmes.push_back(make_programme("", start.addSecs(600), 300)); // dropped

  const QByteArray data = EpgXmltv::create({ ch }, "DR Deutschland");

  // parse the result again and collect the content
  QXmlStreamReader xml(data);
  i32 numChannels = 0;
  i32 numProgrammes = 0;
  i32 numDisplayNames = 0;
  bool channelBeforeProgramme = true;
  bool hasDoctype = false;
  QString firstStart;
  QString firstStop;
  QString firstTitle;
  QString firstDesc;
  QString secondStop = "unset";
  QString sourceInfo;

  while (!xml.atEnd())
  {
    xml.readNext();

    if (xml.isDTD())
    {
      hasDoctype = xml.text().contains(QLatin1String("xmltv.dtd"));
    }

    if (!xml.isStartElement())
    {
      continue;
    }

    if (xml.name() == QLatin1String("tv"))
    {
      sourceInfo = xml.attributes().value("source-info-name").toString();
    }
    else if (xml.name() == QLatin1String("channel"))
    {
      ++numChannels;
      channelBeforeProgramme &= (numProgrammes == 0);
    }
    else if (xml.name() == QLatin1String("display-name"))
    {
      ++numDisplayNames;
    }
    else if (xml.name() == QLatin1String("programme"))
    {
      ++numProgrammes;
      ok &= check("programme channel", xml.attributes().value("channel") == ch.id);
      if (numProgrammes == 1)
      {
        firstStart = xml.attributes().value("start").toString();
        firstStop = xml.attributes().value("stop").toString();
      }
      else
      {
        secondStop = xml.attributes().value("stop").toString();
      }
    }
    else if (xml.name() == QLatin1String("title") && numProgrammes == 1)
    {
      firstTitle = xml.readElementText();
    }
    else if (xml.name() == QLatin1String("desc") && numProgrammes == 1)
    {
      firstDesc = xml.readElementText();
    }
  }

  ok &= check("well formed", !xml.hasError());
  ok &= check("doctype", hasDoctype);
  ok &= check("source info", sourceInfo == "DR Deutschland");
  ok &= check("one channel", numChannels == 1);
  ok &= check("two display names", numDisplayNames == 2);
  ok &= check("channels first", channelBeforeProgramme);
  ok &= check("invalid programmes dropped", numProgrammes == 2);
  ok &= check("start", firstStart == "20261118000000 +0100");
  ok &= check("stop", firstStop == "20261118000500 +0100");
  ok &= check("escaped title", firstTitle == "Nachrichten & Wetter <kurz>");
  ok &= check("long description in UTF-8", firstDesc == QString::fromUtf8("Überblick – 5 € ✓"));
  ok &= check("no stop without duration", secondStop.isEmpty());
  ok &= check("UTF-8 declaration", data.startsWith("<?xml version=\"1.0\" encoding=\"UTF-8\"?>"));

  if (!ok)
  {
    return 1;
  }
  std::printf("epg_xmltv_test passed\n");
  return 0;
}
