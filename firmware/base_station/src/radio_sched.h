// When the radio task sends a glasses frame. Plain C++, tested on the PC (tests/test_radio_sched.cpp).
//
// A 231-byte frame is about 2.4 ms on air at the default 1 Mbps. Each new state goes out once and is then
// repeated twice (+4 ms, then 8 ms later = +12 ms), so one burst of interference can't take all three.
// New frames are at least MIN_GAP_MS apart (worst case about a third of the airtime); while a newer state is
// waiting, an old repeat is skipped and the newer frame goes out instead. With nothing new the whole state is
// re-sent every KEEPALIVE_MS (50 ms while the strip shares the radio, 200 ms while serving an update), so a
// lost packet never leaves a key stuck. The glasses ignore repeats by their sequence number.
#pragma once
#include <stdint.h>

namespace nf {

class RadioScheduler {
 public:
  static constexpr uint32_t MIN_GAP_MS = 7, KEEPALIVE_MS = 25, KEEPALIVE_SHARED_MS = 50, KEEPALIVE_OTA_MS = 200;
  static constexpr uint8_t REPEATS = 2;
  static constexpr uint8_t REPEAT_AFTER_MS[REPEATS] = {4, 8};   // after the new frame, then after the first repeat
  enum Action : uint8_t { NONE, SEND_NEW, RESEND };   // SEND_NEW: next seq, rebuild; RESEND: same frame again

  // changed: a new state is waiting; set to false when this call takes it.
  Action tick(uint32_t now, bool &changed, bool otaServing, bool shared) {
    if (changed && now - lastSend_ >= MIN_GAP_MS) {
      changed = false;
      lastSend_ = now;
      repeatsLeft_ = REPEATS;
      repeatAt_ = now + REPEAT_AFTER_MS[0];
      return SEND_NEW;
    }
    if (repeatsLeft_ && (otaServing || changed)) {   // no repeats during a download; a newer state goes next
      repeatsLeft_ = 0;
      return NONE;
    }
    if (repeatsLeft_ && (int32_t)(now - repeatAt_) >= 0) {
      lastSend_ = now;
      repeatsLeft_--;
      if (repeatsLeft_) repeatAt_ = now + REPEAT_AFTER_MS[REPEATS - repeatsLeft_];
      return RESEND;
    }
    uint32_t keep = otaServing ? KEEPALIVE_OTA_MS : shared ? KEEPALIVE_SHARED_MS : KEEPALIVE_MS;
    if (now - lastSend_ >= keep) {
      lastSend_ = now;
      return SEND_NEW;
    }
    return NONE;
  }

 private:
  uint32_t lastSend_ = 0, repeatAt_ = 0;
  uint8_t repeatsLeft_ = 0;
};

}  // namespace nf
