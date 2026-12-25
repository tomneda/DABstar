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
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <optional>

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
  f64 levelMinusErp_dB;  // measured level minus ERP, so that the model is: levelMinusErp_dB = C - n * 10 * log10(distance)
  f64 horizon_km;
  f64 horizonWeight;        // 0: horizon only preferred, 1: horizon binding (transmitter with high SNR)
  std::optional<f64> delay_km;  // measured delay as distance, with a common unknown offset and ambiguous by cDelayPeriod_km
};

struct SFit
{
  f64 cost;
  f64 pathLossExp;
  f64 levelRms_dB;
  f64 delayRms_km;
  f64 delayCost;
  i32 numDelays;
};

struct SDelayFit
{
  f64 cost;
  f64 rms_km;
  i32 numDelays;
};

// Compares the measured delays with the distances to a receiver at (iX, iY). The common offset is unknown and has to be fitted
// too. The cost has several local minima regarding the offset if there are outliers, so the residual of each transmitter is
// tried as offset and the best one is refined (iteratively reweighted mean value).
SDelayFit fit_delays_at(const std::vector<SLocalTx>& iTxVec, const f64 iX, const f64 iY)
{
  std::array<f64, cMaxUsedTx> res;
  usize num = 0;

  for (const SLocalTx& tx : iTxVec)
  {
    if (tx.delay_km.has_value() && num < res.size())
    {
      res[num++] = *tx.delay_km - std::hypot(iX - tx.x, iY - tx.y);
    }
  }

  if (num < 2) // a single delay contains no information due to the unknown offset
  {
    return { 0.0, 0.0, 0 };
  }

  constexpr f64 invScaleSq = 1.0 / (cDelaySigma_km * cDelaySigma_km * cDelayTailWeight);
  constexpr i32 cNumRefinements = 3;
  const auto get_dev = [](const f64 iRes, const f64 iOffset) { return std::remainder(iRes - iOffset, cDelayPeriod_km); }; // the phase is ambiguous

  // the cost is the sum of log(1 + x), so the product of (1 + x) can be compared without calculating the logarithms
  const auto get_cost_product = [&](const f64 iOffset)
  {
    f64 product = 1.0;
    for (usize i = 0; i < num; ++i)
    {
      const f64 dev = get_dev(res[i], iOffset);
      product *= 1.0 + dev * dev * invScaleSq;
    }
    return product;
  };

  f64 offset = res[0];
  f64 bestProduct = std::numeric_limits<f64>::max();
  for (usize i = 0; i < num; ++i)
  {
    const f64 product = get_cost_product(res[i]);
    if (product < bestProduct)
    {
      bestProduct = product;
      offset = res[i];
    }
  }

  for (i32 n = 0; n < cNumRefinements; ++n)
  {
    f64 sumWeight = 0.0;
    f64 sumDev = 0.0;
    for (usize i = 0; i < num; ++i)
    {
      const f64 dev = get_dev(res[i], offset);
      const f64 weight = 1.0 / (1.0 + dev * dev * invScaleSq);
      sumWeight += weight;
      sumDev += weight * dev;
    }
    offset += sumDev / sumWeight;
  }

  f64 sumSq = 0.0;
  for (usize i = 0; i < num; ++i)
  {
    const f64 dev = get_dev(res[i], offset);
    sumSq += dev * dev;
  }
  return { cDelayTailWeight * std::log(get_cost_product(offset)), std::sqrt(sumSq / (f64)num), (i32)num };
}

