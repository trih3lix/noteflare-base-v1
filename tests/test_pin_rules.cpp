#include "harness.h"
#include "../firmware/base_station/src/pin_rules.h"
#include <cstring>

using namespace nf;

static bool fmt(const char *s) { return pinFormatOk(s, strlen(s)); }
static bool match(const char *g, const char *p) { return pinMatches(g, strlen(g), p, strlen(p)); }

TEST(new_pin_format) {
  CHECK(fmt(""));
  CHECK(fmt("1234"));
  CHECK(fmt("12345678"));
  CHECK(!fmt("5"));
  CHECK(!fmt("123"));
  CHECK(!fmt("123456789"));
  CHECK(!fmt("12a4"));
  CHECK(!fmt("12 34"));
}

TEST(pin_compare) {
  CHECK(match("1234", "1234"));
  CHECK(!match("1235", "1234"));
  CHECK(!match("123", "1234"));
  CHECK(!match("12345", "1234"));
  CHECK(!match("", "1234"));
  CHECK(match("anything", ""));            // no PIN set
  CHECK(!pinMatches(nullptr, 4, "1234", 4));
}

TEST(five_wrong_pins_lock_that_client_only) {
  PinThrottle t;
  const uint32_t A = 0x0A00000A, B = 0x0A00000B;
  for (int i = 0; i < 4; i++) { CHECK_EQ(t.retryMs(A, 1000), 0); t.failed(A, 1000); }
  CHECK_EQ(t.retryMs(A, 1000), 0);
  t.failed(A, 1000);                         // the 5th
  CHECK_EQ(t.retryMs(A, 1000), 30000);
  CHECK_EQ(t.retryMs(A, 21000), 10000);
  CHECK_EQ(t.retryMs(B, 1000), 0);           // someone else is not affected
  CHECK_EQ(t.retryMs(A, 31000), 0);          // and it clears by itself
}

TEST(right_pin_resets_the_count) {
  PinThrottle t;
  const uint32_t A = 1;
  for (int i = 0; i < 4; i++) t.failed(A, 0);
  t.succeeded(A, 0);
  for (int i = 0; i < 4; i++) t.failed(A, 0);
  CHECK_EQ(t.retryMs(A, 0), 0);
}

TEST(many_addresses_trip_the_global_limit_but_not_the_operator) {
  PinThrottle t;
  const uint32_t OP = 99;
  t.succeeded(OP, 0);                        // the operator unlocked earlier
  for (uint32_t ip = 1; ip <= 20; ip++) t.failed(ip, 1000);   // 20 guessers, one wrong PIN each
  CHECK(t.retryMs(500, 1000) > 0);           // a new address: refused
  CHECK(t.retryMs(3, 1000) > 0);
  CHECK_EQ(t.retryMs(OP, 1000), 0);          // the operator still gets in
  CHECK_EQ(t.retryMs(500, 31000), 0);
}

TEST(global_window_resets) {
  PinThrottle t;
  for (uint32_t i = 0; i < 19; i++) t.failed(i, 0);
  for (uint32_t i = 0; i < 19; i++) t.failed(100 + i, 30000);   // a new window: 19 again, no lock
  CHECK_EQ(t.retryMs(500, 30000), 0);
}

TEST(locked_slots_are_kept_when_the_table_fills) {
  PinThrottle t;
  for (int i = 0; i < 5; i++) t.failed(7, 0);          // client 7 locked
  for (uint32_t ip = 100; ip < 100 + 2 * PinThrottle::SLOTS; ip++) t.failed(ip, 10);   // many others
  CHECK(t.retryMs(7, 20) > 0);                          // still locked: not pushed out
}

TEST(throttle_wraps_safely) {
  PinThrottle t;
  for (int i = 0; i < 5; i++) t.failed(1, 0xFFFFF000u);
  CHECK(t.retryMs(1, 0x00000100u) > 0);                // 4.3 s later, across the wrap
  CHECK_EQ(t.retryMs(1, 0x00007000u), 0);              // 32.8 s later
}
