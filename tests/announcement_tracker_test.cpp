#include "announcement_tracker.h"

#include <cstdio>

namespace
{
constexpr u16 cSId = 0xD385;
constexpr u8 cCluster = 4;
constexpr u16 cTraffic = 0x0002;
constexpr u16 cNews = 0x0010;
constexpr u16 cAlarm = 0x0001;

bool check(const char* const iName, const bool iCondition)
{
  if (iCondition)
  {
    return true;
  }
  std::fprintf(stderr, "%s failed\n", iName);
  return false;
}
}

int main()
{
  bool ok = true;
  AnnouncementTracker at;

  at.set_support(cSId, cTraffic, { cCluster });
  ok &= check("support alone is no change", !at.update(0));

  at.set_switching(cCluster, cTraffic | cNews, 1000);
  ok &= check("start", at.update(1000) && at.get_active_flags(cSId) == cTraffic); // news are not supported by the service
  ok &= check("other service", at.get_active_flags(0xD584) == 0);
  ok &= check("32 bit SId", at.get_active_flags(0xE0D0D385) == 0);
  at.set_switching(cCluster, cTraffic | cNews, 2000);
  ok &= check("repetition is no change", !at.update(2000));

  // the support of another service of the same cluster is received while the announcement is running
  at.set_support(0xD584, cNews, { 1, cCluster });
  ok &= check("late support", at.update(2100) && at.get_active_flags(0xD584) == cNews && at.get_active_flags(cSId) == cTraffic);

  at.set_switching(cCluster, 0, 3000);
  ok &= check("end", at.update(3000) && at.get_active_flags(cSId) == 0);
  at.set_switching(cCluster, 0, 3100);
  ok &= check("repeated end is no change", !at.update(3100));

  at.set_switching(cCluster, cTraffic, 10000);
  at.update(10000);
  ok &= check("no timeout yet", !at.update(10000 + AnnouncementTracker::cTimeoutMs) && at.get_active_flags(cSId) == cTraffic);
  ok &= check("timeout", at.update(10001 + AnnouncementTracker::cTimeoutMs) && at.get_active_flags(cSId) == 0);

  at.set_switching(0xFF, cAlarm, 20000);
  at.update(20000);
  ok &= check("alarm without Al flag", at.get_active_flags(cSId) == 0);
  at.set_alarm_supported(true);
  ok &= check("alarm concerns all services", at.update(20001) && at.get_active_flags(cSId) == cAlarm && at.get_active_flags(0x1234) == cAlarm);

  at.set_switching(cCluster, cTraffic, 20100);
  at.reset();
  ok &= check("reset", at.get_active_flags(cSId) == 0 && !at.update(20200));
  at.set_switching(cCluster, cTraffic, 20300);
  at.update(20300);
  ok &= check("reset clears the support", at.get_active_flags(cSId) == 0);
  return ok ? 0 : 1;
}
