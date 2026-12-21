#include "rx_position_estimator.h"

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

// approximate distance in km (equirectangular, sufficient for the test distances)
f64 distance_km(const SGeoPos& iPos1, const SGeoPos& iPos2)
{
  const f64 kmPerDeg = 6371.0 * std::numbers::pi / 180.0;
  const f64 dy = (iPos2.lat - iPos1.lat) * kmPerDeg;
  const f64 dx = (iPos2.lon - iPos1.lon) * kmPerDeg * std::cos((iPos1.lat + iPos2.lat) / 2.0 * std::numbers::pi / 180.0);
  return std::hypot(dx, dy);
}
}

int main()
{
  bool ok = true;

  // not enough transmitters
  {
    ok &= check("empty input invalid", !estimate({}).valid);
    ok &= check("single transmitter invalid", !estimate({ { { 50.0, 10.0 }, 0.0f, 10.0f, 100 } }).valid);
  }

  // three equal transmitters around (50, 10): estimate in the centre
  const std::vector<STxInput> symmetric{ { { 50.50, 10.0 }, -3.0f, 10.0f, 300 },
                                         { { 49.75,  9.4 }, -3.0f, 10.0f, 300 },
                                         { { 49.75, 10.6 }, -3.0f, 10.0f, 300 } };
  {
    const SRxEstimate e = estimate(symmetric);
    ok &= check("symmetric valid", e.valid);
    ok &= check("symmetric uses 3 transmitters", e.numUsed == 3);
    ok &= nearly_equal("symmetric lat", e.pos.lat, 50.0, 1e-3);
    ok &= nearly_equal("symmetric lon", e.pos.lon, 10.0, 1e-3);
    ok &= check("symmetric radius within limits", e.radius_km >= (f32)cMinRadius_km && e.radius_km <= (f32)horizon_radius_km(300) + 0.1f);
  }

  // only the 3 strongest transmitters are used: a weak far away transmitter does not change the result
  {
    std::vector<STxInput> withWeak = symmetric;
    withWeak.push_back({ { 50.0, 20.0 }, -30.0f, 10.0f, 1000 });
    const SRxEstimate e = estimate(withWeak);
    ok &= check("weak 4th transmitter ignored, count", e.numUsed == 3);
    ok &= nearly_equal("weak 4th transmitter ignored, lat", e.pos.lat, 50.0, 1e-3);
    ok &= nearly_equal("weak 4th transmitter ignored, lon", e.pos.lon, 10.0, 1e-3);
  }

  // a much stronger transmitter pulls the estimate towards it
  {
    std::vector<STxInput> oneStrong = symmetric;
    oneStrong[0].strength_dB = 17.0f;
    const SRxEstimate e = estimate(oneStrong);
    ok &= check("strong transmitter valid", e.valid);
    ok &= check("strong transmitter pulls", distance_km(e.pos, oneStrong[0].pos) < 0.3 * distance_km({ 50.0, 10.0 }, oneStrong[0].pos));
  }

  // a high power transmitter pulls less than a low power transmitter with the same strength
  {
    std::vector<STxInput> highPower = symmetric;
    highPower[0].power_kW = 100.0f;
    const SRxEstimate e = estimate(highPower);
    ok &= check("high power transmitter pulls less", distance_km(e.pos, highPower[0].pos) > distance_km({ 50.0, 10.0 }, highPower[0].pos));
  }

  // the weighted centroid is outside the small horizon circle of the weak transmitter A, so it is pulled into it
  {
    const STxInput txA{ { 50.0, 10.0 }, -20.0f, 1.0f, 10 };
    const STxInput txB{ { 50.0, 11.0 }, 0.0f, 1.0f, 300 };
    const SRxEstimate e = estimate({ txA, txB });
    const f64 distA = distance_km(e.pos, txA.pos);
    const f64 distB = distance_km(e.pos, txB.pos);
    ok &= check("constraint valid", e.valid);
    ok &= check("constraint inside circle of A", distA <= horizon_radius_km(txA.height_m) + 0.5);
    ok &= check("constraint on border of circle of A", distA >= horizon_radius_km(txA.height_m) - 0.5);
    ok &= check("constraint inside circle of B", distB <= horizon_radius_km(txB.height_m) + 0.5);
    ok &= nearly_equal("constraint lat", e.pos.lat, 50.0, 1e-3);
  }

  // non intersecting horizon circles: fall back to the weighted centroid
  {
    const SRxEstimate e = estimate({ { { 50.0, 10.0 }, -6.0f, 1.0f, 10 }, { { 50.0, 13.0 }, -6.0f, 1.0f, 10 } });
    ok &= check("no intersection valid", e.valid);
    ok &= nearly_equal("no intersection lat", e.pos.lat, 50.0, 1e-3);
    ok &= nearly_equal("no intersection lon", e.pos.lon, 11.5, 1e-3);
    ok &= check("no intersection radius limited by horizon", e.radius_km <= (f32)horizon_radius_km(10) + 0.1f);
  }

  // missing power and height values from the database
  {
    const SRxEstimate e = estimate({ { { 50.0, 10.0 }, -6.0f, 0.0f, 0 }, { { 50.0, 10.5 }, -6.0f, 0.0f, 0 } });
    ok &= check("missing values valid", e.valid);
    ok &= check("missing values finite", std::isfinite(e.pos.lat) && std::isfinite(e.pos.lon) && std::isfinite(e.radius_km));
    ok &= nearly_equal("missing values lon", e.pos.lon, 10.25, 1e-3);
  }

  if (ok)
  {
    std::printf("rx_position_estimator_test passed\n");
  }
  return ok ? 0 : 1;
}
