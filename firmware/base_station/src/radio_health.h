// Radio watchdog bookkeeping (plain C++, tested on the PC in tests/test_radio_health.cpp).
//
// The Wi-Fi driver can stop underneath ESP-NOW under heavy load (v1.6): every send then fails. After
// REINIT_MS of nothing but failed sends the base tries one ESP-NOW re-init; after STALL_MS it restarts.
// Some things the base does on purpose make sends fail for a while (a Wi-Fi scan hops channels, the
// glasses-update network coming up or down): the caller marks those as a pause, and failures during a
// pause don't count, so the watchdog never restarts the base in the middle of them.
// Used only by the radio task; the loop reads its verdict through a volatile flag.
#pragma once
#include <stdint.h>

namespace nf {

class RadioHealth {
 public:
  static constexpr uint32_t REINIT_MS = 1500, STALL_MS = 3000;

  // One send result. paused = inside a planned pause: a failure then counts as fine.
  void sent(bool ok, uint32_t now, bool paused) {
    if (ok || paused) {
      if (failing_ && reinitTried_) recovered_ = true;
      failing_ = reinitTried_ = false;
      return;
    }
    if (!failing_) { failing_ = true; failSince_ = now; newRun_ = true; }
  }
  // True once per failure run, when it has lasted REINIT_MS: re-init ESP-NOW now.
  bool wantReinit(uint32_t now) {
    if (!failing_ || reinitTried_ || now - failSince_ < REINIT_MS) return false;
    reinitTried_ = true;
    return true;
  }
  bool stalled(uint32_t now) const { return failing_ && now - failSince_ >= STALL_MS; }
  bool takeRecovered() { bool r = recovered_; recovered_ = false; return r; }   // back after a re-init
  bool takeNewRun() { bool r = newRun_; newRun_ = false; return r; }            // a failure run just started
  bool failing() const { return failing_; }
  uint32_t failSince() const { return failSince_; }

 private:
  bool failing_ = false, reinitTried_ = false, recovered_ = false, newRun_ = false;
  uint32_t failSince_ = 0;
};

// A planned pause: set from any core with a single 32-bit write (0 = none). millis() wrap-safe.
inline uint32_t pauseUntil(uint32_t now, uint32_t ms) { uint32_t t = now + ms; return t ? t : 1; }
inline bool pausedAt(uint32_t until, uint32_t now) { return until && (int32_t)(now - until) < 0; }

}  // namespace nf
