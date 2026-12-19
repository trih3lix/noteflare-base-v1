// When the WLED strip gets its next frame. Plain C++, tested on the PC (tests/test_frame_pacer.cpp).
//
// Strip only: a steady 50 fps, and a new note is drawn straight away (at least 5 ms after the last
// frame) for low latency. Both mode (glasses + strip on one radio): every frame, new notes included,
// at most 40 fps. ESP-NOW plus 50-65 fps of DDP stopped the Wi-Fi driver every few minutes (v1.6).
#pragma once
#include <stdint.h>

namespace nf {

class FramePacer {
 public:
  static constexpr uint32_t FRAME_MS = 20, SHARED_FRAME_MS = 25, NEW_NOTE_MS = 5;
  // True if a frame is due now (and books it). dirty = a new note is waiting; shared = Both mode.
  bool due(uint32_t now, bool dirty, bool shared) {
    uint32_t period = shared ? SHARED_FRAME_MS : FRAME_MS;
    uint32_t gap = dirty && !shared ? NEW_NOTE_MS : period;
    if (now - last_ < gap) return false;
    if (dirty || now - last_ > 3 * period) last_ = now;   // after a pause, start the beat again from now
    else last_ += period;                                 // steady rate, no drift
    return true;
  }
 private:
  uint32_t last_ = 0;
};

}  // namespace nf
