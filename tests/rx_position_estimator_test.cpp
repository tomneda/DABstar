#include "rx_position_estimator.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>

using namespace RxPositionEstimator;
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

bool nearly_equal(const char* const iName, const f64 iActual, const f64 iExpected, const f64 iTolerance)
{
  if (std::abs(iActual - iExpected) <= iTolerance)
  {
    return true;
  }
  std::fprintf(stderr, "%s: got %.6f, expected %.6f (tolerance %.3g)\n", iName, iActual, iExpected, iTolerance);
  return false;
}

bool near_pos(const char* const iName, const SRxEstimate& iEstimate, const SGeoPos& iExpected, const f64 iMaxDist_km)
{
  const f64 dist = distance_km(iEstimate.pos, iExpected);
  if (iEstimate.valid && dist <= iMaxDist_km)
  {
    return true;
  }
  std::fprintf(stderr, "%s: valid %d, deviation %.2f km (max %.2f km), estimate %.4f / %.4f, radius %.1f km, n %.2f, rms %.2f dB\n",
               iName, (int)iEstimate.valid, dist, iMaxDist_km, iEstimate.pos.lat, iEstimate.pos.lon, iEstimate.radius_km,
               iEstimate.pathLossExp, iEstimate.levelRms_dB);
  return false;
}

// weight of the grid cell containing iPos (0 outside of the grid)
f32 area_weight_at(const SAreaGrid& iArea, const SGeoPos& iPos)
{
  const i32 latIdx = (i32)std::lround((iPos.lat - iArea.south) / iArea.latStep);
  const i32 lonIdx = (i32)std::lround((iPos.lon - iArea.west) / iArea.lonStep);
  if (latIdx < 0 || latIdx >= iArea.numLat || lonIdx < 0 || lonIdx >= iArea.numLon)
  {
    return 0.0f;
  }
  return iArea.weight[(usize)latIdx * (usize)iArea.numLon + (usize)lonIdx];
}

// largest weight at the border of the grid (> 0 if the uncertainty area is cut off)
f32 area_border_weight(const SAreaGrid& iArea)
{
  f32 maxWeight = 0.0f;
  for (i32 latIdx = 0; latIdx < iArea.numLat; ++latIdx)
  {
    for (i32 lonIdx = 0; lonIdx < iArea.numLon; ++lonIdx)
    {
      if (latIdx == 0 || lonIdx == 0 || latIdx == iArea.numLat - 1 || lonIdx == iArea.numLon - 1)
      {
        maxWeight = std::max(maxWeight, iArea.weight[(usize)latIdx * (usize)iArea.numLon + (usize)lonIdx]);
      }
    }
  }
  return maxWeight;
}

// transmitter with a level following the model of the estimator, iOffset_dB simulates terrain effects
STxInput make_tx(const SGeoPos& iRx, const SGeoPos& iTx, const f32 iPower_kW, const f64 iPathLossExp, const f64 iOffset_dB = 0.0,
                 const i32 iHeight_m = 500, const i32 iAltitude_m = 0)
{
  const f64 level = -20.0 + 10.0 * std::log10(iPower_kW) - 10.0 * iPathLossExp * std::log10(distance_km(iRx, iTx)) + iOffset_dB;
  return { iTx, (f32)level, iPower_kW, iHeight_m, iAltitude_m };
}
}

