#include "harness.h"
#include "../firmware/base_station/src/radio_health.h"

using nf::RadioHealth;

TEST(steady_failures_reinit_then_stall) {
  RadioHealth h;
  h.sent(false, 1000, false);
  CHECK(h.failing());
  CHECK(!h.wantReinit(2400));
  CHECK(h.wantReinit(2500));
  CHECK(!h.wantReinit(2600));          // once per run
  h.sent(false, 3000, false);
  CHECK(!h.stalled(3999));
  CHECK(h.stalled(4000));
}

TEST(one_good_send_clears_the_run) {
  RadioHealth h;
  h.sent(false, 0, false);
  CHECK(h.wantReinit(1500));
  h.sent(true, 1600, false);
  CHECK(!h.failing());
  CHECK(!h.stalled(10000));
  CHECK(h.takeRecovered());
  CHECK(!h.takeRecovered());
  h.sent(false, 20000, false);         // a new run gets its own re-init
  CHECK(h.wantReinit(21500));
}

TEST(failures_during_a_pause_never_stall) {
  RadioHealth h;
  uint32_t until = nf::pauseUntil(1000, 15000);
  for (uint32_t t = 1000; t < 16000; t += 25) {
    h.sent(false, t, nf::pausedAt(until, t));
    CHECK(!h.wantReinit(t));
    CHECK(!h.stalled(t));
  }
  CHECK(!nf::pausedAt(until, 16000));
  h.sent(false, 16000, nf::pausedAt(until, 16000));   // after the pause failures count again
  CHECK(h.stalled(19000));
}

TEST(pause_is_wrap_safe) {
  uint32_t until = nf::pauseUntil(0xFFFFF000u, 0x2000);   // ends at 0x1000 after the wrap
  CHECK(nf::pausedAt(until, 0xFFFFFF00u));
  CHECK(nf::pausedAt(until, 0x00000800u));
  CHECK(!nf::pausedAt(until, 0x00001000u));
  CHECK(!nf::pausedAt(0, 5));
}

TEST(new_run_reported_once) {
  RadioHealth h;
  h.sent(false, 5, false);
  CHECK(h.takeNewRun());
  h.sent(false, 6, false);
  CHECK(!h.takeNewRun());
}
