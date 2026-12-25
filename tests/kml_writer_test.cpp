#include "kml_writer.h"

#include <QString>
#include <QStringList>
#include <QXmlStreamReader>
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
  i32 numGroundOverlays = 0;
  QStringList overlayHrefs;
  QStringList latLonBox;  // north, south, east, west
  bool hasLookAt = false;
  QString lookAtTilt;
};

SParsed parse(const QByteArray& iKml)
{
  SParsed result;
  QXmlStreamReader xml(iKml);
  bool inPlacemark = false;
  bool inGroundOverlay = false;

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
      else if (name == u"GroundOverlay")
      {
        ++result.numGroundOverlays;
        inGroundOverlay = true;
      }
      else if (name == u"href" && inGroundOverlay)
      {
        result.overlayHrefs.append(xml.readElementText());
      }
      else if (inGroundOverlay && (name == u"north" || name == u"south" || name == u"east" || name == u"west"))
      {
        result.latLonBox.append(xml.readElementText());
      }
      else if (name == u"LookAt")
      {
        result.hasLookAt = true;
      }
      else if (name == u"tilt")
      {
        result.lookAtTilt = xml.readElementText();
      }
    }
    else if (xml.isEndElement() && xml.name() == u"Placemark")
    {
      inPlacemark = false;
    }
    else if (xml.isEndElement() && xml.name() == u"GroundOverlay")
    {
      inGroundOverlay = false;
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

  // complete document with special characters
  KmlWriter::SData data;
  data.title = QStringLiteral("DABstar TII map - Channel 07A");
  data.transmitters.push_back({ { 47.8011, 11.0246 }, QStringLiteral("35-3"), QStringLiteral("Hohenpeißenberg"),
                                QStringLiteral("<b>Hohenpeißenberg</b> (10.00 kW)<br>Polarization V & H"), QColor(255, 0, 0), 66 });
  data.transmitters.push_back({ { 47.6616, 11.7941 }, QStringLiteral("35-11"), QStringLiteral("A <test> & \"quote\""),
                                QStringLiteral("text with ]]> inside"), QColor(255, 0, 0, 100), 23 });
  data.home = SGeoPos{ 48.115, 11.523 };
  data.estimate = KmlWriter::SEstimate{ { 47.55, 11.83 }, QStringLiteral("Uncertainty up to 93km"), QStringLiteral("dabstar_tii_map_area.png"),
                                        { 48.5, 10.875 }, { 46.75, 12.625 } };  // exact in f32 (-fsingle-precision-constant)
  {
    const SParsed parsed = parse(KmlWriter::create(data));
    ok &= check("full valid XML", parsed.valid);
    ok &= check("full placemark count", parsed.placemarkNames.size() == 4); // 2 transmitters, home, estimate
    ok &= check("full transmitter labels", parsed.placemarkNames.contains(QStringLiteral("35-3")) && parsed.placemarkNames.contains(QStringLiteral("35-11")));
    ok &= check("full home", parsed.placemarkNames.contains(QStringLiteral("Home")));
    ok &= check("full estimate", parsed.placemarkNames.contains(QStringLiteral("Estimated receiver position (experimental)")));
    ok &= check("full one ground overlay", parsed.numGroundOverlays == 1);
    ok &= check("full overlay href", parsed.overlayHrefs == QStringList{ QStringLiteral("dabstar_tii_map_area.png") });
    ok &= check("full overlay box", parsed.latLonBox == QStringList{ QStringLiteral("48.500000"), QStringLiteral("46.750000"),
                                                                    QStringLiteral("12.625000"), QStringLiteral("10.875000") });
    ok &= check("full look at", parsed.hasLookAt);
    ok &= check("full view from above", parsed.lookAtTilt == QStringLiteral("0"));
    ok &= check("full umlaut and ampersand", parsed.descriptions.contains(QStringLiteral("<b>Hohenpeißenberg</b> (10.00 kW)<br>Polarization V & H")));
    ok &= check("full CDATA end marker", parsed.descriptions.contains(QStringLiteral("text with ]]> inside")));
    ok &= check("full escaped snippet", parsed.snippets.contains(QStringLiteral("A <test> & \"quote\"")));
  }

  // estimate without area image: no ground overlay
  {
    KmlWriter::SData noArea = data;
    noArea.estimate->areaImageHref.clear();
    const SParsed parsed = parse(KmlWriter::create(noArea));
    ok &= check("no area valid XML", parsed.valid);
    ok &= check("no area estimate placemark", parsed.placemarkNames.contains(QStringLiteral("Estimated receiver position (experimental)")));
    ok &= check("no area no ground overlay", parsed.numGroundOverlays == 0);
  }

  // without home and estimate
  {
    data.home.reset();
    data.estimate.reset();
    const SParsed parsed = parse(KmlWriter::create(data));
    ok &= check("reduced valid XML", parsed.valid);
    ok &= check("reduced placemark count", parsed.placemarkNames.size() == 2);
    ok &= check("reduced no ground overlay", parsed.numGroundOverlays == 0);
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
