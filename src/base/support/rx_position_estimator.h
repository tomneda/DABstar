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
#include <optional>
#include <vector>

// Experimental: rough estimation of the receiver position from the received TII transmitters (of interest while playing a
// file, where the recording location is unknown, and to judge the estimation quality against the known home position).
// A grid search looks for the position which fits best to two kinds of measurements:
// - Level: received level [dB] = ERP [dB] - 10 * n * log10(distance) + C, with the unknown offset C (the TII levels are only
//   relative) and the path loss exponent n (C and n are solved in closed form per grid point, n with a prior).
// - Delay: the phase between the two carriers (1 kHz spacing) of a TII carrier pair is proportional to the signal delay, so
//   phase [deg] = 360 * distance / 299.8 km + offset. The offset is common to all transmitters (receiver synchronization), so
//   only distance differences are known. Most transmitters are sent without a noticeable delay, but the network operators
//   delay single ones intentionally by an unknown time (up to about 100 us = 30 km). So the delays are fitted robustly
//   (Student-t like cost), that single outliers do not falsify the result.
// A soft penalty prefers positions within the radio horizon of the received transmitters. Its sum is limited, as tropospheric
// propagation is a single event which extends the range of all transmitters. But a transmitter with a high SNR is not received by
// tropospheric propagation, so for such a transmitter the penalty is not limited. Without this, few transmitters often fit nearly
// equally well along a line up to any distance. For the same reason, a weak additional penalty grows without limit if the receiver
// is beyond the horizon of all transmitters.
// A transmitter far away from all others which does not fit to them is ignored (wrong TII identification or database entry), as
// there is no other transmitter nearby which confirms it, and it would pull the position strongly to its side.
// In contrast to a centroid, the result can be outside of the transmitter group. The uncertainty radius is derived from the
// area where the model fits nearly as well as at the best position; if the measurements deviate more from the model than
// expected (terrain, antenna patterns, transmitter delays), this area grows.
namespace RxPositionEstimator
{
inline constexpr usize cMinUsedTx          = 3;      // unknowns are x, y and C (n has a prior), so at least 3 levels are needed
inline constexpr usize cMaxUsedTx          = 16;     // the strongest transmitters are used
inline constexpr f64 cRxHeight_m           = 10.0;   // assumed receiver antenna height
inline constexpr f64 cMinTxHeight_m        = 10.0;   // used if the transmitter height is very low
inline constexpr f64 cDefaultTxHeight_m    = 50.0;   // used if height and altitude are missing (both 0) or only the height is missing
inline constexpr f64 cDefaultPower_kW      = 1.0;    // used if the transmitter power is missing
inline constexpr f64 cHorizonFactor        = 4.12;   // radio horizon in km = cHorizonFactor * (sqrt(h1/m) + sqrt(h2/m)), k = 4/3
inline constexpr f64 cHorizonMargin        = 1.2;    // tolerance as reception is often possible a bit beyond the radio horizon
inline constexpr f64 cHorizonSoftness_km   = 10.0;   // beyond the horizon, the penalty grows by 1 per this distance (squared)
inline constexpr f64 cMaxHorizonPenalty    = 2.0;    // limit of the horizon penalty of all transmitters together
inline constexpr f64 cFarSoftness_km       = 50.0;   // beyond the horizon of all transmitters, the penalty grows by 1 per this distance (squared)
inline constexpr f64 cSnrHorizonLow_dB     = 14.0;   // above this SNR of a single transmitter its horizon gets increasingly binding ...
inline constexpr f64 cSnrHorizonHigh_dB    = 20.0;   // ... and from this SNR on fully
inline constexpr f64 cLevelSigma_dB        = 6.0;    // typical level spread due to terrain, shadowing and antenna patterns
inline constexpr f64 cDelaySigma_km        = 8.0;    // typical deviation of the delays, without the intentionally delayed transmitters
inline constexpr f64 cDelayTailWeight      = 3.0;    // lower values tolerate outliers (intentionally delayed transmitters) better
inline constexpr f64 cDelayPeriod_km       = 299.792458;  // distance of 360 degree phase at 1 kHz carrier spacing
inline constexpr f64 cPathLossExp          = 3.0;    // expected path loss exponent (2 = free space)
inline constexpr f64 cPathLossExpSigma     = 0.5;    // allowed deviation of the path loss exponent from the expected value
inline constexpr f64 cMinPathLossExp       = 2.0;
inline constexpr f64 cMaxPathLossExp       = 5.0;
inline constexpr f64 cMinDist_km           = 1.0;    // avoids the singularity at the transmitter position
inline constexpr i32 cCoarseGridSize       = 150;    // number of grid points per axis of the coarse search
inline constexpr f64 cGridGrowFactor       = 1.5;    // the margin around the transmitters grows by this factor as long as the uncertainty area touches the border
inline constexpr i32 cMaxGridTries         = 5;
inline constexpr f64 cMinCoarseStep_km     = 1.0;
inline constexpr i32 cFineGridSize         = 32;     // number of grid points per axis of the fine search around the coarse minimum
inline constexpr f64 cDeltaCostUncertainty = 5.99;   // cost increase of the uncertainty area (95% for 2 parameters)
inline constexpr f64 cMinRadius_km         = 2.0;    // minimum shown uncertainty radius
inline constexpr f64 cIsolatedDist_km       = 100.0;  // a transmitter is isolated if all others are farther away than this
inline constexpr f64 cMinIgnoreGain        = 4.0;    // an isolated transmitter is ignored if the cost decreases at least by this value
inline constexpr usize cMinTxAfterIgnore   = 4;      // with less remaining transmitters it can not be decided which one is wrong
inline constexpr usize cNumFitParams       = 3;      // x, y and C (n is mainly given by its prior)

struct STxInput
{
  MapProjection::SGeoPos pos;
  f32 strength_dB;   // relative TII level (power)
  f32 power_kW;      // ERP from the TII database (<= 0 if unknown)
  i32 height_m;      // antenna height above ground from the TII database (<= 0 if unknown)
  i32 altitude_m;    // ground altitude of the transmitter site from the TII database (<= 0 if unknown)
  std::optional<f32> phase_deg = std::nullopt;  // TII phase, only the difference to the other transmitters is used
};

// Plausibility of the receiver position on the coarse search grid, which is linear in latitude and longitude.
// The weight is 1 at the best position and decreases to about 0.05 at the border of the uncertainty area, outside it is 0.
struct SAreaGrid
{
  f64 south = 0.0;     // latitude of the cell centers of the first row
  f64 west = 0.0;      // longitude of the cell centers of the first column
  f64 latStep = 0.0;   // cell size in degree
  f64 lonStep = 0.0;
  i32 numLat = 0;      // number of rows (from south to north)
  i32 numLon = 0;      // number of columns (from west to east)
  std::vector<f32> weight;  // row major, index = latIdx * numLon + lonIdx
};

struct SRxEstimate
{
  MapProjection::SGeoPos pos{};
  SAreaGrid area;
  f32 radius_km = 0.0f;       // largest distance of the uncertainty area from the estimated position
  f32 pathLossExp = 0.0f;     // fitted path loss exponent at the estimated position
  f32 levelRms_dB = 0.0f;     // RMS deviation of the measured levels from the model (shows how well the model fits)
  f32 delayRms_km = 0.0f;     // RMS deviation of the measured distance differences from the estimated position (including outliers)
  i32 numDelays = 0;          // number of transmitters with a used delay (0 if the delays are not used)
  i32 numUsed = 0;            // number of used transmitters
  f32 cost = 0.0f;            // cost at the estimated position (the lower, the better the measurements fit together)
  std::optional<usize> ignoredIdx;  // index of the input transmitter which was ignored as it does not fit to the others
  bool valid = false;
};

[[nodiscard]] f64 horizon_radius_km(i32 iTxHeight_m);  // iTxHeight_m above the surrounding terrain
[[nodiscard]] f64 distance_km(const MapProjection::SGeoPos& iPos1, const MapProjection::SGeoPos& iPos2);  // great circle distance
[[nodiscard]] SRxEstimate estimate(const std::vector<STxInput>& iTxVec, f32 iSnr_dB = 0.0f);  // iSnr_dB of the whole signal, 0 if unknown
}
