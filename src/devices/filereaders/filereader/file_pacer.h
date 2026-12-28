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

#include "glob_defs.h"
#include <atomic>
#include <functional>

// Controls the pace of a file reader thread: real time (normal mode) or as fast as the data are consumed (fast mode).
//
// The decoder results (e.g. slides) are queued to the GUI thread, where they are assigned to the current service. In fast mode the
// GUI thread has to keep up with the decoder, so the reader waits if too many of its progress signals are not acknowledged yet.
//
// The set_...() and acknowledge_...() methods are called from the GUI thread, all others from the reader thread.
class FilePacer
{
public:
  static constexpr i32 cMaxPendingProgress = 4;

  // All waits are left if iRunning gets false. If iMaxLag_us >= 0, a longer delay is not caught up in normal mode.
  explicit FilePacer(const std::atomic<bool>& iRunning, i64 iMaxLag_us = -1);

  void set_paused(const bool iPaused) { mPaused.store(iPaused); }
  void set_fast_mode(const bool iFastMode) { mFastMode.store(iFastMode); }
  void acknowledge_progress();
  void acknowledge_loop() { mLoopPending.store(false); }

  void restart_time();
  bool wait_if_paused();                 // returns true if paused (after a short wait)
  void announce_progress() { ++mPendingProgress; } // must be called before the progress signal is emitted, else the acknowledge could come first
  void wait_for_duration(i64 iDuration_us); // iDuration_us: play time of the data delivered since the last call

  // To be called after the last data of the file were delivered, iEmitLooped has to emit the "file looped" signal.
  // In fast mode, the remaining data are consumed first and then it is waited until the GUI thread has reacted on the file end.
  void handle_file_end(const std::function<i32()>& iGetFillSize, const std::function<void()>& iEmitLooped);

private:
  const std::atomic<bool>& mRunning;
  const i64 mMaxLag_us;
  std::atomic<bool> mPaused = false;
  std::atomic<bool> mFastMode = false;
  std::atomic<bool> mLoopPending = false;
  std::atomic<i32> mPendingProgress = 0;
  i64 mNextStop_us = 0;
};
