#include "web_rules.h"
#include <string.h>

namespace nf {

static char lower(char c) { return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c; }

bool hostAllowed(const char *host, const char *const *allowed, int allowedCount) {
  if (!host || !*host) return true;
  size_t n = strlen(host);
  if (host[0] == '[') return false;                  // IPv6 literal: the base doesn't serve IPv6
  const char *colon = (const char *)memchr(host, ':', n);
  if (colon) n = colon - host;                       // drop ":80"
  if (n && host[n - 1] == '.') n--;                  // "noteflare.local." is the same name
  if (!n) return false;
  for (int i = 0; i < allowedCount; i++) {
    const char *a = allowed[i];
    if (!a || !*a || strlen(a) != n) continue;
    bool same = true;
    for (size_t k = 0; k < n && same; k++) same = lower(host[k]) == lower(a[k]);
    if (same) return true;
  }
  return false;
}

}  // namespace nf
