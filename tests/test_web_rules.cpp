#include "harness.h"
#include "../firmware/base_station/src/web_rules.h"

using nf::hostAllowed;

static const char *const NAMES[] = {"192.168.1.40", "192.168.4.1", "noteflare.local", "noteflare", ""};

TEST(own_names_and_addresses_pass) {
  CHECK(hostAllowed("192.168.1.40", NAMES, 5));
  CHECK(hostAllowed("192.168.4.1", NAMES, 5));
  CHECK(hostAllowed("noteflare.local", NAMES, 5));
  CHECK(hostAllowed("NoteFlare.Local", NAMES, 5));
  CHECK(hostAllowed("noteflare.local:80", NAMES, 5));
  CHECK(hostAllowed("noteflare.local.", NAMES, 5));
  CHECK(hostAllowed("noteflare", NAMES, 5));
}

TEST(other_names_are_refused) {
  CHECK(!hostAllowed("evil.example", NAMES, 5));
  CHECK(!hostAllowed("noteflare.local.evil.example", NAMES, 5));
  CHECK(!hostAllowed("192.168.1.4", NAMES, 5));       // a prefix of our address
  CHECK(!hostAllowed("192.168.1.400", NAMES, 5));
  CHECK(!hostAllowed("[::1]", NAMES, 5));
  CHECK(!hostAllowed(":80", NAMES, 5));
  CHECK(!hostAllowed(".", NAMES, 5));
}

TEST(missing_host_is_not_a_browser) {
  CHECK(hostAllowed("", NAMES, 5));
  CHECK(hostAllowed(nullptr, NAMES, 5));
}

TEST(empty_allowed_entries_never_match) {
  static const char *const NONE[] = {"", nullptr};
  CHECK(!hostAllowed("x", NONE, 2));
}
