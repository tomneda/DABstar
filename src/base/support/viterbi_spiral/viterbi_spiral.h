#pragma once
/*
 *  Viterbi.h according to the SPIRAL project
 */
#include "dab_constants.h"

#define NUMSTATES 64

typedef struct
{
  u32 w[NUMSTATES / 32];
} decision_t;

class ViterbiSpiral
{
public:
  explicit ViterbiSpiral(const i32 iWordlength);
  virtual ~ViterbiSpiral();

  void deconvolve(const i16* const input, u8* const output, const i8 *known = nullptr);
  void calculate_BER(const i16* const input, u8* punctureTable,
                     u8 const* output, i32& bits, i32& errors);

private:
  i32 parity(i32);
  const i32 mFrameBits;
  decision_t* decisions = nullptr;
};

