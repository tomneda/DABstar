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
#include "service_following.h"
#include "bit_extractors.h"

// Service linking information 8.1.15
bool ServiceFollowing::process_Fig0s6(const std::span<const u8>& iFieldBits, const u8 iCN_Flag, const u8 iOE_Flag, const u8 iPD_Flag)
{
  if (iPD_Flag != 0)
  {
    return false; // data services have no FM counterpart
  }

  constexpr i32 cLinkHeaderBits = 16;
  constexpr i32 cIdListHeaderBits = 8;
  constexpr u8 cIdLQ_DabSId = 0b00;
  constexpr u8 cIdLQ_RdsPi = 0b01;

  const u8* const d = iFieldBits.data();
  const i32 endOffset = (i32)iFieldBits.size();
  i32 offset = 0;
  bool isChanged = false;

  while (offset + cLinkHeaderBits <= endOffset)
  {
    const u8 idListFlag = getBits_1(d, offset);
    const bool isActive = getBits_1(d, offset + 1) != 0;
    const u8 isHardLink = getBits_1(d, offset + 2);
    const u8 isInternational = getBits_1(d, offset + 3);
    const u16 LSN = getBits(d, offset + 4, 12);
    offset += cLinkHeaderBits;

    const SLinkageSetKey key{ iOE_Flag, isHardLink, isInternational, LSN };

    if (idListFlag == 0) // short form
    {
      if (iCN_Flag == 0) // change event indication: the content of the linkage set will change, so collect it anew
      {
        isChanged |= mLinkageSets.erase(key) > 0;
      }
      else if (const auto it = mLinkageSets.find(key); it != mLinkageSets.end() && it->second.isActive != isActive)
      {
        it->second.isActive = isActive;
        isChanged = true;
      }
      continue;
    }

    if (offset + cIdListHeaderBits > endOffset)
    {
      break;
    }

    const u8 IdLQ = getBits_2(d, offset + 1);
    const i32 numIds = getBits_4(d, offset + 4);
    offset += cIdListHeaderBits;

    const i32 eccBits = (isInternational != 0 ? 8 : 0); // the ECC in front of each Id is not evaluated
    const i32 idBits = eccBits + 16;

    if (offset + numIds * idBits > endOffset)
    {
      break; // the list exceeds the FIG, so do not trust it
    }

    SLinkageSet& linkageSet = mLinkageSets[key];
    const SLinkageSet prevLinkageSet = linkageSet;
    linkageSet.isActive = isActive;
    linkageSet.hasPiCodeList |= (IdLQ == cIdLQ_RdsPi);

    for (i32 idx = 0; idx < numIds; ++idx)
    {
      const u16 id = getBits(d, offset + eccBits, 16);
      offset += idBits;

      // the first Id at the start of the database is always the SId of a DAB service (the "key service"), independent of IdLQ
      const bool isKeyService = (iCN_Flag == 0 && idx == 0);

      if (isKeyService || IdLQ == cIdLQ_DabSId)
      {
        linkageSet.SIds.insert(id);
      }
      else if (IdLQ == cIdLQ_RdsPi)
      {
        linkageSet.piCodes.insert(id);
      }
    }

    isChanged |= (linkageSet != prevLinkageSet);
  }

  return isChanged;
}

// Frequency information (FI) 8.1.8 (only FM and DAB are evaluated)
bool ServiceFollowing::process_Fig0s21(const std::span<const u8>& iFieldBits, const u8 iOE_Flag)
{
  constexpr i32 cFiListHeaderBits = 16;
  constexpr i32 cFiHeaderBits = 24;
  constexpr u8 cRandM_DabEnsemble = 0b0000;
  constexpr u8 cRandM_FmWithRds = 0b1000;
  constexpr i32 cDabFreqBytes = 3;
  constexpr u8 cMaxFmFreqCode = 204; // 107.9 MHz

  const u8* const d = iFieldBits.data();
  const i32 endOffset = (i32)iFieldBits.size();
  i32 offset = 0;
  bool isChanged = false;

  while (offset + cFiListHeaderBits <= endOffset)
  {
    const u16 rfa = getBits(d, offset, 11);
    const i32 fiListBits = getBits_5(d, offset + 11) * 8;
    offset += cFiListHeaderBits;

    if (offset + fiListBits > endOffset)
    {
      break; // the list exceeds the FIG, so do not trust it
    }

    const i32 fiListEnd = offset + fiListBits;

    while (offset + cFiHeaderBits <= fiListEnd)
    {
      const u16 id = getBits(d, offset, 16);
      const u8 RandM = getBits_4(d, offset + 16);
      const i32 freqListBytes = getBits_3(d, offset + 21);
      offset += cFiHeaderBits;

      if (offset + freqListBytes * 8 > fiListEnd)
      {
        break;
      }

      const bool isFm = (RandM == cRandM_FmWithRds);

      if (isFm || RandM == cRandM_DabEnsemble)
      {
        TFrequencyMap& frequencyMap = (isFm ? mFmFrequencies_kHz : mDabFrequencies_kHz);
        const SFrequencyKey key{ iOE_Flag, rfa, id };

        if (freqListBytes == 0) // change event indication: the frequencies will change, so collect them anew
        {
          isChanged |= frequencyMap.erase(key) > 0;
        }
        else if (isFm)
        {
          for (i32 idx = 0; idx < freqListBytes; ++idx)
          {
            const u8 freqCode = getBits_8(d, offset + idx * 8);

            if (freqCode >= 1 && freqCode <= cMaxFmFreqCode)
            {
              isChanged |= frequencyMap[key].insert(87500 + freqCode * 100).second;
            }
          }
        }
        else
        {
          for (i32 idx = 0; idx + cDabFreqBytes <= freqListBytes; idx += cDabFreqBytes)
          {
            const i32 freqCode = (i32)getLBits(d, offset + idx * 8 + 5, 19); // skip the control field

            if (freqCode > 0)
            {
              isChanged |= frequencyMap[key].insert(freqCode * 16).second;
            }
          }
        }
      }

      offset += freqListBytes * 8;
    }

    offset = fiListEnd;
  }

  return isChanged;
}

