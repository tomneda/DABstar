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
#include "announcement_tracker.h"

void AnnouncementTracker::set_support(const u16 iSId, const u16 iASuFlags, const std::set<u8>& iClusterIds)
{
  const SSupport support{ iASuFlags, iClusterIds };

  if (SSupport& storedSupport = mSupportMap[iSId]; storedSupport != support)
  {
    storedSupport = support;
    mIsChanged |= !mSwitchingMap.empty(); // the service could be concerned by a running announcement
  }
}

void AnnouncementTracker::set_alarm_supported(const bool iIsSupported)
{
  if (mIsAlarmSupported != iIsSupported)
  {
    mIsAlarmSupported = iIsSupported;
    mIsChanged |= mSwitchingMap.contains(cAlarmClusterId);
  }
}

void AnnouncementTracker::set_switching(const u8 iClusterId, const u16 iASwFlags, const i64 iTimeMs)
{
  if (iASwFlags == 0) // end of the announcement
  {
    mIsChanged |= mSwitchingMap.erase(iClusterId) > 0;
    return;
  }

  SSwitching& switching = mSwitchingMap[iClusterId];
  mIsChanged |= (switching.ASwFlags != iASwFlags);
  switching = { iASwFlags, iTimeMs };
}

bool AnnouncementTracker::update(const i64 iTimeMs)
{
  mIsChanged |= std::erase_if(mSwitchingMap, [iTimeMs](const auto& iElem) { return iTimeMs - iElem.second.lastTimeMs > cTimeoutMs; }) > 0;

  const bool isChanged = mIsChanged;
  mIsChanged = false;
  return isChanged;
}

u16 AnnouncementTracker::get_active_flags(const u32 iSId) const
{
  if (iSId == 0 || iSId > 0xFFFF)
  {
    return 0; // only programme services support announcements
  }

  u16 activeFlags = 0;

  if (const auto it = mSwitchingMap.find(cAlarmClusterId); it != mSwitchingMap.end() && mIsAlarmSupported)
  {
    activeFlags |= it->second.ASwFlags & cAlarmFlag;
  }

  if (const auto itSupport = mSupportMap.find((u16)iSId); itSupport != mSupportMap.end())
  {
    for (const u8 clusterId : itSupport->second.clusterIds)
    {
      if (const auto it = mSwitchingMap.find(clusterId); it != mSwitchingMap.end())
      {
        activeFlags |= it->second.ASwFlags & itSupport->second.ASuFlags;
      }
    }
  }

  return activeFlags;
}

void AnnouncementTracker::reset()
{
  *this = {};
}
