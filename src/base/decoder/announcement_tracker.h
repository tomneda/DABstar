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
#include <map>
#include <set>

// Tracks the running announcements of the tuned ensemble:
// - FIG 0/18 (ETSI EN 300 401, 8.1.6.1) tells which announcement types and clusters a service supports.
// - FIG 0/19 (ETSI EN 300 401, 8.1.6.2) signals the running announcements per cluster.
// All flags are coded as defined in ETSI TS 101 756, table 14 (b0: Alarm, b1: Road Traffic flash, ...).
// The class is not thread safe.
class AnnouncementTracker
{
public:
  static constexpr i64 cTimeoutMs = 5000; // FIG 0/19 is repeated at least once per second while an announcement is running

  void set_support(u16 iSId, u16 iASuFlags, const std::set<u8>& iClusterIds); // from FIG 0/18
  void set_alarm_supported(bool iIsSupported); // Al flag of FIG 0/0
  void set_switching(u8 iClusterId, u16 iASwFlags, i64 iTimeMs); // from FIG 0/19

  // Ends announcements which are not signalled anymore. Returns true if an announcement of any service has changed since the last call.
  bool update(i64 iTimeMs);

  u16 get_active_flags(u32 iSId) const; // 0: there is no announcement for this service
  void reset();

private:
  static constexpr u8 cAlarmClusterId = 0xFF; // is used for alarms only and concerns all services
  static constexpr u16 cAlarmFlag = 0x0001;

  struct SSupport
  {
    u16 ASuFlags = 0;
    std::set<u8> clusterIds;
    bool operator==(const SSupport&) const = default;
  };

  struct SSwitching
  {
    u16 ASwFlags = 0;
    i64 lastTimeMs = 0;
  };

  std::map<u16, SSupport> mSupportMap;     // key is the SId
  std::map<u8, SSwitching> mSwitchingMap;  // key is the cluster Id, contains only running announcements
  bool mIsAlarmSupported = false;
  bool mIsChanged = false;
};
