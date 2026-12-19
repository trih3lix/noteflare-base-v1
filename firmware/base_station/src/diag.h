// Small diagnostics shown in "status". Plain C++, tested on the PC (tests/test_diag.cpp).
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace nf {

// MIDI in -> the first radio frame that carries it, in microseconds: last, a smoothed average and the worst.
struct LatencyStats {
  uint32_t lastUs = 0, avgUs = 0, maxUs = 0;
  void add(uint32_t us) {
    lastUs = us;
    if (us > maxUs) maxUs = us;
    avgUs = avgUs ? (uint32_t)(((uint64_t)avgUs * 15 + us) / 16) : us;
  }
};

// True if an ESP-NOW packet is another NoteFlare base's frame to the glasses ("PN2", version 2 or 3, our
// group). Two bases on one channel both drive the same glasses, which flicker between them.
inline bool isBaseFrame(const uint8_t *data, size_t len, uint8_t group) {
  if (!data || len < 5 || memcmp(data, "PN2", 3) != 0) return false;
  return (data[3] == 2 || data[3] == 3) && data[4] == group;
}

}  // namespace nf
