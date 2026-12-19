#include "strip_limiter.h"
#include <math.h>
#include <string.h>

namespace nf {

static float gammaLut[256];
static bool lutReady = false;
static void initLut() {
  if (lutReady) return;
  for (int i = 0; i < 256; i++) gammaLut[i] = powf(i / 255.0f, 2.2f);
  lutReady = true;
}

float StripLimiter::meanLight(const uint8_t *buf, int bytes) {
  initLut();
  int px = bytes / 3;
  if (px <= 0) return 0;
  float sum = 0;
  for (int i = 0; i < px; i++)
    sum += 0.2126f * gammaLut[buf[3 * i]] + 0.7152f * gammaLut[buf[3 * i + 1]] + 0.0722f * gammaLut[buf[3 * i + 2]];
  return sum / px;
}

static void blend(const uint8_t *from, const uint8_t *to, uint8_t *out, int bytes, float k) {
  for (int i = 0; i < bytes; i++) out[i] = (uint8_t)lroundf(from[i] + (to[i] - from[i]) * k);
}

void StripLimiter::process(uint8_t *buf, int bytes, uint32_t now, bool redAccent) {
  if (bytes > MAX_BYTES) bytes = MAX_BYTES;
  if (bytes <= 0) return;
  float level = meanLight(buf, bytes);
  if (!have_ || bytes != prevBytes_) {   // first frame, or the strip length changed: start from here
    have_ = true;
    prevBytes_ = bytes;
    anchor_ = level;
    lastBig_ = now;
    memcpy(prev_, buf, bytes);
    return;
  }
  uint32_t gap = redAccent ? GAP_RED_MS : GAP_MS;
  if (fabsf(level - anchor_) > STEP) {
    if (now - lastBig_ >= gap) {          // a big change, and its turn: let it through
      anchor_ = level;
      lastBig_ = now;
    } else {                              // too soon: go only as far as anchor +- STEP
      static uint8_t tmp[MAX_BYTES];
      float lo = 0, hi = 1;
      for (int it = 0; it < 8; it++) {    // the largest step toward the target that stays within STEP
        float k = (lo + hi) / 2;
        blend(prev_, buf, tmp, bytes, k);
        if (fabsf(meanLight(tmp, bytes) - anchor_) <= STEP) lo = k; else hi = k;
      }
      blend(prev_, buf, buf, bytes, lo);
      limited_++;
    }
  }
  memcpy(prev_, buf, bytes);
}

}  // namespace nf
