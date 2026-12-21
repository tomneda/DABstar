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
#include "rx_position_estimator.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace RxPositionEstimator
{
namespace
{
constexpr f64 cEarthRadius_km = 6371.0;
constexpr f64 cRadPerDeg = std::numbers::pi / 180.0;

struct SLocalTx  // transmitter in a local flat frame (km)
{
  f64 x;
  f64 y;
  f64 weight;
  f64 radius;  // radio horizon
};
}

f64 horizon_radius_km(const i32 iTxHeight_m)
{
  const f64 txHeight = std::max((f64)iTxHeight_m, cMinTxHeight_m);
  return cHorizonMargin * cHorizonFactor * (std::sqrt(txHeight) + std::sqrt(cRxHeight_m));
}

f64 distance_km(const MapProjection::SGeoPos& iPos1, const MapProjection::SGeoPos& iPos2)
{
  // haversine formula
  const f64 lat1 = iPos1.lat * cRadPerDeg;
  const f64 lat2 = iPos2.lat * cRadPerDeg;
  const f64 sinDLat = std::sin((lat2 - lat1) / 2.0);
  const f64 sinDLon = std::sin((iPos2.lon - iPos1.lon) * cRadPerDeg / 2.0);
  const f64 a = sinDLat * sinDLat + std::cos(lat1) * std::cos(lat2) * sinDLon * sinDLon;
  return 2.0 * cEarthRadius_km * std::asin(std::min<f64>(std::sqrt(a), 1.0));
}

SRxEstimate estimate(const std::vector<STxInput>& iTxVec)
{
  SRxEstimate result;

  if (iTxVec.size() < cMinUsedTx)
  {
    return result;
  }

  std::vector<STxInput> usedTx = iTxVec;
  std::ranges::stable_sort(usedTx, [](const STxInput& a, const STxInput& b) { return a.strength_dB > b.strength_dB; });
  if (usedTx.size() > cMaxUsedTx)
  {
    usedTx.resize(cMaxUsedTx);
  }

  // local equirectangular frame around the mean position (precise enough for the distances of received transmitters)
  MapProjection::SGeoPos ref{ 0.0, 0.0 };
  for (const STxInput& tx : usedTx)
  {
    ref.lat += tx.pos.lat;
    ref.lon += tx.pos.lon;
  }
  ref.lat /= (f64)usedTx.size();
  ref.lon /= (f64)usedTx.size();

  const f64 kmPerDegLat = cEarthRadius_km * cRadPerDeg;
  const f64 kmPerDegLon = kmPerDegLat * std::cos(ref.lat * cRadPerDeg);

  std::vector<SLocalTx> localTx;
  localTx.reserve(usedTx.size());
  f64 sumWeight = 0.0;
  f64 centerX = 0.0;
  f64 centerY = 0.0;

  for (const STxInput& tx : usedTx)
  {
    // a strong signal points to a near transmitter, but a high power transmitter is also received from far away
    const f64 power = (tx.power_kW > 0.0f ? (f64)tx.power_kW : cDefaultPower_kW);
    const f64 amplitude = std::pow(10.0, (f64)tx.strength_dB / 20.0);
    const SLocalTx lt{ (tx.pos.lon - ref.lon) * kmPerDegLon,
                       (tx.pos.lat - ref.lat) * kmPerDegLat,
                       amplitude / std::sqrt(power),
                       horizon_radius_km(tx.height_m) };
    localTx.push_back(lt);
    sumWeight += lt.weight;
    centerX += lt.weight * lt.x;
    centerY += lt.weight * lt.y;
  }

  if (sumWeight <= 0.0)
  {
    return result;
  }
  centerX /= sumWeight;
  centerY /= sumWeight;

  // pull the centroid into the intersection of the horizon circles (all circles are convex, so alternating projections
  // converge to a point inside the intersection if there is one)
  f64 posX = centerX;
  f64 posY = centerY;
  bool isInsideAll = false;

  for (i32 iter = 0; iter < cMaxIterations && !isInsideAll; ++iter)
  {
    isInsideAll = true;
    for (const SLocalTx& lt : localTx)
    {
      const f64 dx = posX - lt.x;
      const f64 dy = posY - lt.y;
      const f64 dist = std::hypot(dx, dy);
      if (dist > lt.radius + cInsideTol_km)
      {
        isInsideAll = false;
        posX = lt.x + dx * lt.radius / dist;
        posY = lt.y + dy * lt.radius / dist;
      }
    }
  }

  if (!isInsideAll) // the horizon circles do not intersect, so they give no hint
  {
    posX = centerX;
    posY = centerY;
  }

  // uncertainty: weighted spread of the transmitters around the estimation, but not more than the smallest horizon
  f64 sumSqDist = 0.0;
  f64 minRadius = std::numeric_limits<f64>::max();
  for (const SLocalTx& lt : localTx)
  {
    const f64 dx = posX - lt.x;
    const f64 dy = posY - lt.y;
    sumSqDist += lt.weight * (dx * dx + dy * dy);
    minRadius = std::min(minRadius, lt.radius);
  }
  const f64 spread = std::sqrt(sumSqDist / sumWeight);

  result.pos = { ref.lat + posY / kmPerDegLat, ref.lon + posX / kmPerDegLon };
  result.radius_km = (f32)std::max(std::min(spread, minRadius), cMinRadius_km);
  result.numUsed = (i32)localTx.size();
  result.valid = true;
  return result;
}
}
