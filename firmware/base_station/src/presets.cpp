#include "presets.h"
#include <string.h>

namespace nf {

const char *const LOOK_KEYS[] = {"effect", "palette", "color", "palette_black", "color_black", "background",
                                 "brightness", "glasses_bright", "fade_ms", "spread", "speed", "beat_level",
                                 "mod_sparkle"};
const int LOOK_KEY_COUNT = sizeof LOOK_KEYS / sizeof LOOK_KEYS[0];

bool isLookKey(const char *key, size_t len) {
  if (!key) return false;
  for (int i = 0; i < LOOK_KEY_COUNT; i++)
    if (strlen(LOOK_KEYS[i]) == len && memcmp(LOOK_KEYS[i], key, len) == 0) return true;
  return false;
}

bool lookNameOk(const char *s, size_t len) {
  if (!s || len < 1 || len > LOOK_NAME_MAX || s[0] == ' ' || s[len - 1] == ' ') return false;
  for (size_t i = 0; i < len; i++) {
    char c = s[i];
    if (c < 0x20 || c > 0x7E || c == '"' || c == '\\' || c == '<' || c == '>') return false;
  }
  return true;
}

int forEachLookPair(const char *text, size_t len,
                    void (*fn)(const char *k, size_t kl, const char *v, size_t vl, void *ctx), void *ctx) {
  if (!text || !fn) return 0;
  int n = 0;
  size_t i = 0;
  while (i < len) {
    size_t end = i;
    while (end < len && text[end] != '\n') end++;
    size_t lineEnd = end;
    if (lineEnd > i && text[lineEnd - 1] == '\r') lineEnd--;
    const char *eq = (const char *)memchr(text + i, '=', lineEnd - i);
    if (eq) {
      size_t kl = eq - (text + i);
      if (isLookKey(text + i, kl)) {
        fn(text + i, kl, eq + 1, lineEnd - (eq + 1 - text), ctx);
        n++;
      }
    }
    i = end + 1;
  }
  return n;
}

}  // namespace nf