// fits the level and delay model for a receiver at (iX, iY), C and n are solved in closed form (weighted least squares with prior on n)
SFit fit_at(const std::vector<SLocalTx>& iTxVec, const f64 iX, const f64 iY, std::vector<f64>& ioLogDist)
{
  const f64 numTx = (f64)iTxVec.size();
  f64 meanLogDist = 0.0;
  f64 meanLevel = 0.0;
  f64 horizonExcess = 0.0;
  f64 bindingHorizonCost = 0.0;
  f64 minExcess_km = std::numeric_limits<f64>::max();

  for (usize i = 0; i < iTxVec.size(); ++i)
  {
    const SLocalTx& tx = iTxVec[i];
    const f64 dist = std::hypot(iX - tx.x, iY - tx.y);
    ioLogDist[i] = 10.0 * std::log10(std::max(dist, cMinDist_km));
    meanLogDist += ioLogDist[i];
    meanLevel += tx.levelMinusErp_dB;

    minExcess_km = std::min(minExcess_km, std::max<f64>(dist - tx.horizon_km, 0.0));

    if (dist > tx.horizon_km)
    {
      const f64 excess = (dist - tx.horizon_km) / cHorizonSoftness_km;
      horizonExcess += excess * excess;
      bindingHorizonCost += tx.horizonWeight * excess * excess;
    }
  }
  meanLogDist /= numTx;
  meanLevel /= numTx;

  // with a = logDist - mean(logDist) and b = level - mean(level), C is eliminated and the residual is b + n * a
  f64 sumAA = 0.0;
  f64 sumAB = 0.0;
  for (usize i = 0; i < iTxVec.size(); ++i)
  {
    const f64 a = ioLogDist[i] - meanLogDist;
    const f64 b = iTxVec[i].levelMinusErp_dB - meanLevel;
    sumAA += a * a;
    sumAB += a * b;
  }

  const f64 invVarLevel = 1.0 / (cLevelSigma_dB * cLevelSigma_dB);
  const f64 invVarExp = 1.0 / (cPathLossExpSigma * cPathLossExpSigma);
  const f64 n = std::clamp((cPathLossExp * invVarExp - sumAB * invVarLevel) / (sumAA * invVarLevel + invVarExp), cMinPathLossExp, cMaxPathLossExp);

  f64 sumSqRes = 0.0;
  for (usize i = 0; i < iTxVec.size(); ++i)
  {
    const f64 res = (iTxVec[i].levelMinusErp_dB - meanLevel) + n * (ioLogDist[i] - meanLogDist);
    sumSqRes += res * res;
  }

  const f64 expDev = n - cPathLossExp;
  const SDelayFit delayFit = fit_delays_at(iTxVec, iX, iY);
  const f64 horizonCost = cMaxHorizonPenalty * horizonExcess / (horizonExcess + cMaxHorizonPenalty);
  const f64 farCost = (minExcess_km / cFarSoftness_km) * (minExcess_km / cFarSoftness_km);
  const f64 cost = sumSqRes * invVarLevel + expDev * expDev * invVarExp + horizonCost + bindingHorizonCost + farCost + delayFit.cost;

  return { cost, n, std::sqrt(sumSqRes / numTx), delayFit.rms_km, delayFit.cost, delayFit.numDelays };
}

// index of the transmitter which is the farthest away from its nearest neighbor, if this distance is large enough
std::optional<usize> find_isolated_tx(const std::vector<STxInput>& iTxVec)
{
  std::optional<usize> isolatedIdx;
  f64 maxDist = cIsolatedDist_km;

  for (usize i = 0; i < iTxVec.size(); ++i)
  {
    f64 nearestDist = std::numeric_limits<f64>::max();
    for (usize j = 0; j < iTxVec.size(); ++j)
    {
      if (j != i)
      {
        nearestDist = std::min(nearestDist, distance_km(iTxVec[i].pos, iTxVec[j].pos));
      }
    }
    if (nearestDist > maxDist)
    {
      maxDist = nearestDist;
      isolatedIdx = i;
    }
  }
  return isolatedIdx;
}

SRxEstimate estimate_with_all(const std::vector<STxInput>& iTxVec, f32 iSnr_dB);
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

SRxEstimate estimate(const std::vector<STxInput>& iTxVec, const f32 iSnr_dB)
{
  const SRxEstimate resultAll = estimate_with_all(iTxVec, iSnr_dB);

  if (iTxVec.size() <= cMinTxAfterIgnore)
  {
    return resultAll;
  }

  const std::optional<usize> isolatedIdx = find_isolated_tx(iTxVec);
  if (!isolatedIdx.has_value())
  {
    return resultAll;
  }

  std::vector<STxInput> remainingTx = iTxVec;
  remainingTx.erase(remainingTx.begin() + (std::ptrdiff_t)*isolatedIdx);
  SRxEstimate resultRemaining = estimate_with_all(remainingTx, iSnr_dB);

  if ((f64)(resultAll.cost - resultRemaining.cost) < cMinIgnoreGain)
  {
    return resultAll;
  }
  resultRemaining.ignoredIdx = isolatedIdx;
  return resultRemaining;
}

