#include "flash_limiter.h"
#include <math.h>
#include <string.h>

namespace nf {

static float lin(uint8_t c) { return powf(c / 255.0f, 2.2f); }

float FlashLimiter::lightOf(const uint8_t rgb[3]) {
  return 0.2126f * lin(rgb[0]) + 0.7152f * lin(rgb[1]) + 0.0722f * lin(rgb[2]);
}

bool FlashLimiter::saturatedRed(uint32_t rgb) {
  uint8_t r = rgb >> 16, g = rgb >> 8, b = rgb;
  float lr = lin(r), total = lr + lin(g) + lin(b);
  return r >= 128 && total > 0 && lr / total >= 0.8f;
}

void FlashLimiter::process(GlassesFrame &f, uint32_t now, uint32_t accent) {
  uint32_t gap = saturatedRed(accent) ? GAP_RED_MS : GAP_MS;

  if (!started_) {   // the first frame: take the state as it is, nothing to compare with
    started_ = true;
    memcpy(prevVel_, f.velocity, sizeof prevVel_);
    prevBg_ = lightOf(f.background);
    drumSeq_ = f.drumSeq;
    memcpy(drums_, f.drums, sizeof drums_);
    beatSeq_ = f.beatSeq;
    return;
  }

  // 1. The player's notes: a big chord is a flash. Never demoted, but counted.
  int onsets = 0;
  for (int n = 0; n < 128; n++)
    if (f.velocity[n] && !prevVel_[n]) onsets++;
  memcpy(prevVel_, f.velocity, sizeof prevVel_);
  if (onsets >= CHORD_KEYS) mark(now);

  // 2. The "flash" effect lights the whole view on every note-on.
  if (flashDemoting_ && (int32_t)(now - flashDemoteUntil_) >= 0) flashDemoting_ = false;
  if (f.effect == 4) {
    if (onsets > 0) {
      if (allowed(now, gap)) mark(now);
      else {
        flashDemoting_ = true;
        flashDemoteUntil_ = now + FLASH_DEMOTE_MS;   // until a second passes with no breach
        demoted_++;
      }
    }
    if (flashDemoting_) f.effect = 1;   // glow
  }

  // 3. A background that gets much brighter or darker
  float bg = lightOf(f.background);
  if (fabsf(bg - prevBg_) > 0.10f) mark(now);
  prevBg_ = bg;

  // 4. Drum hits: the glasses flash once per new drumSeq
  if (f.drumSeq != drumSeq_) {
    uint8_t fresh = (uint8_t)(f.drumSeq - drumSeq_);
    if (fresh > 4) fresh = 4;
    // the ring as sent last time moves along by `fresh`; the new hits come in at the front
    uint8_t ring[4][2];
    for (int i = 0; i < 4; i++) {
      if (i < fresh) { ring[i][0] = f.drums[i][0]; ring[i][1] = f.drums[i][1]; }
      else { ring[i][0] = drums_[i - fresh][0]; ring[i][1] = drums_[i - fresh][1]; }
    }
    if (allowed(now, gap)) mark(now);
    else {
      for (int i = 0; i < fresh; i++) ring[i][1] /= 4;
      demoted_ += fresh;
    }
    memcpy(drums_, ring, sizeof drums_);
    drumSeq_ = f.drumSeq;
  }
  memcpy(f.drums, drums_, sizeof drums_);   // as decided, in this frame and every later one

  // 5. The beat pulse
  if (f.beatSeq != beatSeq_) {
    beatSeq_ = f.beatSeq;
    beatDemoted_ = false;
    if (f.beatLevel) {
      if (allowed(now, gap)) mark(now);
      else { beatDemoted_ = true; demoted_++; }
    }
  }
  if (beatDemoted_) f.beatLevel /= 4;
}

}  // namespace nf
