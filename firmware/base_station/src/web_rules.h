// Request checks for the settings page and API. Plain C++, tested on the PC (tests/test_web_rules.cpp).
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace nf {

// DNS rebinding: a page on another site can point its own name at the base and then read or change
// everything as if it were the base's page. The browser still sends that site's name in the Host
// header, so the base answers only to names it knows.
// host: the request's Host header (may carry ":port", a trailing '.', any letter case); empty = absent
// (not a browser: curl, the PowerShell scripts and the glasses always send one, but a missing one isn't
// a rebinding attack). allowed: the base's own names and addresses.
bool hostAllowed(const char *host, const char *const *allowed, int allowedCount);

// At most one call per interval (e.g. a lookup that blocks the base for a second). millis() wrap-safe.
class RateGate {
 public:
  explicit RateGate(uint32_t intervalMs) : interval_(intervalMs) {}
  bool take(uint32_t now) {               // true = allowed now (and the interval starts again)
    if (used_ && now - last_ < interval_) return false;
    used_ = true;
    last_ = now;
    return true;
  }
  uint32_t waitMs(uint32_t now) const { return used_ && now - last_ < interval_ ? interval_ - (now - last_) : 0; }
 private:
  uint32_t interval_, last_ = 0;
  bool used_ = false;
};

}  // namespace nf
