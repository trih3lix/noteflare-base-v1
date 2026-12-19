#include "harness.h"
#include "../firmware/base_station/src/strip_limiter.h"
#include <cmath>
#include <cstring>
#include <vector>

using nf::StripLimiter;

static std::vector<uint8_t> fill(int px, uint8_t v) { return std::vector<uint8_t>(px * 3, v); }

TEST(mean_light_after_gamma) {
  auto black = fill(10, 0), white = fill(10, 255), mid = fill(10, 128);
  CHECK(StripLimiter::meanLight(black.data(), 30) == 0.0f);
  CHECK(std::fabs(StripLimiter::meanLight(white.data(), 30) - 1.0f) < 0.001f);
  CHECK(std::fabs(StripLimiter::meanLight(mid.data(), 30) - 0.22f) < 0.01f);   // half the code = a fifth of the light
}

TEST(strobe_of_the_whole_strip_is_held_to_3_a_second) {
  static StripLimiter L;   // static: 3.6 KB of state
  L = StripLimiter();
  int big = 0;
  float last = 0;
  for (int f = 0; f < 50; f++) {                  // 1 s at 50 fps, flipping black/white every frame
    auto b = fill(60, (f & 1) ? 255 : 0);
    L.process(b.data(), (int)b.size(), (uint32_t)(f * 20), false);
    float lv = StripLimiter::meanLight(b.data(), (int)b.size());
    if (f && std::fabs(lv - last) > StripLimiter::STEP + 0.02f) big++;
    last = lv;
  }
  CHECK(big <= 3);
  CHECK(L.limited() > 0);
}

TEST(a_few_keys_are_never_limited) {
  static StripLimiter L;
  L = StripLimiter();
  for (int f = 0; f < 50; f++) {                  // 3 of 60 LEDs flashing white every frame
    auto b = fill(60, 0);
    if (f & 1) for (int i = 0; i < 9; i++) b[30 * 3 + i] = 255;
    auto want = b;
    L.process(b.data(), (int)b.size(), (uint32_t)(f * 20), false);
    CHECK(b == want);
  }
  CHECK_EQ(L.limited(), 0);
}

TEST(slow_big_changes_pass) {
  static StripLimiter L;
  L = StripLimiter();
  for (int f = 0; f < 10; f++) {                  // a full swing every 400 ms
    auto b = fill(60, (f & 1) ? 255 : 0);
    auto want = b;
    L.process(b.data(), (int)b.size(), (uint32_t)(f * 400), false);
    CHECK(b == want);
  }
}

TEST(red_accent_uses_the_longer_gap) {
  static StripLimiter L;
  L = StripLimiter();
  auto b0 = fill(60, 0);
  L.process(b0.data(), 180, 0, true);
  auto b1 = fill(60, 255);
  L.process(b1.data(), 180, 400, true);           // 400 ms: fine for 333, too soon for 500
  CHECK(b1 != fill(60, 255));
  auto b2 = fill(60, 255);
  L.process(b2.data(), 180, 520, true);
  CHECK(b2 == fill(60, 255));
}

TEST(strip_wraps_safely) {
  static StripLimiter L;
  L = StripLimiter();
  auto a = fill(10, 0);
  L.process(a.data(), 30, 0xFFFFFF00u, false);
  auto b = fill(10, 255);
  L.process(b.data(), 30, 0x00000010u, false);    // 272 ms later, across the wrap: too soon
  CHECK(b != fill(10, 255));
  auto c = fill(10, 255);
  L.process(c.data(), 30, 0x00000100u, false);    // 512 ms later
  CHECK(c == fill(10, 255));
}
