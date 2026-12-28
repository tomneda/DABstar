#include "file_pacer.h"
#include <chrono>
#include <cstdio>
#include <thread>

namespace
{
using TClock = std::chrono::steady_clock;

bool check(const char* const iName, const bool iCondition)
{
  if (iCondition)
  {
    return true;
  }
  std::fprintf(stderr, "%s failed\n", iName);
  return false;
}

template <typename TFunc>
i64 duration_ms(const TFunc& iFunc)
{
  const auto start = TClock::now();
  iFunc();
  return std::chrono::duration_cast<std::chrono::milliseconds>(TClock::now() - start).count();
}

void sleep_ms(const i32 iTime_ms)
{
  std::this_thread::sleep_for(std::chrono::milliseconds(iTime_ms));
}
}

// Only lower limits (and very generous upper limits) are checked for the times, as the test could run on a busy machine.
int main()
{
  bool ok = true;
  std::atomic<bool> running = true;

  // normal mode: real time
  {
    FilePacer pacer(running);
    ok &= check("real time", duration_ms([&]() { for (i32 i = 0; i < 10; ++i) { pacer.wait_for_duration(10'000); } }) >= 99);

    for (i32 i = 0; i < 2 * FilePacer::cMaxPendingProgress; ++i)
    {
      pacer.announce_progress();
    }
    ok &= check("no acknowledge needed in real time", duration_ms([&]() { pacer.wait_for_duration(1000); }) < 5000);

    bool looped = false;
    pacer.handle_file_end([]() { return 0; }, [&]() { looped = true; });
    ok &= check("file end in real time", looped);
  }

  // a delay is caught up, but only if it is not longer than the given limit
  {
    FilePacer pacer(running);
    FilePacer limitedPacer(running, 10'000);
    sleep_ms(200);
    limitedPacer.wait_for_duration(1000); // drops the delay
    ok &= check("dropped delay", duration_ms([&]() { limitedPacer.wait_for_duration(100'000); }) >= 95);
    ok &= check("caught up delay", duration_ms([&]() { for (i32 i = 0; i < 10; ++i) { pacer.wait_for_duration(20'000); } }) < 195);
  }

  // the paused time is not caught up
  {
    FilePacer pacer(running);
    ok &= check("not paused", !pacer.wait_if_paused());
    pacer.set_paused(true);
    for (i32 i = 0; i < 10; ++i)
    {
      ok &= check("paused", pacer.wait_if_paused());
    }
    pacer.set_paused(false);
    ok &= check("no catch up after pause", duration_ms([&]() { pacer.wait_for_duration(50'000); }) >= 45);
  }

  // fast mode
  {
    FilePacer pacer(running);
    pacer.set_fast_mode(true);
    ok &= check("fast", duration_ms([&]() { for (i32 i = 0; i < 1000; ++i) { pacer.wait_for_duration(1'000'000); } }) < 5000);
    pacer.set_fast_mode(false);
    ok &= check("real time after fast", duration_ms([&]() { pacer.wait_for_duration(50'000); }) >= 45);
  }

  // fast mode: wait for the acknowledge
  {
    FilePacer pacer(running);
    pacer.set_fast_mode(true);
    pacer.acknowledge_progress(); // a late acknowledge of a former reader has no effect

    for (i32 i = 0; i < FilePacer::cMaxPendingProgress; ++i)
    {
      pacer.wait_for_duration(1000);
      pacer.announce_progress();
    }

    std::thread ack([&]() { sleep_ms(50); pacer.acknowledge_progress(); });
    ok &= check("wait for acknowledge", duration_ms([&]() { pacer.wait_for_duration(1000); }) >= 45);
    ack.join();

    pacer.announce_progress();
    std::thread normal([&]() { sleep_ms(50); pacer.set_fast_mode(false); });
    pacer.wait_for_duration(1000); // must return if the fast mode is left
    normal.join();
  }

  // fast mode: the file end is signaled after the data are consumed and then it is waited until it is handled
  {
    FilePacer pacer(running);
    pacer.set_fast_mode(true);
    std::atomic<i32> fillSize = 5;
    std::atomic<bool> looped = false;
    std::atomic<bool> handled = false;
    bool drained = false;

    std::thread consumer([&]()
    {
      while (fillSize > 1) // a rest is kept
      {
        sleep_ms(2);
        --fillSize;
      }
      while (!looped)
      {
        sleep_ms(1);
      }
      sleep_ms(50);
      handled = true;
      pacer.acknowledge_loop();
    });

    pacer.handle_file_end([&]() { return fillSize.load(); }, [&]() { drained = (fillSize == 1); looped = true; });
    ok &= check("file end after consumed data", drained);
    ok &= check("file end handled", handled);
    consumer.join();
  }

  // all waits have to end if the reader is stopped
  {
    FilePacer pacer(running);
    pacer.set_fast_mode(true);
    for (i32 i = 0; i < FilePacer::cMaxPendingProgress; ++i)
    {
      pacer.announce_progress();
    }
    std::thread stop([&]() { sleep_ms(50); running = false; });
    pacer.wait_for_duration(1000);
    stop.join();

    running = true;
    std::thread stop2([&]() { sleep_ms(200); running = false; });
    pacer.handle_file_end([]() { return 0; }, []() {});
    stop2.join();
    ok &= check("stopped", !running);
  }

  return ok ? 0 : 1;
}
