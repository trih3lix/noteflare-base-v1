#include "pin_rules.h"

namespace nf {

bool pinFormatOk(const char *s, size_t len) {
  if (len == 0) return true;
  if (len < 4 || len > 8 || !s) return false;
  for (size_t i = 0; i < len; i++)
    if (s[i] < '0' || s[i] > '9') return false;
  return true;
}

bool pinMatches(const char *given, size_t givenLen, const char *pin, size_t pinLen) {
  if (!pinLen) return true;   // no PIN set
  if (!given) givenLen = 0;
  unsigned diff = givenLen != pinLen;
  for (size_t i = 0; i < pinLen; i++) {
    char g = i < givenLen ? given[i] : 0;
    diff |= (unsigned)(g ^ pin[i]);
  }
  return diff == 0;
}

PinThrottle::Slot *PinThrottle::find(uint32_t ip) {
  for (Slot &s : s_)
    if (s.on && s.ip == ip) return &s;
  return nullptr;
}

PinThrottle::Slot &PinThrottle::slotFor(uint32_t ip, uint32_t now) {
  Slot *s = find(ip);
  if (!s) {   // a free slot, else the least recently used plain one; locked and trusted clients are kept longest
    auto rank = [&](const Slot &c) { return (c.locked ? 2 : 0) + (trusted(&c, now) ? 1 : 0); };
    Slot *pick = nullptr;
    for (Slot &c : s_) {
      if (!c.on) { pick = &c; break; }
      if (!pick || rank(c) < rank(*pick) || (rank(c) == rank(*pick) && c.used < pick->used)) pick = &c;
    }
    *pick = Slot();
    pick->on = true;
    pick->ip = ip;
    s = pick;
  }
  s->used = ++tick_;
  return *s;
}

bool PinThrottle::trusted(const Slot *s, uint32_t now) const { return s && s->good && now - s->goodAt < TRUST_MS; }

uint32_t PinThrottle::retryMs(uint32_t ip, uint32_t now) {
  Slot *s = find(ip);
  uint32_t wait = 0;
  if (s && s->locked) {
    if ((int32_t)(now - s->lockUntil) >= 0) s->locked = false;
    else wait = s->lockUntil - now;
  }
  if (gLocked_) {
    if ((int32_t)(now - gUntil_) >= 0) gLocked_ = false;
    else if (!trusted(s, now) && gUntil_ - now > wait) wait = gUntil_ - now;
  }
  return wait;
}

void PinThrottle::failed(uint32_t ip, uint32_t now) {
  Slot &s = slotFor(ip, now);
  if (++s.fails >= MAX_FAILS) {
    s.fails = 0;
    s.locked = true;
    s.lockUntil = now + LOCK_MS;
  }
  if (!winOn_ || now - winStart_ >= WINDOW_MS) { winOn_ = true; winStart_ = now; winFails_ = 0; }
  if (++winFails_ >= GLOBAL_MAX) {
    winFails_ = 0;
    gLocked_ = true;
    gUntil_ = now + LOCK_MS;
  }
}

void PinThrottle::succeeded(uint32_t ip, uint32_t now) {
  Slot &s = slotFor(ip, now);
  s.fails = 0;
  s.good = true;
  s.goodAt = now;
}

}  // namespace nf
