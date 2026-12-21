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
#pragma once

#include "glob_data_types.h"
#include "map_projection.h"
#include <QByteArray>
#include <QColor>
#include <QString>
#include <optional>
#include <vector>

// Creates a KML document (e.g. for Google Earth) with the elements of the TII map: transmitters, home position and the
// estimated receiver position with its uncertainty circle.
namespace KmlWriter
{
inline constexpr i32 cCirclePoints = 64;   // number of segments of the uncertainty circle

struct STransmitter
{
  MapProjection::SGeoPos pos;
  QString label;            // short label, e.g. TII "35-11"
  QString name;             // transmitter name
  QString descriptionHtml;  // details shown in the balloon
  QColor color;             // icon color
  i32 height_m;             // antenna height above ground
};

struct SEstimate
{
  MapProjection::SGeoPos pos;
  f32 radius_km;
  QString descriptionHtml;
};

struct SData
{
  QString title;
  std::vector<STransmitter> transmitters;
  std::optional<MapProjection::SGeoPos> home;
  std::optional<SEstimate> estimate;
};

[[nodiscard]] QString kml_color(const QColor& iColor);  // KML color format "aabbggrr"
[[nodiscard]] std::vector<MapProjection::SGeoPos> circle_points(const MapProjection::SGeoPos& iCenter, f64 iRadius_km);  // closed ring
[[nodiscard]] QByteArray create(const SData& iData);
}
