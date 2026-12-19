// Flash limiter for the glasses frame (issue #15, docs/flash_limiter.md). Plain C++, tested on the PC.
//
// Every trigger in a frame that would change the wearer's whole view (drum hit, beat pulse, the "flash"
// effect on a note-on, a big chord, a background change) is one flash. Flashes must be GAP_MS apart (3 a
// second; 2 a second when the flashing colour is saturated red). A trigger that comes too soon is demoted:
// the drum hit or beat goes out at a quarter of its strength, the flash effect becomes glow. The player's
// notes themselves are never held back. Demotions are remembered per sequence number, so repeats and
// keepalives of the same hit or beat stay demoted.
#pragma once
#include <stdint.h>
#include "glasses_frame.h"

namespace nf {

class FlashLimiter {
 public:
  static constexpr uint32_t GAP_MS = 333, GAP_RED_MS = 500, FLASH_DEMOTE_MS = 1000;
  static constexpr int CHORD_KEYS = 4;          // keys starting in one frame that count as a flash

  // Limits f in place. accent = the colour kick, beat and the flash effect use (0xRRGGBB).
  // Call once per frame that is sent with a new sequence number (repeats are sent as built).
  void process(GlassesFrame &f, uint32_t now, uint32_t accent);

  uint32_t demoted() const { return demoted_; }   // triggers demoted so far (for "status")
  static bool saturatedRed(uint32_t rgb);         // red at least 80 % of the displayed light (after gamma)
  static float lightOf(const uint8_t rgb[3]);     // relative luminance 0-1 (gamma 2.2)

 private:
  bool allowed(uint32_t now, uint32_t gap) const { return !have_ || now == last_ || now - last_ >= gap; }
  void mark(uint32_t now) { have_ = true; last_ = now; }

  bool have_ = false, started_ = false;
  uint32_t last_ = 0, flashDemoteUntil_ = 0, demoted_ = 0;
  bool flashDemoting_ = false;
  uint8_t prevVel_[128] = {0};
  float prevBg_ = 0;
  uint8_t drumSeq_ = 0, beatSeq_ = 0;
  uint8_t drums_[4][2] = {{0}};                 // the ring as sent for drumSeq_ (demoted hits kept demoted)
  bool beatDemoted_ = false;
};

}  // namespace nf
