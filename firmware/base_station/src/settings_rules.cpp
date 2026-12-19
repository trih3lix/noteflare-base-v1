#include "settings_rules.h"

namespace nf {

bool loadedNumberOk(uint32_t v, uint32_t lo, uint32_t hi, uint8_t nameCount) {
  if (v < lo || v > hi) return false;
  return !nameCount || v < nameCount;
}

bool loadedTextOk(const char *s, size_t len, uint32_t lo, uint32_t hi, TextRule rule) {
  if (len < lo || len > hi) return false;
  if (!s) return len == 0;
  for (size_t i = 0; i < len; i++) {
    char c = s[i];
    bool digit = c >= '0' && c <= '9';
    bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
    if (rule == TextRule::DIGITS && !digit) return false;
    if (rule == TextRule::HOSTNAME && !digit && !letter && c != '-') return false;
  }
  return true;
}

}  // namespace nf