namespace
{
SRxEstimate estimate_with_all(const std::vector<STxInput>& iTxVec, const f32 iSnr_dB)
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
  f64 txMinX = std::numeric_limits<f64>::max();
  f64 txMaxX = std::numeric_limits<f64>::lowest();
  f64 txMinY = std::numeric_limits<f64>::max();
  f64 txMaxY = std::numeric_limits<f64>::lowest();
  f64 maxHorizon = 0.0;

  // The antenna height above ground underestimates the horizon of transmitters on mountains, so the height above the
  // lowest transmitter site is taken, which approximates the height above the surrounding terrain.
  i32 refAltitude_m = std::numeric_limits<i32>::max();
  for (const STxInput& tx : usedTx)
  {
    if (tx.height_m > 0 || tx.altitude_m > 0) // else the altitude is missing in the database
    {
      refAltitude_m = std::min(refAltitude_m, std::max(tx.altitude_m, 0));
    }
  }

  // The SNR is distributed to the transmitters according to their levels
  f64 sumPower = 0.0;
  for (const STxInput& tx : usedTx)
  {
    sumPower += std::pow(10.0, (f64)tx.strength_dB / 10.0);
  }

  for (const STxInput& tx : usedTx)
  {
    const bool siteKnown = (tx.height_m > 0 || tx.altitude_m > 0);
    const i32 height_m = (tx.height_m > 0 ? tx.height_m : (i32)cDefaultTxHeight_m);
    const i32 effHeight_m = (siteKnown ? std::max(height_m, std::max(tx.altitude_m, 0) + height_m - refAltitude_m) : height_m);
    const f64 txSnr_dB = (f64)iSnr_dB + (f64)tx.strength_dB - 10.0 * std::log10(sumPower);
    const f64 horizonWeight = std::clamp<f64>((txSnr_dB - cSnrHorizonLow_dB) / (cSnrHorizonHigh_dB - cSnrHorizonLow_dB), 0.0, 1.0);
    const f64 power = (tx.power_kW > 0.0f ? (f64)tx.power_kW : cDefaultPower_kW);
    const SLocalTx lt{ (tx.pos.lon - ref.lon) * kmPerDegLon,
                       (tx.pos.lat - ref.lat) * kmPerDegLat,
                       (f64)tx.strength_dB - 10.0 * std::log10(power),
                       horizon_radius_km(effHeight_m),
                       horizonWeight,
                       (tx.phase_deg.has_value() ? std::optional<f64>((f64)*tx.phase_deg * cDelayPeriod_km / 360.0) : std::nullopt) };
    localTx.push_back(lt);
    txMinX = std::min(txMinX, lt.x);
    txMaxX = std::max(txMaxX, lt.x);
    txMinY = std::min(txMinY, lt.y);
    txMaxY = std::max(txMaxY, lt.y);
    maxHorizon = std::max(maxHorizon, lt.horizon_km);
  }

  std::vector<f64> logDist(localTx.size());
  std::vector<f64> coarseCost;
  SFit bestFit{};
  f64 minX = 0.0;
  f64 minY = 0.0;
  f64 coarseStep = 0.0;
  i32 numX = 0;
  i32 numY = 0;
  f64 bestCost = 0.0;
  f64 bestX = 0.0;
  f64 bestY = 0.0;
  f64 costLimit = 0.0;
  f64 invCostScale = 1.0;
  f64 margin = maxHorizon;

