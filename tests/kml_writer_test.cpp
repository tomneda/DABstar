#include "kml_writer.h"
#include "rx_position_estimator.h"

#include <QString>
#include <QStringList>
#include <QXmlStreamReader>
#include <cmath>
#include <cstdio>

using MapProjection::SGeoPos;

namespace
{
bool check(const char* const iName, const bool iCondition)
{
  if (!iCondition)
  {
    std::fprintf(stderr, "%s: failed\n", iName);
  }
  return iCondition;
}

struct SParsed
{
  bool valid = false;
  QStringList placemarkNames;
  QStringList descriptions;
  QStringList snippets;
  i32 numPolygons = 0;
  bool hasLookAt = false;
};

SParsed parse(const QByteArray& iKml)
{
  SParsed result;
  QXmlStreamReader xml(iKml);
  bool inPlacemark = false;

  while (!xml.atEnd())
  {
    xml.readNext();
    if (xml.isStartElement())
    {
      const QStringView name = xml.name();
      if (name == u"Placemark")
      {
        inPlacemark = true;
      }
      else if (name == u"name" && inPlacemark)
      {
        result.placemarkNames.append(xml.readElementText());
      }
      else if (name == u"description")
      {
        result.descriptions.append(xml.readElementText());
      }
      else if (name == u"Snippet")
      {
        result.snippets.append(xml.readElementText());
      }
      else if (name == u"Polygon")
      {
        ++result.numPolygons;
      }
      else if (name == u"LookAt")
      {
        result.hasLookAt = true;
      }
    }
    else if (xml.isEndElement() && xml.name() == u"Placemark")
    {
      inPlacemark = false;
    }
  }

  result.valid = !xml.hasError();
  if (xml.hasError())
  {
    std::fprintf(stderr, "XML error: %s\n", qPrintable(xml.errorString()));
  }
  return result;
}
}

int main()
{
  bool ok = true;

  // KML color format aabbggrr
  ok &= check("color red half transparent", KmlWriter::kml_color(QColor(255, 0, 0, 128)) == QStringLiteral("800000ff"));
  ok &= check("color mixed", KmlWriter::kml_color(QColor(0x12, 0x34, 0x56)) == QStringLiteral("ff563412"));

  // circle: closed ring with all points on the radius
  {
    const SGeoPos center{ 47.7, 11.8 };
    const std::vector<SGeoPos> points = KmlWriter::circle_points(center, 50.0);
    ok &= check("circle point count", points.size() == (usize)KmlWriter::cCirclePoints + 1);
    ok &= check("circle closed", points.front().lat == points.back().lat && points.front().lon == points.back().lon);
    bool allOnRadius = true;
    for (const SGeoPos& p : points)
    {
      allOnRadius &= std::abs(RxPositionEstimator::distance_km(center, p) - 50.0) < 0.1;
    }
    ok &= check("circle radius", allOnRadius);
  }

  // complete document with special characters
  KmlWriter::SData data;
  data.title = QStringLiteral("DABstar TII map - Channel 07A");
  data.transmitters.push_back({ { 47.8011, 11.0246 }, QStringLiteral("35-3"), QStringLiteral("Hohenpeißenberg"),
                                QStringLiteral("<b>Hohenpeißenberg</b> (10.00 kW)<br>Polarization V & H"), QColor(255, 0, 0), 66 });
  data.transmitters.push_back({ { 47.6616, 11.7941 }, QStringLiteral("35-11"), QStringLiteral("A <test> & \"quote\""),
                                QStringLiteral("text with ]]> inside"), QColor(255, 0, 0, 100), 23 });
  data.home = SGeoPos{ 48.115, 11.523 };
  data.estimate = KmlWriter::SEstimate{ { 47.55, 11.83 }, 92.7f, QStringLiteral("Uncertainty &plusmn;93km") };
  {
    const SParsed parsed = parse(KmlWriter::create(data));
    ok &= check("full valid XML", parsed.valid);
    ok &= check("full placemark count", parsed.placemarkNames.size() == 5); // 2 transmitters, home, estimate, circle
    ok &= check("full transmitter labels", parsed.placemarkNames.contains(QStringLiteral("35-3")) && parsed.placemarkNames.contains(QStringLiteral("35-11")));
    ok &= check("full home", parsed.placemarkNames.contains(QStringLiteral("Home")));
    ok &= check("full estimate", parsed.placemarkNames.contains(QStringLiteral("Estimated receiver position")));
    ok &= check("full one polygon", parsed.numPolygons == 1);
    ok &= check("full look at", parsed.hasLookAt);
    ok &= check("full umlaut and ampersand", parsed.descriptions.contains(QStringLiteral("<b>Hohenpeißenberg</b> (10.00 kW)<br>Polarization V & H")));
    ok &= check("full CDATA end marker", parsed.descriptions.contains(QStringLiteral("text with ]]> inside")));
    ok &= check("full escaped snippet", parsed.snippets.contains(QStringLiteral("A <test> & \"quote\"")));
  }

  // without home and estimate
  {
    data.home.reset();
    data.estimate.reset();
    const SParsed parsed = parse(KmlWriter::create(data));
    ok &= check("reduced valid XML", parsed.valid);
    ok &= check("reduced placemark count", parsed.placemarkNames.size() == 2);
    ok &= check("reduced no polygon", parsed.numPolygons == 0);
  }

  // empty document
  {
    const SParsed parsed = parse(KmlWriter::create({}));
    ok &= check("empty valid XML", parsed.valid);
    ok &= check("empty no placemarks", parsed.placemarkNames.isEmpty() && !parsed.hasLookAt);
  }

  if (ok)
  {
    std::printf("kml_writer_test passed\n");
  }
  return ok ? 0 : 1;
}
