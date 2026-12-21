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
#include "kml_writer.h"
#include "qt_compat.h"
#include <QStringList>
#include <QXmlStreamWriter>
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

using MapProjection::SGeoPos;

namespace KmlWriter
{
namespace
{
constexpr f64 cEarthRadius_km = 6371.0;
constexpr f64 cRadPerDeg = std::numbers::pi / 180.0;
constexpr f64 cMinViewExtent_km = 20.0;
constexpr f64 cViewRangeFactor = 1.5;   // camera distance relative to the extent of all elements
constexpr f64 cViewTilt_deg = 30.0;     // slightly tilted view to show the terrain

const QString cTransmitterIcon = QSL("https://maps.google.com/mapfiles/kml/shapes/placemark_square.png");
const QString cHomeIcon = QSL("https://maps.google.com/mapfiles/kml/shapes/homegardenbusiness.png");
const QString cEstimateIcon = QSL("https://maps.google.com/mapfiles/kml/shapes/target.png");
const QColor cHomeColor(0xE0, 0x20, 0x20);
const QColor cEstimateColor(0x20, 0x50, 0xE0);
constexpr i32 cEstimateFillAlpha = 64;

QString coordinates(const SGeoPos& iPos, const f64 iAltitude_m = 0.0)
{
  return QString::number(iPos.lon, 'f', 6) + ',' + QString::number(iPos.lat, 'f', 6) + ',' + QString::number(iAltitude_m, 'f', 0);
}

void write_icon_style(QXmlStreamWriter& ioXml, const QString& iIconHref, const QColor& iColor, const f64 iScale)
{
  ioXml.writeStartElement(QSL("IconStyle"));
  ioXml.writeTextElement(QSL("color"), kml_color(iColor));
  ioXml.writeTextElement(QSL("scale"), QString::number(iScale, 'f', 1));
  ioXml.writeStartElement(QSL("Icon"));
  ioXml.writeTextElement(QSL("href"), iIconHref);
  ioXml.writeEndElement(); // Icon
  ioXml.writeEndElement(); // IconStyle
}

void write_point_placemark(QXmlStreamWriter& ioXml, const QString& iName, const QString& iSnippet, const QString& iDescriptionHtml,
                           const QString& iIconHref, const QColor& iColor, const SGeoPos& iPos, const i32 iHeight_m)
{
  ioXml.writeStartElement(QSL("Placemark"));
  ioXml.writeTextElement(QSL("name"), iName);
  if (!iSnippet.isEmpty())
  {
    ioXml.writeTextElement(QSL("Snippet"), iSnippet);
  }
  if (!iDescriptionHtml.isEmpty())
  {
    ioXml.writeStartElement(QSL("description"));
    ioXml.writeCDATA(iDescriptionHtml);
    ioXml.writeEndElement();
  }

  ioXml.writeStartElement(QSL("Style"));
  write_icon_style(ioXml, iIconHref, iColor, 1.1);
  ioXml.writeEndElement(); // Style

  ioXml.writeStartElement(QSL("Point"));
  if (iHeight_m > 0) // shows the antenna height as line to the ground in the 3D view
  {
    ioXml.writeTextElement(QSL("extrude"), QSL("1"));
    ioXml.writeTextElement(QSL("altitudeMode"), QSL("relativeToGround"));
  }
  ioXml.writeTextElement(QSL("coordinates"), coordinates(iPos, std::max(iHeight_m, 0)));
  ioXml.writeEndElement(); // Point
  ioXml.writeEndElement(); // Placemark
}

void write_circle_placemark(QXmlStreamWriter& ioXml, const SEstimate& iEstimate)
{
  QColor fillColor(cEstimateColor);
  fillColor.setAlpha(cEstimateFillAlpha);

  ioXml.writeStartElement(QSL("Placemark"));
  ioXml.writeTextElement(QSL("name"), QSL("Uncertainty area"));
  ioXml.writeStartElement(QSL("Style"));
  ioXml.writeStartElement(QSL("LineStyle"));
  ioXml.writeTextElement(QSL("color"), kml_color(cEstimateColor));
  ioXml.writeTextElement(QSL("width"), QSL("2"));
  ioXml.writeEndElement(); // LineStyle
  ioXml.writeStartElement(QSL("PolyStyle"));
  ioXml.writeTextElement(QSL("color"), kml_color(fillColor));
  ioXml.writeEndElement(); // PolyStyle
  ioXml.writeEndElement(); // Style

  QStringList coords;
  for (const SGeoPos& p : circle_points(iEstimate.pos, iEstimate.radius_km))
  {
    coords.append(coordinates(p));
  }

  ioXml.writeStartElement(QSL("Polygon"));
  ioXml.writeTextElement(QSL("tessellate"), QSL("1"));
  ioXml.writeTextElement(QSL("altitudeMode"), QSL("clampToGround"));
  ioXml.writeStartElement(QSL("outerBoundaryIs"));
  ioXml.writeStartElement(QSL("LinearRing"));
  ioXml.writeTextElement(QSL("coordinates"), coords.join(' '));
  ioXml.writeEndElement(); // LinearRing
  ioXml.writeEndElement(); // outerBoundaryIs
  ioXml.writeEndElement(); // Polygon
  ioXml.writeEndElement(); // Placemark
}

void write_look_at(QXmlStreamWriter& ioXml, const SData& iData)
{
  std::vector<SGeoPos> positions;
  for (const STransmitter& tx : iData.transmitters)
  {
    positions.push_back(tx.pos);
  }
  if (iData.home.has_value())
  {
    positions.push_back(*iData.home);
  }
  if (iData.estimate.has_value())
  {
    positions.push_back(iData.estimate->pos);
  }
  if (positions.empty())
  {
    return;
  }

  SGeoPos minPos{ std::numeric_limits<f64>::max(), std::numeric_limits<f64>::max() };
  SGeoPos maxPos{ std::numeric_limits<f64>::lowest(), std::numeric_limits<f64>::lowest() };
  for (const SGeoPos& p : positions)
  {
    minPos.lat = std::min(minPos.lat, p.lat);
    minPos.lon = std::min(minPos.lon, p.lon);
    maxPos.lat = std::max(maxPos.lat, p.lat);
    maxPos.lon = std::max(maxPos.lon, p.lon);
  }

  const SGeoPos center{ (minPos.lat + maxPos.lat) / 2.0, (minPos.lon + maxPos.lon) / 2.0 };
  const f64 extentLat_km = (maxPos.lat - minPos.lat) * cRadPerDeg * cEarthRadius_km;
  const f64 extentLon_km = (maxPos.lon - minPos.lon) * cRadPerDeg * cEarthRadius_km * std::cos(center.lat * cRadPerDeg);
  const f64 extent_km = std::max({ extentLat_km, extentLon_km, cMinViewExtent_km });

  ioXml.writeStartElement(QSL("LookAt"));
  ioXml.writeTextElement(QSL("longitude"), QString::number(center.lon, 'f', 6));
  ioXml.writeTextElement(QSL("latitude"), QString::number(center.lat, 'f', 6));
  ioXml.writeTextElement(QSL("altitude"), QSL("0"));
  ioXml.writeTextElement(QSL("heading"), QSL("0"));
  ioXml.writeTextElement(QSL("tilt"), QString::number(cViewTilt_deg, 'f', 0));
  ioXml.writeTextElement(QSL("range"), QString::number(extent_km * 1000.0 * cViewRangeFactor, 'f', 0));
  ioXml.writeEndElement(); // LookAt
}
}

QString kml_color(const QColor& iColor)
{
  return QString::asprintf("%02x%02x%02x%02x", iColor.alpha(), iColor.blue(), iColor.green(), iColor.red());
}

std::vector<SGeoPos> circle_points(const SGeoPos& iCenter, const f64 iRadius_km)
{
  // destination point formula on a sphere
  const f64 lat1 = iCenter.lat * cRadPerDeg;
  const f64 lon1 = iCenter.lon * cRadPerDeg;
  const f64 delta = iRadius_km / cEarthRadius_km;

  std::vector<SGeoPos> points;
  points.reserve(cCirclePoints + 1);
  for (i32 i = 0; i < cCirclePoints; ++i)
  {
    const f64 bearing = 2.0 * std::numbers::pi * i / cCirclePoints;
    const f64 lat2 = std::asin(std::sin(lat1) * std::cos(delta) + std::cos(lat1) * std::sin(delta) * std::cos(bearing));
    const f64 lon2 = lon1 + std::atan2(std::sin(bearing) * std::sin(delta) * std::cos(lat1), std::cos(delta) - std::sin(lat1) * std::sin(lat2));
    points.push_back({ lat2 / cRadPerDeg, lon2 / cRadPerDeg });
  }
  points.push_back(points.front()); // closed ring
  return points;
}

QByteArray create(const SData& iData)
{
  QByteArray kml;
  QXmlStreamWriter xml(&kml);
  xml.setAutoFormatting(true);
  xml.writeStartDocument();
  xml.writeStartElement(QSL("kml"));
  xml.writeDefaultNamespace(QSL("http://www.opengis.net/kml/2.2"));
  xml.writeStartElement(QSL("Document"));
  xml.writeTextElement(QSL("name"), iData.title);
  write_look_at(xml, iData);

  for (const STransmitter& tx : iData.transmitters)
  {
    write_point_placemark(xml, tx.label, tx.name, tx.descriptionHtml, cTransmitterIcon, tx.color, tx.pos, tx.height_m);
  }

  if (iData.home.has_value())
  {
    write_point_placemark(xml, QSL("Home"), {}, {}, cHomeIcon, cHomeColor, *iData.home, 0);
  }

  if (iData.estimate.has_value())
  {
    write_point_placemark(xml, QSL("Estimated receiver position"), {}, iData.estimate->descriptionHtml, cEstimateIcon, cEstimateColor, iData.estimate->pos, 0);
    write_circle_placemark(xml, *iData.estimate);
  }

  xml.writeEndElement(); // Document
  xml.writeEndElement(); // kml
  xml.writeEndDocument();
  return kml;
}
}
