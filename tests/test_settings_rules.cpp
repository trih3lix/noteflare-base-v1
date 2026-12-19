#include "harness.h"
#include "../firmware/base_station/src/settings_rules.h"
#include <cstring>

using namespace nf;

TEST(numbers_inside_the_range) {
  CHECK(loadedNumberOk(0, 0, 2, 3));
  CHECK(loadedNumberOk(2, 0, 2, 3));
  CHECK(!loadedNumberOk(3, 0, 2, 3));     // mode 3: would index past MODE_NAMES / the mode colours
  CHECK(!loadedNumberOk(255, 0, 2, 3));
  CHECK(loadedNumberOk(16, 0, 16, 0));    // no names: only the range counts
  CHECK(!loadedNumberOk(1, 2, 60, 0));    // below lo
  CHECK(!loadedNumberOk(1201, 1, 1200, 0));
}

TEST(names_limit_tighter_than_the_range) {
  CHECK(!loadedNumberOk(2, 0, 5, 2));     // range says fine, only 2 names
  CHECK(loadedNumberOk(1, 0, 5, 2));
}

TEST(colors) {
  CHECK(loadedColorOk(0));
  CHECK(loadedColorOk(0xFFFFFF));
  CHECK(!loadedColorOk(0x1000000));
}

static bool text(const char *s, uint32_t lo, uint32_t hi, TextRule r) { return loadedTextOk(s, strlen(s), lo, hi, r); }

TEST(text_lengths_and_rules) {
  CHECK(text("", 0, 8, TextRule::DIGITS));
  CHECK(text("1234", 0, 8, TextRule::DIGITS));
  CHECK(!text("12a4", 0, 8, TextRule::DIGITS));
  CHECK(!text("123456789", 0, 8, TextRule::DIGITS));
  CHECK(text("noteflare-2", 1, 24, TextRule::HOSTNAME));
  CHECK(!text("", 1, 24, TextRule::HOSTNAME));
  CHECK(!text("note flare", 1, 24, TextRule::HOSTNAME));
  CHECK(!text("short", 8, 63, TextRule::ANY));   // hotspot password under 8 characters
  CHECK(text("noteflare", 8, 63, TextRule::ANY));
  CHECK(loadedTextOk(nullptr, 0, 0, 10, TextRule::ANY));
}
