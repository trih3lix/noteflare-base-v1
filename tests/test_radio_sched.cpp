#include "harness.h"
#include "../firmware/base_station/src/radio_sched.h"
#include <vector>

using S = nf::RadioScheduler;

struct Run { std::vector<uint32_t> fresh, resend; };

// Runs the scheduler 1 ms at a time; changeAt(t) says whether a new state appears at t.
template <class F> static Run run(uint32_t from, uint32_t to, F changeAt, bool ota = false, bool shared = false) {
  S s; Run r; bool changed = false;
  for (uint32_t t = from; t != to; t++) {   // != : the range may cross the millis() wrap
    if (changeAt(t)) changed = true;
    S::Action a = s.tick(t, changed, ota, shared);
    if (a == S::SEND_NEW) r.fresh.push_back(t);
    if (a == S::RESEND) r.resend.push_back(t);
  }
  return r;
}

TEST(one_change_sends_once_and_repeats_at_4_and_12) {
  Run r = run(1000, 1020, [](uint32_t t) { return t == 1000; });
  CHECK_EQ(r.fresh.size(), 1); CHECK_EQ(r.fresh[0], 1000);
  CHECK_EQ(r.resend.size(), 2);
  CHECK_EQ(r.resend[0], 1004); CHECK_EQ(r.resend[1], 1012);
}

TEST(keepalive_every_25_ms_when_idle) {
  Run r = run(1000, 2000, [](uint32_t) { return false; });
  CHECK_EQ(r.fresh.size(), 40);
  CHECK(r.resend.empty());
}

TEST(keepalive_50_ms_when_sharing_and_200_while_serving) {
  CHECK_EQ(run(1000, 2000, [](uint32_t) { return false; }, false, true).fresh.size(), 20);
  CHECK_EQ(run(1000, 2000, [](uint32_t) { return false; }, true, false).fresh.size(), 5);
}

TEST(fast_playing_never_exceeds_the_airtime_budget) {
  // a new state every millisecond (a trill through a fast DAW): new frames stay >= 7 ms apart
  Run r = run(1000, 2000, [](uint32_t) { return true; });
  for (size_t i = 1; i < r.fresh.size(); i++) CHECK(r.fresh[i] - r.fresh[i - 1] >= S::MIN_GAP_MS);
  size_t frames = r.fresh.size() + r.resend.size();
  CHECK(frames * 24 <= 3500);   // 2.4 ms each: at most 35 % of the second on air
}

TEST(newer_state_skips_old_repeats) {
  Run r = run(1000, 1030, [](uint32_t t) { return t == 1000 || t == 1002; });
  CHECK_EQ(r.fresh.size(), 2);
  CHECK_EQ(r.fresh[1], 1007);   // the second change goes out at the gap, not after the old repeats
  CHECK_EQ(r.resend.size(), 2);
  CHECK_EQ(r.resend[0], 1011);  // the repeats belong to the newer frame
}

TEST(no_repeats_while_serving_an_update) {
  Run r = run(1000, 1050, [](uint32_t t) { return t == 1000; }, true, false);
  CHECK(r.resend.empty());
}

TEST(wraps_safely) {
  Run r = run(0xFFFFFFF0u, 0xFFFFFFF0u + 40u, [](uint32_t t) { return t == 0xFFFFFFF8u; });
  CHECK(!r.fresh.empty());
  CHECK_EQ(r.resend.size(), 2);
}
