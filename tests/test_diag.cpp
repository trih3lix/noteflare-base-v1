#include "harness.h"
#include "../firmware/base_station/src/diag.h"

using namespace nf;

TEST(latency_last_avg_max) {
  LatencyStats l;
  l.add(1600);
  CHECK_EQ(l.lastUs, 1600); CHECK_EQ(l.avgUs, 1600); CHECK_EQ(l.maxUs, 1600);
  l.add(3200);
  CHECK_EQ(l.lastUs, 3200); CHECK_EQ(l.avgUs, 1700); CHECK_EQ(l.maxUs, 3200);
  l.add(800);
  CHECK_EQ(l.maxUs, 3200);
  l.add(0xFFFFFFF0u);                       // a huge value doesn't overflow the average
  CHECK(l.avgUs > 0xFFFFFFF0u / 16);
}

TEST(base_frames_recognised) {
  uint8_t f[231] = {'P', 'N', '2', 3, 1};
  CHECK(isBaseFrame(f, sizeof f, 1));
  f[3] = 2;
  CHECK(isBaseFrame(f, 208, 1));
  CHECK(!isBaseFrame(f, sizeof f, 2));      // another group: not our glasses
  f[3] = 9;
  CHECK(!isBaseFrame(f, sizeof f, 1));
  uint8_t s[16] = {'P', 'N', 'S', 4, 1};   // a wearable's status: not a base
  CHECK(!isBaseFrame(s, sizeof s, 1));
  CHECK(!isBaseFrame(f, 4, 1));
  CHECK(!isBaseFrame(nullptr, 0, 1));
}
