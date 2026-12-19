#include "ota_offer.h"
#include <stdio.h>
#include <string.h>

namespace nf {

void buildOffer(OtaOffer &o, uint8_t group, const char *apName, const uint8_t md5[16], uint32_t size,
                uint8_t channel, uint32_t (*rnd)()) {
  static const char A[] = "abcdefghijkmnpqrstuvwxyz23456789";   // no 0/O, 1/l
  memset(&o, 0, sizeof o);
  memcpy(o.magic, "PNU", 3);
  o.version = 1;
  o.group = group;
  snprintf(o.ssid, sizeof o.ssid, "%s-up", apName ? apName : "NoteFlare");
  for (int i = 0; i < OFFER_PASS_LEN; i++) o.pass[i] = A[rnd() % (sizeof A - 1)];
  if (md5) memcpy(o.md5, md5, 16);
  o.size = size;
  o.channel = channel;
}

}  // namespace nf