int main()
{
  bool ok = true;

  // great circle distance
  {
    ok &= nearly_equal("distance zero", distance_km({ 50.0, 10.0 }, { 50.0, 10.0 }), 0.0, 1e-6);
    ok &= nearly_equal("distance 1 deg latitude", distance_km({ 50.0, 10.0 }, { 51.0, 10.0 }), 111.195, 0.01);
    ok &= nearly_equal("distance Munich-Berlin", distance_km({ 48.1374, 11.5755 }, { 52.5200, 13.4050 }), 504.4, 1.0);
  }

  // not enough transmitters
  {
    const SGeoPos rx{ 50.0, 10.0 };
    ok &= check("empty input invalid", !estimate({}).valid);
    ok &= check("two transmitters invalid", !estimate({ make_tx(rx, { 50.3, 10.0 }, 10.0f, 3.0), make_tx(rx, { 49.7, 10.0 }, 10.0f, 3.0) }).valid);
  }

  // receiver within a group of transmitters with different powers
  {
    const SGeoPos rx{ 50.1, 10.2 };
    const std::vector<STxInput> txVec{ make_tx(rx, { 50.6, 10.0 }, 10.0f, 3.0),
                                       make_tx(rx, { 49.6, 9.5 }, 2.0f, 3.0),
                                       make_tx(rx, { 49.8, 10.9 }, 20.0f, 3.0),
                                       make_tx(rx, { 50.4, 11.0 }, 1.0f, 3.0),
                                       make_tx(rx, { 49.9, 9.6 }, 5.0f, 3.0) };
    const SRxEstimate e = estimate(txVec);
    ok &= near_pos("inside group position", e, rx, 1.5);
    ok &= check("inside group uses all", e.numUsed == 5);
    ok &= nearly_equal("inside group path loss exponent", e.pathLossExp, 3.0, 0.1);
    ok &= check("inside group small rms", e.levelRms_dB < 0.5f);
  }

  // all transmitters south of the receiver: the estimate has to be outside of the transmitter group
  const SGeoPos rxNorth{ 51.0, 10.0 };
  const std::vector<SGeoPos> southTxPos{ { 50.7, 9.6 }, { 50.6, 10.5 }, { 50.4, 9.9 }, { 50.3, 10.8 }, { 50.2, 9.2 }, { 50.1, 10.3 }, { 50.5, 9.1 } };
  const f32 southTxPower[] = { 5.0f, 10.0f, 2.0f, 20.0f, 10.0f, 5.0f, 1.0f };
  {
    std::vector<STxInput> txVec;
    for (usize i = 0; i < southTxPos.size(); ++i)
    {
      txVec.push_back(make_tx(rxNorth, southTxPos[i], southTxPower[i], 3.0));
    }
    const SRxEstimate e = estimate(txVec);
    ok &= near_pos("all south position", e, rxNorth, 3.0);
    ok &= check("all south is north of all transmitters", e.pos.lat > 50.8);
  }

  // other real path loss exponent with all transmitters on one side: exponent and distance can hardly be distinguished,
  // so the prior exponent is taken and the deviation has to be covered by the uncertainty
  {
    std::vector<STxInput> txVec;
    for (usize i = 0; i < southTxPos.size(); ++i)
    {
      txVec.push_back(make_tx(rxNorth, southTxPos[i], southTxPower[i], 3.5));
    }
    const SRxEstimate e = estimate(txVec);
    ok &= near_pos("other exponent one side position", e, rxNorth, 15.0);
    ok &= check("other exponent one side within uncertainty", distance_km(e.pos, rxNorth) <= e.radius_km);
  }

  // other real path loss exponent with transmitters around the receiver: position and exponent are strongly coupled, so the
  // prior keeps the exponent stable, the position deviation remains small
  {
    const SGeoPos rx{ 50.1, 10.2 };
    const std::vector<STxInput> txVec{ make_tx(rx, { 50.6, 10.0 }, 10.0f, 3.5),
                                       make_tx(rx, { 49.6, 9.5 }, 2.0f, 3.5),
                                       make_tx(rx, { 49.8, 10.9 }, 20.0f, 3.5),
                                       make_tx(rx, { 50.4, 11.0 }, 1.0f, 3.5),
                                       make_tx(rx, { 50.15, 10.3 }, 1.0f, 3.5),
                                       make_tx(rx, { 49.9, 9.6 }, 5.0f, 3.5) };
    const SRxEstimate e = estimate(txVec);
    ok &= near_pos("other exponent around position", e, rx, 3.0);
    ok &= check("other exponent around within uncertainty", distance_km(e.pos, rx) <= e.radius_km);
  }

  // level deviations as due to terrain: estimate gets worse, but is still north and within the uncertainty
  {
    const f64 offsets_dB[] = { 3.0, -4.0, 2.0, -3.0, 5.0, -2.0, -1.0 };
    std::vector<STxInput> txVec;
    for (usize i = 0; i < southTxPos.size(); ++i)
    {
      txVec.push_back(make_tx(rxNorth, southTxPos[i], southTxPower[i], 3.0, offsets_dB[i]));
    }
    const SRxEstimate e = estimate(txVec);
    ok &= near_pos("terrain position", e, rxNorth, 30.0);
    ok &= check("terrain within uncertainty", distance_km(e.pos, rxNorth) <= e.radius_km);
    ok &= check("terrain rms visible", e.levelRms_dB > 1.0f);
    ok &= check("terrain is north of most transmitters", e.pos.lat > 50.6);
  }

  // the ERP is taken into account: changing the power and the level of a transmitter consistently gives the same result
  {
    const SGeoPos rx{ 50.1, 10.2 };
    std::vector<STxInput> txVec{ make_tx(rx, { 50.6, 10.0 }, 10.0f, 3.0),
                                 make_tx(rx, { 49.6, 9.5 }, 10.0f, 3.0),
                                 make_tx(rx, { 49.8, 10.9 }, 10.0f, 3.0) };
    const SRxEstimate e1 = estimate(txVec);
    txVec[0].power_kW *= 10.0f;
    txVec[0].strength_dB += 10.0f;
    const SRxEstimate e2 = estimate(txVec);
    ok &= check("ERP consistent", e1.valid && e2.valid && distance_km(e1.pos, e2.pos) < 0.1);
  }

  // only the strongest transmitters are used
  {
    const SGeoPos rx{ 50.0, 10.0 };
    std::vector<STxInput> txVec;
    for (i32 i = 0; i < 20; ++i)
    {
      const f64 angle = i * 2.0 * std::numbers::pi / 20.0;
      txVec.push_back(make_tx(rx, { 50.0 + 0.5 * std::sin(angle), 10.0 + 0.7 * std::cos(angle) }, 1.0f + (f32)i, 3.0));
    }
    const SRxEstimate e = estimate(txVec);
    ok &= check("max used transmitters", e.numUsed == (i32)cMaxUsedTx);
    ok &= near_pos("max used position", e, rx, 1.5);
  }

  // horizon of mountain transmitters: the low antenna height above ground would give a too small horizon,
  // the height above the lowest transmitter site has to be used
  {
    const SGeoPos rx{ 48.6, 11.5 };
    const std::vector<STxInput> txVec{ make_tx(rx, { 47.6, 11.0 }, 10.0f, 3.0, 0.0, 20, 1700),
                                       make_tx(rx, { 47.7, 12.0 }, 10.0f, 3.0, 0.0, 30, 1800),
                                       make_tx(rx, { 47.6, 11.8 }, 5.0f, 3.0, 0.0, 25, 1600),
                                       make_tx(rx, { 47.8, 11.4 }, 5.0f, 3.0, 0.0, 300, 700) };
    ok &= check("mountain horizon larger", horizon_radius_km(1700 + 20 - 700) > 3.0 * horizon_radius_km(20));
    ok &= near_pos("mountain horizon position", estimate(txVec), rx, 3.0);
  }

  // real data of channel 07A received in Munich: the levels do not follow the distance (mountain transmitters with
  // line of sight are much too strong), so the estimate is wrong, but the uncertainty has to cover the real position
  {
    const SGeoPos rx{ 48.115, 11.523 };
    const std::vector<STxInput> txVec{ { { 47.6616, 11.7941 },  -0.4f,  1.0f, 23, 1620 },
                                       { { 47.7038, 12.0129 },  -4.7f, 10.0f, 41, 1828 },
                                       { { 47.5861, 11.1029 },  -5.1f,  5.0f, 26, 1673 },
                                       { { 47.8011, 11.0246 },  -9.5f, 10.0f, 66,  936 },
                                       { { 47.6070, 11.3162 }, -17.7f,  5.0f, 15, 1620 },
                                       { { 47.7230, 13.0088 }, -18.2f,  5.0f, 25, 1755 },
                                       { { 47.8418, 12.6536 }, -23.9f, 10.0f, 69,  772 },
                                       { { 47.7498, 11.5745 }, -30.2f,  1.0f, 56,  729 } };
    const SRxEstimate e = estimate(txVec);
    std::printf("07A: estimate %.4f / %.4f, deviation %.1f km, radius %.1f km, n %.2f, rms %.1f dB\n",
                e.pos.lat, e.pos.lon, distance_km(e.pos, rx), e.radius_km, e.pathLossExp, e.levelRms_dB);
    ok &= check("07A valid", e.valid);
    ok &= check("07A large deviation is visible as rms", e.levelRms_dB > 6.0f);
    ok &= check("07A uncertainty covers real position", distance_km(e.pos, rx) <= e.radius_km);
    ok &= check("07A real position within area", area_weight_at(e.area, rx) > 0.0f);
  }

  // delays: the levels are useless (all equal), but the delays give the position. The common phase offset, the wrapping of
  // the phases at 360 degree and small unknown transmitter delays must not matter.
  {
    const SGeoPos rx{ 50.1, 10.2 };
    const std::vector<SGeoPos> txPos{ { 50.6, 10.0 }, { 49.6, 9.5 }, { 49.8, 10.9 }, { 50.4, 11.0 }, { 49.9, 9.6 } };
    const f64 txDelay_km[] = { 0.0, 3.0, -2.0, 1.0, -3.0 };
    const auto make_vec = [&](const f64 iPhaseOffset_deg, const bool iWithDelay)
    {
      std::vector<STxInput> txVec;
      for (usize i = 0; i < txPos.size(); ++i)
      {
        STxInput tx{ txPos[i], -10.0f, 10.0f, 500, 0 };
        const f64 phase = (distance_km(rx, txPos[i]) + (iWithDelay ? txDelay_km[i] : 0.0)) * 360.0 / cDelayPeriod_km + iPhaseOffset_deg;
        tx.phase_deg = (f32)std::remainder(phase, 360.0);
        txVec.push_back(tx);
      }
      return txVec;
    };
    const SRxEstimate e1 = estimate(make_vec(0.0, false));
    const SRxEstimate e2 = estimate(make_vec(150.0, false)); // the phases wrap around +/-180 degree
    ok &= near_pos("delay position", e1, rx, 6.0);
    ok &= check("delay number", e1.numDelays == (i32)txPos.size());
    ok &= check("delay independent of phase offset", e2.valid && distance_km(e1.pos, e2.pos) < 0.5);
    ok &= near_pos("transmitter delays position", estimate(make_vec(0.0, true)), rx, 10.0);
  }

  // a single delay contains no information
  {
    const SGeoPos rx{ 50.1, 10.2 };
    std::vector<STxInput> txVec{ make_tx(rx, { 50.6, 10.0 }, 10.0f, 3.0), make_tx(rx, { 49.6, 9.5 }, 2.0f, 3.0), make_tx(rx, { 49.8, 10.9 }, 20.0f, 3.0) };
    const SRxEstimate e1 = estimate(txVec);
    txVec[0].phase_deg = 100.0f;
    const SRxEstimate e2 = estimate(txVec);
    ok &= check("single delay ignored", e2.numDelays == 0 && distance_km(e1.pos, e2.pos) < 0.1);
  }

  // real data of channel 05C received in Munich: the delays improve the estimate clearly (Olympiaturm is delayed by about
  // 100 us compared to the mountain transmitters)
  {
    const SGeoPos rx{ 48.112, 11.530 };
    std::vector<STxInput> txVec{ { { 48.1744, 11.5538 }, -1.8f, 10.0f, 272, 511, 36.5f },
                                 { { 47.5861, 11.1029 }, -16.5f, 5.0f, 26, 1673, 71.4f },
                                 { { 47.7037, 12.0129 }, -23.8f, 2.0f, 41, 1828, 60.6f },
                                 { { 47.6070, 11.3162 }, -28.7f, 5.0f, 15, 1620, 66.4f } };
    const SRxEstimate e = estimate(txVec, 36.0f);
    for (STxInput& tx : txVec)
    {
      tx.phase_deg.reset();
    }
    const SRxEstimate eLevel = estimate(txVec);
    std::printf("05C: deviation %.1f km (levels only %.1f km), radius %.1f km, delay rms %.1f km\n",
                distance_km(e.pos, rx), distance_km(eLevel.pos, rx), e.radius_km, e.delayRms_km);
    ok &= near_pos("05C position", e, rx, 15.0);
    ok &= check("05C better than levels only", distance_km(e.pos, rx) < distance_km(eLevel.pos, rx));
    ok &= check("05C within uncertainty", distance_km(e.pos, rx) <= e.radius_km);
  }

  // real data of channel 07A received in Munich, another recording as above, but with the delays: the delays fit within about 2 km
  {
    const SGeoPos rx{ 48.112, 11.530 };
    const std::vector<STxInput> txVec{ { { 47.6616, 11.7941 }, -0.4f, 1.0f, 23, 1620, 36.7f }, // Tegernseer Tal/Wallberg
                                 { { 47.7037, 12.0129 }, -2.9f, 10.0f, 41, 1828, 42.5f }, // Wendelstein
                                 { { 47.5861, 11.1029 }, -4.0f, 5.0f, 26, 1673, 52.6f }, // Oberammergau/Laber
                                 { { 47.8011, 11.0246 }, -9.6f, 10.0f, 66, 936, 34.0f }, // Hohenpeißenberg
                                 { { 47.7230, 13.0088 }, -17.0f, 5.0f, 25, 1755, 115.0f }, // Untersberg [AUT]
                                 { { 47.6070, 11.3162 }, -18.5f, 5.0f, 15, 1620, 44.3f } }; // Herzogstand/Fahrenbergkopf/BR
    const SRxEstimate e = estimate(txVec, 24.0f);
    std::printf("07A with delays: deviation %.1f km, radius %.1f km, delay rms %.1f km\n", distance_km(e.pos, rx), e.radius_km, e.delayRms_km);
    ok &= near_pos("07A with delays position", e, rx, 12.0);
    ok &= check("07A with delays within uncertainty", distance_km(e.pos, rx) <= e.radius_km);
  }

  // real data of a Dutch channel 11C received near Westerstede: tropospheric propagation, all transmitters on one side in
  // 105 .. 195 km distance, and single transmitters are delayed (Lelystad by about -30 km)
  for (const std::vector<STxInput>& txVec : {
         std::vector<STxInput>{ { { 52.4887, 6.1432 }, -0.5f, 3.2f, 130, 1, 36.1f }, // Zwolle/NOVEC mast
                                 { { 52.9085, 5.0583 }, -3.0f, 4.0f, 175, -3, 100.4f }, // Wieringerwerf/NOVEC mast
                                 { { 52.9028, 6.4036 }, -5.9f, 10.0f, 254, 12, -6.2f }, // Hoogersmilde/Cellnex toren
                                 { { 52.2369, 6.4416 }, -6.6f, 6.3f, 142, 12, 59.9f }, // Markelo/Cellnex toren
                                 { { 53.0846, 5.7916 }, -9.1f, 3.2f, 132, 0, 23.0f }, // Jirnsum/NOVEC mast
                                 { { 52.5262, 5.4378 }, -9.9f, 10.0f, 130, 2, 46.0f }, // Lelystad/Cellnex toren
                                 { { 53.4492, 5.6257 }, -11.7f, 1.0f, 52, 9, 56.7f } }, // Hollum/Vuurtoren Bornrif
         std::vector<STxInput>{ { { 52.4887, 6.1432 }, -0.2f, 3.2f, 130, 1, 36.9f }, // Zwolle/NOVEC mast
                                 { { 52.9085, 5.0583 }, -2.2f, 4.0f, 175, -3, 100.2f }, // Wieringerwerf/NOVEC mast
                                 { { 52.9028, 6.4036 }, -4.4f, 10.0f, 254, 12, -8.7f }, // Hoogersmilde/Cellnex toren
                                 { { 52.2369, 6.4416 }, -4.6f, 6.3f, 142, 12, 59.7f }, // Markelo/Cellnex toren
                                 { { 52.5262, 5.4378 }, -8.0f, 10.0f, 130, 2, 36.5f } } // Lelystad/Cellnex toren
       })
  {
    const SGeoPos rx{ 53.256, 7.927 };
    const SRxEstimate e = estimate(txVec, 12.0f);
    std::printf("11C Westerstede: deviation %.1f km, radius %.1f km, delay rms %.1f km\n", distance_km(e.pos, rx), e.radius_km, e.delayRms_km);
    ok &= near_pos("11C Westerstede position", e, rx, 60.0);
    ok &= check("11C Westerstede is east of all transmitters", e.pos.lon > 6.8);
    ok &= check("11C Westerstede within uncertainty", distance_km(e.pos, rx) <= e.radius_km);
  }

  // real data of channel 11D received in Munich: the delay of 4-1 (Oberfrauenwald, 170 km away) does not fit to its position by
  // about 130 km. It is isolated from the other transmitters and has to be ignored.
  for (const std::vector<STxInput>& txVec : {
         std::vector<STxInput>{
           { { 48.1744, 11.5538 }, -1.2f, 10.0f, 272, 511, 17.7f }, // 2-8 München/Olympiaturm
           { { 48.2507, 11.7509 }, -19.4f, 10.0f, 168, 482, 40.7f }, // 2-7 München/Ismaning
           { { 47.8011, 11.0246 }, -20.2f, 10.0f, 66, 936, 77.6f }, // 1-3 Hohenpeißenberg
           { { 48.6846, 13.6585 }, -22.1f, 6.3f, 22, 945, 55.4f }, // 4-1 Oberfrauenwald
           { { 47.6616, 11.7941 }, -23.8f, 1.0f, 23, 1620, 41.9f } // 1-19 Tegernseer Tal/Wallberg }
         },
         std::vector<STxInput>{
           { { 48.1744, 11.5538 }, -1.5f, 10.0f, 272, 511, 35.8f }, // 2-8 München/Olympiaturm
           { { 48.2507, 11.7509 }, -16.0f, 10.0f, 168, 482, 65.1f }, // 2-7 München/Ismaning
           { { 47.8011, 11.0246 }, -19.4f, 10.0f, 66, 936, 90.6f }, // 1-3 Hohenpeißenberg
           { { 47.5861, 11.1029 }, -20.7f, 5.0f, 26, 1673, 92.0f }, // 1-17 Oberammergau/Laber
           { { 48.6846, 13.6585 }, -22.0f, 6.3f, 22, 945, 69.0f }, // 4-1 Oberfrauenwald
           { { 47.6616, 11.7941 }, -23.0f, 1.0f, 23, 1620, 61.8f } // 1-19 Tegernseer Tal/Wallberg }
         }
       })
  {
    const SGeoPos rx{ 48.112, 11.530 };
    const SRxEstimate e = estimate(txVec, 22.0f);
    std::printf("11D Munich: deviation %.1f km, radius %.1f km\n", distance_km(e.pos, rx), e.radius_km);
    ok &= near_pos("11D position", e, rx, 30.0);
    ok &= check("11D Oberfrauenwald ignored", e.ignoredIdx.has_value() && txVec[*e.ignoredIdx].pos.lon > 13.0);
    ok &= check("11D number of used transmitters", e.numUsed == (i32)txVec.size() - 1);
  }

  // an isolated transmitter which fits to the others must not be ignored
  {
    const SGeoPos rx{ 50.1, 10.2 };
    const std::vector<SGeoPos> txPos{ { 50.4, 10.0 }, { 49.9, 9.8 }, { 49.8, 10.5 }, { 50.3, 10.7 }, { 51.5, 10.3 } };
    std::vector<STxInput> txVec;
    for (const SGeoPos& pos : txPos)
    {
      txVec.push_back(make_tx(rx, pos, 10.0f, 3.0));
      txVec.back().phase_deg = (f32)std::remainder(distance_km(rx, pos) * 360.0 / cDelayPeriod_km, 360.0);
    }
    const SRxEstimate e = estimate(txVec);
    ok &= check("fitting isolated transmitter used", !e.ignoredIdx.has_value() && e.numUsed == (i32)txVec.size());
    ok &= near_pos("fitting isolated transmitter position", e, rx, 5.0);
  }

  // real data of channel 8D received in Madrid: with 3 transmitters the delays fit nearly equally well along a line far to the east,
  // but due to the high SNR the receiver has to be near the transmitters (power and height are missing in the database)
  {
    const SGeoPos madrid{ 40.42, -3.70 };
    const std::vector<STxInput> txVec{ { { 40.4695, -3.6405 }, -1.2f, 0.0f, 0, 0, 36.9f },     // 28-3 Hortaleza
                                       { { 40.7139, -4.1394 }, -3.7f, 0.0f, 0, 0, 75.0f },     // 28-1 Alto de los Leones
                                       { { 40.3686, -3.7478 }, -12.1f, 0.0f, 0, 660, 43.0f } }; // 28-2 Carabanchel
    const SRxEstimate eLowSnr = estimate(txVec, 8.0f);
    const SRxEstimate e = estimate(txVec, 23.0f);
    std::printf("8D Madrid: distance to the city center %.1f km (low SNR %.1f km), estimate %.4f / %.4f, radius %.1f km\n",
                distance_km(e.pos, madrid), distance_km(eLowSnr.pos, madrid), e.pos.lat, e.pos.lon, e.radius_km);
    ok &= near_pos("8D Madrid position", e, madrid, 50.0);
    ok &= check("8D Madrid high SNR reduces the uncertainty", e.radius_km < 0.8f * eLowSnr.radius_km);
  }

  // real data of the Belgian channel 10D: the uncertainty area is long and must not be cut off at the border of the search grid,
  // also if the measured phases vary a bit
  for (const f32 phaseOffset : { -12.0f, 0.0f, 12.0f })
  {
    const std::vector<STxInput> txVec{ { { 51.1708, 4.1361 }, -4.1f, 2.5f, 15, 62, 12.0f + phaseOffset }, // 5-8 Sint-Niklaas
                                       { { 51.2254, 4.3822 }, -1.2f, 4.6f, 0, 20, 26.5f },                // 5-14 Antwerpen
                                       { { 51.3440, 4.9850 }, -4.5f, 2.4f, 27, 59, -17.0f },              // 6-13 Oud-Turnhout
                                       { { 50.8150, 5.2206 }, -4.2f, 2.0f, 55, 89, -35.2f } };            // 6-16 Sint-Truiden
    const SRxEstimate e = estimate(txVec, 15.5f);
    ok &= check("10D valid", e.valid && area_weight_at(e.area, e.pos) > 0.7f);
    ok &= check("10D area not cut off", area_border_weight(e.area) == 0.0f);
  }

  // long-distance reception (tropospheric propagation) with all transmitters on one side, far beyond the radio horizon and with
  // equal levels: the position has not to be pulled into the transmitter group (simulated phases)
  {
    const SGeoPos rx{ 53.256, 7.927 };
    std::vector<STxInput> txVec{ { { 53.1412, 6.7575 }, -3.0f,  4.0f,  92, 2 },
                                 { { 52.9028, 6.4036 }, -3.0f, 10.0f, 254, 12 },
                                 { { 53.0846, 5.7916 }, -3.0f,  3.2f, 132, 0 },
                                 { { 52.9085, 5.0583 }, -3.0f,  4.0f, 175, -3 },
                                 { { 52.5262, 5.4378 }, -3.0f, 10.0f, 130, 2 },
                                 { { 52.4887, 6.1432 }, -3.0f, 3.2f, 130, 1 } };
    for (STxInput& tx : txVec)
    {
      tx.phase_deg = (f32)std::remainder(distance_km(rx, tx.pos) * 360.0 / cDelayPeriod_km, 360.0);
    }
    const SRxEstimate e = estimate(txVec);
    std::printf("11C long distance: deviation %.1f km, radius %.1f km\n", distance_km(e.pos, rx), e.radius_km);
    ok &= near_pos("long distance position", e, rx, 30.0);
    ok &= check("long distance is east of all transmitters", e.pos.lon > 7.0);
  }

  // uncertainty area grid: weight about 1 at the estimate, decreasing outwards, 0 far away
  {
    const SGeoPos rx{ 50.1, 10.2 };
    const std::vector<STxInput> txVec{ make_tx(rx, { 50.6, 10.0 }, 10.0f, 3.0, 2.0),
                                       make_tx(rx, { 49.6, 9.5 }, 2.0f, 3.0, -3.0),
                                       make_tx(rx, { 49.8, 10.9 }, 20.0f, 3.0, 1.0),
                                       make_tx(rx, { 50.4, 11.0 }, 1.0f, 3.0, -1.0),
                                       make_tx(rx, { 49.9, 9.6 }, 5.0f, 3.0, 2.0) };
    const SRxEstimate e = estimate(txVec);
    const SAreaGrid& a = e.area;
    ok &= check("area grid size", a.numLat > 10 && a.numLon > 10 && a.weight.size() == (usize)a.numLat * (usize)a.numLon);
    ok &= check("area weight at estimate", area_weight_at(a, e.pos) > 0.7f);
    ok &= check("area weight at real position", area_weight_at(a, rx) > 0.0f);
    ok &= check("area weight far away", area_weight_at(a, { e.pos.lat + 5.0, e.pos.lon }) == 0.0f);
    f32 maxWeight = 0.0f;
    for (const f32 w : a.weight)
    {
      maxWeight = std::max(maxWeight, w);
    }
    ok &= check("area max weight", maxWeight <= 1.0f && maxWeight > 0.9f);
  }

  // missing power and height values from the database
  {
    const SRxEstimate e = estimate({ { { 50.0, 10.0 }, -6.0f, 0.0f, 0, 0 }, { { 50.0, 10.5 }, -8.0f, 0.0f, 0, 0 }, { { 50.3, 10.2 }, -9.0f, 0.0f, 0, 0 } });
    ok &= check("missing values valid", e.valid);
    ok &= check("missing values finite", std::isfinite(e.pos.lat) && std::isfinite(e.pos.lon) && std::isfinite(e.radius_km));
  }

  if (ok)
  {
    std::printf("rx_position_estimator_test passed\n");
  }
  return ok ? 0 : 1;
}
