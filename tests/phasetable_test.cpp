/*
 * Test of the phase reference symbol table (PhaseTable, DAB mode I).
 *
 * Every carrier holds exactly one of 1, j, -1, -j (QPSK), DC and the unused carriers are exactly zero.
 * The checksums were taken from the former implementation (phase with cos/sin, linear search in the table).
 * The table has to be a compile time constant.
 */
#include "phasetable.h"

#include <cstdio>
#include <cstdlib>

static_assert(PhaseTable::mRefTable[0] == cf32(0, 0));
static_assert(PhaseTable::mRefTable[1] == cf32(0, -1)); // k = 1: h[0][0] + n = 3

namespace
{
class TestPrs : public PhaseTable
{
public:
  [[nodiscard]] cf32 get(const i32 iFftBin) const { return mRefTable[iFftBin]; }
};

// quadrant 0..3 of an exact QPSK value, -1 if it is not one
i32 quadrant_of(const cf32 iVal)
{
  if (iVal == cf32(1, 0)) { return 0; }
  if (iVal == cf32(0, 1)) { return 1; }
  if (iVal == cf32(-1, 0)) { return 2; }
  if (iVal == cf32(0, -1)) { return 3; }
  return -1;
}

bool check(const bool iOk, const char * const iText)
{
  std::printf("%s: %s\n", iOk ? "OK  " : "FAIL", iText);
  return iOk;
}
}

int main()
{
  const TestPrs prs;
  bool ok = true;

  bool unusedZero = (prs.get(0) == cf32(0, 0));
  for (i32 bin = cK / 2 + 1; bin < cTu - cK / 2; bin++)
  {
    unusedZero &= (prs.get(bin) == cf32(0, 0));
  }
  ok &= check(unusedZero, "DC and unused carriers are exactly zero");

  bool allQpsk = true;
  i64 sumQ = 0;
  i64 sumQk = 0;
  i64 sumQkk = 0;
  for (i32 k = -cK / 2; k <= cK / 2; k++)
  {
    if (k == 0)
    {
      continue;
    }
    const i32 q = quadrant_of(prs.get((k + cTu) % cTu));
    allQpsk &= (q >= 0);
    sumQ += q;
    sumQk += (i64)q * k;
    sumQkk += (i64)q * k * k;
  }
  ok &= check(allQpsk, "used carriers are exactly 1, j, -1 or -j");
  ok &= check(sumQ == 2352 && sumQk == 35632 && sumQkk == 460690256, "phases match the former implementation");

  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
