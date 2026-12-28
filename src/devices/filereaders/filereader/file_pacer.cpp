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

#include "file_pacer.h"
#include <chrono>
#include <thread>

static i64 get_cur_time_in_us()
{
  return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

static void sleep_ms(const i32 iTime_ms)
{
  std::this_thread::sleep_for(std::chrono::milliseconds(iTime_ms)); // use minimum 1 ms as Windows will ignore smaller values
}

FilePacer::FilePacer(const std::atomic<bool>& iRunning, const i64 iMaxLag_us)
  : mRunning(iRunning)
  , mMaxLag_us(iMaxLag_us)
{
  restart_time();
}

void FilePacer::acknowledge_progress()
{
  // there could be acknowledges of a former reader, so never get negative
  i32 pending = mPendingProgress.load();
  while (pending > 0 && !mPendingProgress.compare_exchange_weak(pending, pending - 1)) {}
}

void FilePacer::restart_time()
{
  mNextStop_us = get_cur_time_in_us();
}

bool FilePacer::wait_if_paused()
{
  if (!mPaused.load())
  {
    return false;
  }

  sleep_ms(10);
  restart_time(); // do not catch up the paused time
  return true;
}

void FilePacer::wait_for_duration(const i64 iDuration_us)
{
  if (mFastMode.load())
  {
    while (mRunning.load() && mFastMode.load() && mPendingProgress.load() >= cMaxPendingProgress)
    {
      sleep_ms(1);
    }
    restart_time(); // continue from here in real time if the fast mode is switched off
    return;
  }

  mNextStop_us += iDuration_us;

  // read the time only once, else the difference could get negative meanwhile
  if (const i64 waitTime_us = mNextStop_us - get_cur_time_in_us();
      waitTime_us > 0)
  {
    std::this_thread::sleep_for(std::chrono::microseconds(waitTime_us));
  }
  else if (mMaxLag_us >= 0 && waitTime_us < -mMaxLag_us)
  {
    restart_time(); // do not try to catch up a too long delay
  }
}

void FilePacer::handle_file_end(const std::function<i32()>& iGetFillSize, const std::function<void()>& iEmitLooped)
{
  if (!mFastMode.load())
  {
    iEmitLooped();
    return;
  }

  // A small rest can stay in the buffer (less than the consumer reads at once), so wait until the fill size does not change anymore.
  // This time gives the consumer also the chance to finish the processing of the last data.
  constexpr i32 cCheckInterval_ms = 5;
  constexpr i32 cNumStableChecks = 10;
  i32 lastFillSize = iGetFillSize();

  for (i32 stableCnt = 0; mRunning.load() && stableCnt < cNumStableChecks; ++stableCnt)
  {
    sleep_ms(cCheckInterval_ms);
    if (const i32 fillSize = iGetFillSize();
        fillSize != lastFillSize)
    {
      lastFillSize = fillSize;
      stableCnt = -1;
    }
  }

  mLoopPending.store(true); // set this before the signal is emitted
  iEmitLooped();

  while (mRunning.load() && mLoopPending.load())
  {
    sleep_ms(1);
  }
  restart_time();
}
