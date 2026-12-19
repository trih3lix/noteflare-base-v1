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

}  // namespace nf
