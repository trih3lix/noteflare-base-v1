// Checks for settings read back from flash (NVS). Plain C++ (no Arduino headers), tested on the PC.
// A value written by another build, or a corrupted entry, must never reach the code that uses it
// as an array index (mode, effect, palette, ...): it is replaced by the default instead.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace nf {

// A number is usable if it is inside lo..hi and, for a field with names, below the number of names.
bool loadedNumberOk(uint32_t v, uint32_t lo, uint32_t hi, uint8_t nameCount);
inline bool loadedColorOk(uint32_t v) { return v <= 0xFFFFFFUL; }

enum class TextRule : uint8_t { ANY, DIGITS, HOSTNAME };   // HOSTNAME: letters, digits and '-'
bool loadedTextOk(const char *s, size_t len, uint32_t lo, uint32_t hi, TextRule rule);

}  // namespace nf
