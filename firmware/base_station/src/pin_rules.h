// Settings PIN rules. Plain C++, tested on the PC (tests/test_pin_rules.cpp).
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace nf {

// A new PIN (from the page or serial): empty (no PIN) or 4-8 digits.
bool pinFormatOk(const char *s, size_t len);

// Compares a given PIN with the stored one without stopping at the first wrong digit, so the time taken
// says nothing about how many digits were right.
bool pinMatches(const char *given, size_t givenLen, const char *pin, size_t pinLen);

// Wrong-PIN throttle. Each client (IPv4 address) gets MAX_FAILS tries, then is refused for LOCK_MS.
// On top, GLOBAL_MAX wrong PINs from everyone within WINDOW_MS refuse everyone for LOCK_MS (a guesser
// changing address), except a client that gave the right PIN in the last TRUST_MS: nobody can lock the
// operator out by spreading wrong guesses over several addresses. A missing PIN is not a guess.
class PinThrottle {
 public:
  static constexpr int SLOTS = 8;
  static constexpr uint8_t MAX_FAILS = 5, GLOBAL_MAX = 20;
  static constexpr uint32_t LOCK_MS = 30000, WINDOW_MS = 30000, TRUST_MS = 30UL * 60 * 1000;

  uint32_t retryMs(uint32_t ip, uint32_t now);   // 0 = this client may try now
  void failed(uint32_t ip, uint32_t now);
  void succeeded(uint32_t ip, uint32_t now);

 private:
  struct Slot { uint32_t ip = 0, lockUntil = 0, goodAt = 0, used = 0; uint8_t fails = 0; bool on = false, locked = false, good = false; };
  Slot s_[SLOTS];
  uint32_t tick_ = 0;                       // LRU order (a call counter: no millis() wrap issue)
  uint32_t winStart_ = 0, gUntil_ = 0;
  uint8_t winFails_ = 0;
  bool winOn_ = false, gLocked_ = false;
  Slot *find(uint32_t ip);
  Slot &slotFor(uint32_t ip, uint32_t now);
  bool trusted(const Slot *s, uint32_t now) const;
};

}  // namespace nf