  for (i32 gridTry = 0; gridTry < cMaxGridTries; ++gridTry, margin *= cGridGrowFactor)
  {
    // coarse search over the transmitter area extended by a margin
    minX = txMinX - margin;
    minY = txMinY - margin;
    const f64 maxX = txMaxX + margin;
    const f64 maxY = txMaxY + margin;
    coarseStep = std::max(std::max(maxX - minX, maxY - minY) / (f64)cCoarseGridSize, cMinCoarseStep_km);
    numX = (i32)std::ceil((maxX - minX) / coarseStep) + 1;
    numY = (i32)std::ceil((maxY - minY) / coarseStep) + 1;

    coarseCost.resize((usize)numX * (usize)numY);
    bestCost = std::numeric_limits<f64>::max();

    for (i32 iy = 0; iy < numY; ++iy)
    {
      for (i32 ix = 0; ix < numX; ++ix)
      {
        const f64 x = minX + ix * coarseStep;
        const f64 y = minY + iy * coarseStep;
        const f64 cost = fit_at(localTx, x, y, logDist).cost;
        coarseCost[(usize)iy * (usize)numX + (usize)ix] = cost;
        if (cost < bestCost)
        {
          bestCost = cost;
          bestX = x;
          bestY = y;
        }
      }
    }

    // fine search around the coarse minimum
    const f64 fineStep = 4.0 * coarseStep / (f64)cFineGridSize;
    const f64 fineX0 = bestX - 2.0 * coarseStep;
    const f64 fineY0 = bestY - 2.0 * coarseStep;
    for (i32 iy = 0; iy <= cFineGridSize; ++iy)
    {
      for (i32 ix = 0; ix <= cFineGridSize; ++ix)
      {
        const f64 x = fineX0 + ix * fineStep;
        const f64 y = fineY0 + iy * fineStep;
        const f64 cost = fit_at(localTx, x, y, logDist).cost;
        if (cost < bestCost)
        {
          bestCost = cost;
          bestX = x;
          bestY = y;
        }
      }
    }

    bestFit = fit_at(localTx, bestX, bestY, logDist);

    // uncertainty: the area where the model fits nearly as well as at the best position, weighted with the relative
    // likelihood exp(-cost difference / 2); the radius is the largest distance of this area from the estimate.
    // If the levels and delays deviate more than expected (cLevelSigma_dB, cDelaySigma_km) from the model, the cost differences
    // are scaled down accordingly (the assumed spread is replaced by the observed one), which enlarges the area.
    const f64 numTx = (f64)localTx.size();
    const f64 numDelays = (f64)bestFit.numDelays;
    const f64 levelDev = bestFit.levelRms_dB / cLevelSigma_dB;
    const f64 dof = std::max<f64>(numTx - (f64)cNumFitParams + std::max<f64>(numDelays - 1.0, 0.0), 1.0); // -1: common delay offset
    const f64 sigmaRatio = std::max<f64>(std::sqrt((numTx * levelDev * levelDev + bestFit.delayCost) / dof), 1.0);
    costLimit = bestCost + cDeltaCostUncertainty * sigmaRatio * sigmaRatio;
    invCostScale = 1.0 / (sigmaRatio * sigmaRatio);

    // the uncertainty area must not be cut off at the border of the grid
    bool touchesBorder = false;
    for (i32 iy = 0; iy < numY && !touchesBorder; ++iy)
    {
      const usize rowIdx = (usize)iy * (usize)numX;
      const bool isBorderRow = (iy == 0 || iy == numY - 1);
      for (i32 ix = 0; ix < numX && !touchesBorder; ix += (isBorderRow ? 1 : numX - 1))
      {
        touchesBorder = (coarseCost[rowIdx + (usize)ix] <= costLimit);
      }
    }
    if (!touchesBorder)
    {
      break;
    }
  }

  f64 maxDistSq = 0.0;

  SAreaGrid& area = result.area;
  area.south = ref.lat + minY / kmPerDegLat;
  area.west = ref.lon + minX / kmPerDegLon;
  area.latStep = coarseStep / kmPerDegLat;
  area.lonStep = coarseStep / kmPerDegLon;
  area.numLat = numY;
  area.numLon = numX;
  area.weight.assign((usize)numX * (usize)numY, 0.0f);

  for (i32 iy = 0; iy < numY; ++iy)
  {
    for (i32 ix = 0; ix < numX; ++ix)
    {
      const usize idx = (usize)iy * (usize)numX + (usize)ix;
      if (coarseCost[idx] <= costLimit)
      {
        const f64 dx = minX + ix * coarseStep - bestX;
        const f64 dy = minY + iy * coarseStep - bestY;
        maxDistSq = std::max(maxDistSq, dx * dx + dy * dy);
        area.weight[idx] = (f32)std::exp(-0.5 * std::max<f64>(coarseCost[idx] - bestCost, 0.0) * invCostScale);
      }
    }
  }

  result.pos = { ref.lat + bestY / kmPerDegLat, ref.lon + bestX / kmPerDegLon };
  result.radius_km = (f32)std::max(std::sqrt(maxDistSq), cMinRadius_km);
  result.pathLossExp = (f32)bestFit.pathLossExp;
  result.levelRms_dB = (f32)bestFit.levelRms_dB;
  result.delayRms_km = (f32)bestFit.delayRms_km;
  result.numDelays = bestFit.numDelays;
  result.numUsed = (i32)localTx.size();
  result.cost = (f32)bestFit.cost;
  result.valid = true;
  return result;
}
}
}
