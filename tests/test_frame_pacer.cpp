#include "harness.h"
#include "../firmware/base_station/src/frame_pacer.h"

using nf::FramePacer;

static int framesIn(FramePacer &p, uint32_t from, uint32_t to, bool dirtyEveryMs, bool shared) {
  int n = 0;
  for (uint32_t t = from; t < to; t++) n += p.due(t, dirtyEveryMs, shared);
  return n;
}

TEST(strip_only_runs_50_fps) {
  FramePacer p;
  CHECK_EQ(framesIn(p, 1000, 2000, false, false), 50);
}

TEST(both_mode_runs_40_fps_steady) {
  FramePacer p;
  CHECK_EQ(framesIn(p, 1000, 2000, false, true), 40);
}

TEST(both_mode_caps_new_notes_too) {
  FramePacer p;   // a note every millisecond: still no more than 40 frames a second
  CHECK_EQ(framesIn(p, 1000, 2000, true, true), 40);
}

TEST(strip_only_draws_new_notes_fast) {
  FramePacer p;
  CHECK(p.due(1000, false, false));
  CHECK(!p.due(1004, true, false));
  CHECK(p.due(1005, true, false));
}

TEST(wraps_safely) {
  FramePacer p;
  CHECK(p.due(0xFFFFFFF0u, false, false));
  CHECK(!p.due(0x00000000u, false, false));   // 16 ms later
  CHECK(p.due(0x00000004u, false, false));    // 20 ms later
}