// OE services 8.1.10
bool ServiceFollowing::process_Fig0s24(const std::span<const u8>& iFieldBits, const u8 iOE_Flag, const u8 iPD_Flag)
{
  if (iPD_Flag != 0)
  {
    return false; // only programme services are of interest
  }

  constexpr i32 cHeaderBits = 24;
  constexpr i32 cEIdBits = 16;

  const u8* const d = iFieldBits.data();
  const i32 endOffset = (i32)iFieldBits.size();
  i32 offset = 0;
  bool isChanged = false;

  while (offset + cHeaderBits <= endOffset)
  {
    const SOeServiceKey key{ iOE_Flag, (u16)getBits(d, offset, 16) };
    const i32 numEIds = getBits_4(d, offset + 20);
    offset += cHeaderBits;

    if (offset + numEIds * cEIdBits > endOffset)
    {
      break; // the list exceeds the FIG, so do not trust it
    }

    if (numEIds == 0) // change event indication: the list will change, so collect it anew
    {
      isChanged |= mOeServiceEIds.erase(key) > 0;
    }

    for (i32 idx = 0; idx < numEIds; ++idx)
    {
      isChanged |= mOeServiceEIds[key].insert(getBits(d, offset, 16)).second;
      offset += cEIdBits;
    }
  }

  return isChanged;
}

void ServiceFollowing::reset()
{
  mLinkageSets.clear();
  mFmFrequencies_kHz.clear();
  mDabFrequencies_kHz.clear();
  mOeServiceEIds.clear();
}

SFmInfo ServiceFollowing::get_fm_info(const u32 iSId) const
{
  if (iSId == 0 || iSId > 0xFFFF)
  {
    return {}; // only the 16 bit SId of programme services could be linked
  }

  bool isExplicitLink = false;
  std::set<u16> piCodes;

  for (const auto& [key, linkageSet] : mLinkageSets)
  {
    if (key.IsHardLink != 0 && linkageSet.isActive && linkageSet.hasPiCodeList && linkageSet.SIds.contains((u16)iSId)) // a soft link is only a similar programme
    {
      isExplicitLink = true;
      piCodes.insert(linkageSet.piCodes.begin(), linkageSet.piCodes.end());
    }
  }

  if (!isExplicitLink)
  {
    piCodes.insert((u16)iSId);
  }

  std::set<i32> frequencies_kHz;

  for (const auto& [key, frequencies] : mFmFrequencies_kHz)
  {
    if (piCodes.contains(key.Id))
    {
      frequencies_kHz.insert(frequencies.begin(), frequencies.end());
    }
  }

  SFmInfo fmInfo;
  fmInfo.frequencies_kHz.assign(frequencies_kHz.begin(), frequencies_kHz.end());
  fmInfo.isOnFm = (isExplicitLink && !piCodes.empty()) || !frequencies_kHz.empty(); // the implicit link alone does not tell that there is a FM service
  return fmInfo;
}

std::vector<SDabInfo> ServiceFollowing::get_dab_info(const u32 iSId, const u16 iOwnEId) const
{
  std::set<u16> EIds;

  for (const auto& [key, keyEIds] : mOeServiceEIds)
  {
    if (key.SId == iSId)
    {
      EIds.insert(keyEIds.begin(), keyEIds.end());
    }
  }
  EIds.erase(iOwnEId);

  std::vector<SDabInfo> dabInfoVec;

  for (const u16 EId : EIds)
  {
    std::set<i32> frequencies_kHz;

    for (const auto& [key, frequencies] : mDabFrequencies_kHz)
    {
      if (key.Id == EId)
      {
        frequencies_kHz.insert(frequencies.begin(), frequencies.end());
      }
    }

    dabInfoVec.push_back({ EId, { frequencies_kHz.begin(), frequencies_kHz.end() } });
  }

  return dabInfoVec;
}
