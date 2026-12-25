#include "fm_service_linking.h"

#include <cstdio>
#include <initializer_list>
#include <utility>
#include <vector>

namespace
{
constexpr u16 cSId = 0xD3A1;
constexpr u8 cIdLQ_DabSId = 0;
constexpr u8 cIdLQ_RdsPi = 1;
constexpr u8 cIdLQ_Drm = 3;
constexpr u8 cFmWithRds = 0b1000;

bool check(const char* const iName, const bool iCondition)
{
  if (iCondition)
  {
    return true;
  }
  std::fprintf(stderr, "%s failed\n", iName);
  return false;
}

// builds a FIG field with one bit per element
class Bits
{
public:
  Bits& add(const u32 iValue, const i32 iNumBits)
  {
    for (i32 bit = iNumBits - 1; bit >= 0; --bit)
    {
      mBits.push_back((iValue >> bit) & 1);
    }
    return *this;
  }

  Bits& append(const Bits& iOther)
  {
    mBits.insert(mBits.end(), iOther.mBits.begin(), iOther.mBits.end());
    return *this;
  }

  // the last iNumBits are not visible for the decoder
  std::span<const u8> get(const i32 iNumBits = 0) const { return std::span<const u8>(mBits.data(), mBits.size() - iNumBits); }

private:
  std::vector<u8> mBits;
};

struct SLink
{
  bool isActive = true;
  bool isHard = true;
  bool isInternational = false;
  u16 LSN = 0x123;
};

Bits make_short_link(const SLink& iLink)
{
  return Bits().add(0, 1).add(iLink.isActive, 1).add(iLink.isHard, 1).add(iLink.isInternational, 1).add(iLink.LSN, 12);
}

Bits make_link(const SLink& iLink, const u8 iIdLQ, const std::initializer_list<u16> iIds)
{
  Bits bits;
  bits.add(1, 1).add(iLink.isActive, 1).add(iLink.isHard, 1).add(iLink.isInternational, 1).add(iLink.LSN, 12);
  bits.add(0, 1).add(iIdLQ, 2).add(0, 1).add((u32)iIds.size(), 4);
  for (const u16 id : iIds)
  {
    if (iLink.isInternational)
    {
      bits.add(0xE0, 8); // ECC
    }
    bits.add(id, 16);
  }
  return bits;
}

Bits make_freq_info(const u16 iId, const u8 iRandM, const std::initializer_list<u8> iFreqList)
{
  Bits bits;
  bits.add(iId, 16).add(iRandM, 4).add(0, 1).add((u32)iFreqList.size(), 3);
  for (const u8 freq : iFreqList)
  {
    bits.add(freq, 8);
  }
  return bits;
}

Bits make_freq_info_list(const std::initializer_list<Bits> iFreqInfos, const u16 iRfa = 0)
{
  Bits content;
  for (const Bits& freqInfo : iFreqInfos)
  {
    content.append(freqInfo);
  }
  return Bits().add(iRfa, 11).add((u32)content.get().size() / 8, 5).append(content);
}

Bits make_fm(const u16 iPiCode, const std::initializer_list<u8> iFreqList)
{
  return make_freq_info_list({ make_freq_info(iPiCode, cFmWithRds, iFreqList) });
}

bool has_fm(const FmServiceLinking& iFsl, const std::vector<i32>& iFrequencies_kHz, const u32 iSId = cSId)
{
  const SFmInfo fmInfo = iFsl.get_fm_info(iSId);
  return fmInfo.isOnFm && fmInfo.frequencies_kHz == iFrequencies_kHz;
}

bool has_no_fm(const FmServiceLinking& iFsl, const u32 iSId = cSId)
{
  const SFmInfo fmInfo = iFsl.get_fm_info(iSId);
  return !fmInfo.isOnFm && fmInfo.frequencies_kHz.empty();
}

bool test_frequencies()
{
  bool ok = true;
  FmServiceLinking fsl;
  ok &= check("no data", has_no_fm(fsl));

  ok &= check("new frequencies", fsl.process_Fig0s21(make_fm(cSId, { 146, 18 }).get(), 1));
  ok &= check("implicit link, sorted", has_fm(fsl, { 89300, 102100 }));
  ok &= check("repetition is no change", !fsl.process_Fig0s21(make_fm(cSId, { 146, 18 }).get(), 1));
  ok &= check("other service", has_no_fm(fsl, 0xD3A2));
  ok &= check("32 bit SId", has_no_fm(fsl, 0xE0D0D3A1));

  ok &= check("continuation", fsl.process_Fig0s21(make_fm(cSId, { 83 }).get(), 1));
  ok &= check("continuation adds", has_fm(fsl, { 89300, 95800, 102100 }));

  ok &= check("CEI of another key", !fsl.process_Fig0s21(make_fm(cSId, {}).get(), 0));
  ok &= check("CEI", fsl.process_Fig0s21(make_fm(cSId, {}).get(), 1));
  ok &= check("CEI deletes", has_no_fm(fsl));
  ok &= check("repeated CEI is no change", !fsl.process_Fig0s21(make_fm(cSId, {}).get(), 1));

  ok &= check("range limits", fsl.process_Fig0s21(make_fm(cSId, { 0, 1, 204, 205, 255 }).get(), 1));
  ok &= check("only valid codes", has_fm(fsl, { 87600, 107900 }));

  fsl.reset();
  ok &= check("reset", has_no_fm(fsl));

  // other modulations have to be skipped by their length, also a second list with another Rfa follows
  Bits bits = make_freq_info_list({ make_freq_info(0x10BC, 0b0000, { 1, 2, 3 }), make_freq_info(cSId, cFmWithRds, { 10 }), make_freq_info(cSId, 0b0110, { 20, 30, 40 }) });
  bits.append(make_freq_info_list({ make_freq_info(cSId, cFmWithRds, { 50 }) }, 5));
  ok &= check("mixed list", fsl.process_Fig0s21(bits.get(), 1));
  ok &= check("mixed list content", has_fm(fsl, { 88500, 92500 }));

  fsl.reset();
  ok &= check("truncated list", !fsl.process_Fig0s21(make_fm(cSId, { 10, 20 }).get(8), 1));
  ok &= check("truncated header", !fsl.process_Fig0s21(make_fm(cSId, {}).get(30), 1));
  ok &= check("empty field", !fsl.process_Fig0s21({}, 1));
  ok &= check("truncated ignored", has_no_fm(fsl));

  // the frequency list exceeds the FI list, but not the FIG
  const Bits wrongLength = Bits().add(0, 11).add(4, 5).add(cSId, 16).add(cFmWithRds, 4).add(0, 1).add(3, 3).add(0x0A0B0C, 24);
  ok &= check("wrong frequency list length", !fsl.process_Fig0s21(wrongLength.get(), 1));
  return ok;
}

bool test_links()
{
  bool ok = true;
  const SLink link;
  FmServiceLinking fsl;
  fsl.process_Fig0s21(make_fm(cSId, { 10 }).get(), 1);
  fsl.process_Fig0s21(make_fm(0xD301, { 20 }).get(), 1);
  fsl.process_Fig0s21(make_fm(0xD302, { 30 }).get(), 1);

  // the first Id at the start of the database is the SId of the key service despite of the IdLQ
  ok &= check("explicit link", fsl.process_Fig0s6(make_link(link, cIdLQ_RdsPi, { cSId, 0xD301 }).get(), 0, 0, 0));
  ok &= check("explicit link replaces implicit link", has_fm(fsl, { 89500 }));
  ok &= check("link repetition is no change", !fsl.process_Fig0s6(make_link(link, cIdLQ_RdsPi, { cSId, 0xD301 }).get(), 0, 0, 0));
  ok &= check("PI-code is no SId", has_fm(fsl, { 89500 }, 0xD301));

  ok &= check("link continuation", fsl.process_Fig0s6(make_link(link, cIdLQ_RdsPi, { 0xD302 }).get(), 1, 0, 0));
  ok &= check("link continuation adds", has_fm(fsl, { 89500, 90500 }));

  ok &= check("deactivation", fsl.process_Fig0s6(make_short_link({ .isActive = false }).get(), 1, 0, 0));
  ok &= check("inactive link is ignored", has_fm(fsl, { 88500 }));
  ok &= check("activation", fsl.process_Fig0s6(make_short_link(link).get(), 1, 0, 0));
  ok &= check("active again", has_fm(fsl, { 89500, 90500 }));

  ok &= check("link CEI", fsl.process_Fig0s6(make_short_link(link).get(), 0, 0, 0));
  ok &= check("link CEI deletes", has_fm(fsl, { 88500 }));
  ok &= check("CEI of unknown set", !fsl.process_Fig0s6(make_short_link(link).get(), 0, 0, 0));
  ok &= check("activation of unknown set", !fsl.process_Fig0s6(make_short_link(link).get(), 1, 0, 0));

  fsl.process_Fig0s6(make_link({ .isHard = false }, cIdLQ_RdsPi, { cSId, 0xD301 }).get(), 0, 0, 0);
  ok &= check("soft link is ignored", has_fm(fsl, { 88500 }));

  fsl.process_Fig0s6(make_link(link, cIdLQ_DabSId, { cSId, 0xD3A2 }).get(), 0, 0, 0);
  ok &= check("DAB only link keeps the implicit link", has_fm(fsl, { 88500 }));
  fsl.process_Fig0s6(make_link(link, cIdLQ_Drm, { 0xD301 }).get(), 1, 0, 0);
  ok &= check("DRM link keeps the implicit link", has_fm(fsl, { 88500 }));
  fsl.process_Fig0s6(make_link(link, cIdLQ_RdsPi, {}).get(), 1, 0, 0);
  ok &= check("dead link", has_no_fm(fsl) && has_no_fm(fsl, 0xD3A2));
  fsl.process_Fig0s6(make_link(link, cIdLQ_RdsPi, { 0xD302 }).get(), 1, 0, 0);
  ok &= check("second DAB service of the set", has_fm(fsl, { 90500 }, 0xD3A2));

  fsl.reset();
  fsl.process_Fig0s6(make_link(link, cIdLQ_RdsPi, { cSId, 0xD301 }).get(), 0, 0, 0);
  ok &= check("link without frequencies", has_fm(fsl, {}));

  fsl.reset();
  const Bits twoSets = make_link({ .isInternational = true, .LSN = 1 }, cIdLQ_RdsPi, { cSId, 0xD301 }).append(make_link({ .LSN = 2 }, cIdLQ_RdsPi, { 0xD3A2, 0xD302 }));
  fsl.process_Fig0s21(make_fm(0xD301, { 20 }).get(), 1);
  fsl.process_Fig0s21(make_fm(0xD302, { 30 }).get(), 1);
  ok &= check("two sets in one FIG", fsl.process_Fig0s6(twoSets.get(), 0, 0, 0));
  ok &= check("international set", has_fm(fsl, { 89500 }));
  ok &= check("set after the international set", has_fm(fsl, { 90500 }, 0xD3A2));

  fsl.reset();
  const Bits bits = make_link(link, cIdLQ_RdsPi, { cSId, 0xD301 });
  ok &= check("data service", !fsl.process_Fig0s6(bits.get(), 0, 0, 1));
  ok &= check("truncated Id list", !fsl.process_Fig0s6(bits.get(8), 0, 0, 0));
  ok &= check("missing Id list", !fsl.process_Fig0s6(bits.get(40), 0, 0, 0));
  ok &= check("empty link field", !fsl.process_Fig0s6({}, 0, 0, 0));
  ok &= check("invalid links ignored", has_no_fm(fsl));
  return ok;
}
}

int main()
{
  bool ok = test_frequencies();
  ok &= test_links();
  return ok ? 0 : 1;
}
