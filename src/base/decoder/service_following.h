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
#include "dab_constants.h"
#include <compare>
#include <map>
#include <set>
#include <span>

// Collects which DAB services are transmitted on FM or in other DAB ensembles too, and on which frequencies:
// - FIG 0/6  (ETSI EN 300 401, 8.1.15) links the SId of a DAB service to the RDS PI-codes of the FM service.
// - FIG 0/21 (ETSI EN 300 401, 8.1.8)  provides the FM frequencies of a RDS PI-code and the frequencies of other DAB ensembles.
// - FIG 0/24 (ETSI EN 300 401, 8.1.10) tells which ensembles carry a DAB service.
// Without an explicit link in FIG 0/6, the same value of SId and PI-code links both services implicitly (ETSI TS 103 176, 5.2).
// The class is not thread safe.
class ServiceFollowing
{
public:
  // iFieldBits: content behind the type 0 header, one bit per element
  // These methods return true if the collected data have changed.
  bool process_Fig0s6(const std::span<const u8>& iFieldBits, u8 iCN_Flag, u8 iOE_Flag, u8 iPD_Flag);
  bool process_Fig0s21(const std::span<const u8>& iFieldBits, u8 iOE_Flag);
  bool process_Fig0s24(const std::span<const u8>& iFieldBits, u8 iOE_Flag, u8 iPD_Flag);

  void reset();

  SFmInfo get_fm_info(u32 iSId) const;
  std::vector<SDabInfo> get_dab_info(u32 iSId, u16 iOwnEId) const; // without the ensemble iOwnEId, sorted by EId

private:
  // the "database key" of FIG 0/6 (P/D is always 0 here, only programme services are of interest)
  struct SLinkageSetKey
  {
    u8 OE_Flag;
    u8 IsHardLink;
    u8 IsInternational;
    u16 LSN; // Linkage Set Number
    auto operator<=>(const SLinkageSetKey&) const = default;
  };

  struct SLinkageSet
  {
    bool isActive = false;
    bool hasPiCodeList = false; // the list could also be empty, this tells that there is no FM service ("dead link")
    std::set<u16> SIds;
    std::set<u16> piCodes;
    bool operator==(const SLinkageSet&) const = default;
  };

  // the "database key" of FIG 0/21 (R&M is given by the map)
  struct SFrequencyKey
  {
    u8 OE_Flag;
    u16 Rfa; // former region identifier
    u16 Id;  // PI-code (FM) or EId (DAB)
    auto operator<=>(const SFrequencyKey&) const = default;
  };

  std::map<SLinkageSetKey, SLinkageSet> mLinkageSets;
  // the "database key" of FIG 0/24 (P/D is always 0 here, only programme services are of interest)
  struct SOeServiceKey
  {
    u8 OE_Flag;
    u16 SId;
    auto operator<=>(const SOeServiceKey&) const = default;
  };

  using TFrequencyMap = std::map<SFrequencyKey, std::set<i32>>;
  TFrequencyMap mFmFrequencies_kHz;
  TFrequencyMap mDabFrequencies_kHz;
  std::map<SOeServiceKey, std::set<u16>> mOeServiceEIds;
};
