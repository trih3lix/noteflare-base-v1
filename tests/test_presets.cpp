#include "harness.h"
#include "../firmware/base_station/src/presets.h"
#include <cstring>
#include <string>
#include <vector>

using namespace nf;

static bool name(const char *s) { return lookNameOk(s, strlen(s)); }

TEST(look_names) {
  CHECK(name("Ballad"));
  CHECK(name("Set 2 - opener"));
  CHECK(name("1234567890123456"));
  CHECK(!name(""));
  CHECK(!name("12345678901234567"));
  CHECK(!name(" lead"));
  CHECK(!name("lead "));
  CHECK(!name("a\"b"));
  CHECK(!name("<b>"));
  CHECK(!name("tab\there"));
}

TEST(look_keys_only) {
  CHECK(isLookKey("effect", 6));
  CHECK(isLookKey("glasses_bright", 14));
  CHECK(!isLookKey("wifi_pass", 9));
  CHECK(!isLookKey("pin", 3));
  CHECK(!isLookKey("mode", 4));
  CHECK(!isLookKey("effec", 5));
  CHECK(!isLookKey(nullptr, 0));
}

static void collect(const char *k, size_t kl, const char *v, size_t vl, void *ctx) {
  ((std::vector<std::string> *)ctx)->push_back(std::string(k, kl) + "|" + std::string(v, vl));
}

TEST(pairs_parse_and_skip_non_look_keys) {
  const char *t = "effect=2\npin=1234\ncolor=#ff5000\r\nwifi_pass=secret\nbogus\nspread=\nspeed=60";
  std::vector<std::string> got;
  int n = forEachLookPair(t, strlen(t), collect, &got);
  CHECK_EQ(n, 4);
  CHECK(got[0] == "effect|2");
  CHECK(got[1] == "color|#ff5000");
  CHECK(got[2] == "spread|");
  CHECK(got[3] == "speed|60");
}

TEST(program_change_slots) {
  CHECK_EQ(lookForProgram(4), 0);    // PC 5: an effect
  CHECK_EQ(lookForProgram(7), 0);    // PC 8: nothing
  CHECK_EQ(lookForProgram(8), 1);    // PC 9: look 1
  CHECK_EQ(lookForProgram(15), 8);   // PC 16: look 8
  CHECK_EQ(lookForProgram(16), 0);
}
