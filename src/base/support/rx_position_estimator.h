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
#include <vector>

// Rough estimation of the receiver position from the received TII transmitters (of interest while playing a file, where
// the recording location is unknown, and to judge the estimation quality against the known home position).
// A real triangulation is not possible as neither the direction nor the distance of the transmitters is known.
// Instead, the strength-weighted centroid of the strongest transmitters is taken and pulled into the intersection
// of their radio horizon circles (the receiver has to be within reach of each of them).
namespace RxPositionEstimator
{
inline constexpr usize cMinUsedTx     = 2;      // fewer transmitters give no meaningful estimation
inline constexpr usize cMaxUsedTx     = 3;      // only the strongest transmitters are used
inline constexpr f64 cRxHeight_m      = 10.0;   // assumed receiver antenna height
inline constexpr f64 cMinTxHeight_m   = 10.0;   // used if the transmitter height is missing or very low
inline constexpr f64 cDefaultPower_kW = 1.0;    // used if the transmitter power is missing
inline constexpr f64 cHorizonFactor   = 4.12;   // radio horizon in km = cHorizonFactor * (sqrt(h1/m) + sqrt(h2/m)), k = 4/3
inline constexpr f64 cHorizonMargin   = 1.2;    // tolerance as reception is often possible a bit beyond the radio horizon
inline constexpr f64 cMinRadius_km    = 5.0;    // minimum shown uncertainty radius
inline constexpr i32 cMaxIterations   = 200;    // alternating projections into the horizon circles
inline constexpr f64 cInsideTol_km    = 0.01;   // tolerance to accept a point inside a horizon circle

struct STxInput
{
  MapProjection::SGeoPos pos;
  f32 strength_dB;   // relative TII strength
  f32 power_kW;      // ERP from the TII database (<= 0 if unknown)
  i32 height_m;      // antenna height above ground from the TII database (<= 0 if unknown)
};

struct SRxEstimate
{
  MapProjection::SGeoPos pos{};
  f32 radius_km = 0.0f;   // rough uncertainty radius
  i32 numUsed = 0;        // number of used transmitters
  bool valid = false;
};

[[nodiscard]] f64 horizon_radius_km(i32 iTxHeight_m);
[[nodiscard]] f64 distance_km(const MapProjection::SGeoPos& iPos1, const MapProjection::SGeoPos& iPos2);  // great circle distance
[[nodiscard]] SRxEstimate estimate(const std::vector<STxInput>& iTxVec);
}
