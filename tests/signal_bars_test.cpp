#include "signal_bars.h"

#include <cstdio>

namespace
{
bool check(const char* const iName, const i32 iActual, const i32 iExpected)
{
  if (iActual == iExpected)
  {
    return true;
  }
  std::fprintf(stderr, "%s: got %d, expected %d\n", iName, iActual, iExpected);
  return false;
}
}

int main()
{
  bool ok = true;

  // without hysteresis influence (far away from the thresholds)
  ok &= check("very low SNR", SignalBars::calc_num_bars(0.0f, 0), 0);
  ok &= check("between 1st and 2nd threshold", SignalBars::calc_num_bars(5.5f, 0), 1);
  ok &= check("high SNR", SignalBars::calc_num_bars(30.0f, 0), 5);
  ok &= check("drop to low SNR", SignalBars::calc_num_bars(2.0f, 5), 0);

  // rising: the SNR must exceed the threshold by the hysteresis
  ok &= check("just above 3rd threshold", SignalBars::calc_num_bars(10.2f, 2), 2);
  ok &= check("clearly above 3rd threshold", SignalBars::calc_num_bars(10.6f, 2), 3);
  ok &= check("jump to 5 bars, just above 5th threshold", SignalBars::calc_num_bars(18.2f, 1), 4);

  // falling: the SNR must fall below the threshold by the hysteresis
  ok &= check("just below 3rd threshold", SignalBars::calc_num_bars(9.8f, 3), 3);
  ok &= check("clearly below 3rd threshold", SignalBars::calc_num_bars(9.4f, 3), 2);

  // unchanged
  ok &= check("stable in the middle", SignalBars::calc_num_bars(12.0f, 3), 3);

  // compile time evaluation
  static_assert(SignalBars::calc_num_bars(30.0f, 0) == SignalBars::cNumBars);

  if (!ok)
  {
    return 1;
  }
  std::printf("signal_bars_test passed\n");
  return 0;
}
