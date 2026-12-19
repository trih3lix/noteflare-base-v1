// Saved looks ("presets"). Plain C++, tested on the PC (tests/test_presets.cpp).
//
// A look is the settings that decide how notes appear (colours, effect, fade, brightness...), stored as text
// lines "key=value". Recalling one feeds those lines through the normal settings code, so every value is
// checked exactly like one typed on the page. Network, mode, MIDI and PIN settings are never part of a look.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace nf {

constexpr int LOOK_SLOTS = 8;            // slots 1-8; slot 0 = the built-in default look
constexpr size_t LOOK_NAME_MAX = 16;

extern const char *const LOOK_KEYS[];
extern const int LOOK_KEY_COUNT;
bool isLookKey(const char *key, size_t len);

// 1-16 printable ASCII characters, no leading/trailing space, none of " \ < > (they go into JSON and HTML).
bool lookNameOk(const char *s, size_t len);

// Calls fn(key, keyLen, value, valueLen, ctx) for each "key=value" line of text whose key is a look key.
// Other lines are skipped. Returns the number of pairs passed on.
int forEachLookPair(const char *text, size_t len,
                    void (*fn)(const char *k, size_t kl, const char *v, size_t vl, void *ctx), void *ctx);

// Program Change on the control channel: 1-5 pick the effect (unchanged), 9-16 recall look 1-8.
// program = the data byte (0-127, i.e. Program Change number - 1). Returns the slot 1-8, or 0.
inline int lookForProgram(uint8_t program) { return program >= 8 && program <= 15 ? program - 7 : 0; }

}  // namespace nf
