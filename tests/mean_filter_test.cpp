/*
 * Test of the start weight of the mean filter (MeanFilterStartWeight), used for the noise power of the SNR.
 *
 * The filter has to show the plain average of the first values and has to continue with the final weight.
 */
#include "glob_defs.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace
{
bool check(const bool iOk, const char * const iText)
{
  std::printf("%s: %s\n", iOk ? "OK  " : "FAIL", iText);
  return iOk;
}

bool is_near(const f32 iA, const f32 iB)
{
  return std::abs(iA - iB) < 1e-4f;
}
}

int main()
{
  constexpr f32 cAlpha = 0.05f;
  bool ok = true;

  MeanFilterStartWeight weight(cAlpha);
  f32 mean = 0.0f;

  mean_filter(mean, 28.0f, weight.get_next());
  ok &= check(is_near(mean, 28.0f), "the first value is taken completely");

  mean_filter(mean, 20.0f, weight.get_next());
  mean_filter(mean, 27.0f, weight.get_next());
  ok &= check(is_near(mean, 25.0f), "the first values are plainly averaged");

  bool isFalling = true;
  for (i32 n = 4; n <= 20; ++n)
  {
    isFalling &= is_near(weight.get_next(), 1.0f / (f32)n);
  }
  ok &= check(isFalling, "the weight falls with 1/n");

  bool isFinal = true;
  for (i32 n = 21; n <= 1000; ++n)
  {
    isFinal &= (weight.get_next() == cAlpha);
  }
  ok &= check(isFinal, "the final weight is kept");

  weight.reset();
  ok &= check(weight.get_next() == 1.0f, "a reset starts again with the first value");

  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
