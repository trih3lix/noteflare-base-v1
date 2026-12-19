// Flash limiter for the WLED strip / matrix (issue #15, docs/flash_limiter.md). Plain C++, tested on the PC.
//
// Unlike the glasses, the base draws every strip pixel itself, so this one measures. Each frame's mean light
// (gamma 2.2, luminance weights) is compared with the level at the last big change. A change of more than
// STEP (10 % of full) is a big change, allowed only GAP_MS after the previous one (3 a second; 2 a second for a
// red accent). Too soon, and the frame is blended toward the one sent before, just far enough to stay within
// STEP; the full change goes through once the gap has passed. A few keys lighting barely move the mean, so
// normal playing is untouched: only changes of the whole strip's level are slowed.
#pragma once
#include <stdint.h>

namespace nf {

class StripLimiter {
 public:
  static constexpr int MAX_BYTES = 1200 * 3;
  static constexpr uint32_t GAP_MS = 333, GAP_RED_MS = 500;
  static constexpr float STEP = 0.10f;

  // Limits buf (RGB bytes, `bytes` long) in place. redAccent: use the red gap.
  void process(uint8_t *buf, int bytes, uint32_t now, bool redAccent);
  static float meanLight(const uint8_t *buf, int bytes);
  uint32_t limited() const { return limited_; }   // frames blended so far (for "status")

 private:
  uint8_t prev_[MAX_BYTES] = {0};
  int prevBytes_ = 0;
  bool have_ = false;
  float anchor_ = 0;          // the level at the last big change
  uint32_t lastBig_ = 0, limited_ = 0;
};

}  // namespace nf
