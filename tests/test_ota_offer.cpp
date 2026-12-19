#include "harness.h"
#include "../firmware/base_station/src/ota_offer.h"
#include <cstring>
#include <cstddef>

using namespace nf;

static uint32_t seed = 1;
static uint32_t lcg() { seed = seed * 1103515245u + 12345u; return seed >> 8; }

TEST(offer_layout_is_the_glasses_layout) {
  CHECK_EQ(sizeof(OtaOffer), 66);
  CHECK_EQ(offsetof(OtaOffer, ssid), 5);
  CHECK_EQ(offsetof(OtaOffer, pass), 29);
  CHECK_EQ(offsetof(OtaOffer, md5), 45);
  CHECK_EQ(offsetof(OtaOffer, size), 61);
  CHECK_EQ(offsetof(OtaOffer, channel), 65);
}

TEST(offer_has_a_fresh_password_that_fits) {
  uint8_t md5[16];
  for (int i = 0; i < 16; i++) md5[i] = i;
  OtaOffer a, b;
  buildOffer(a, 1, "NoteFlare-AB12", md5, 1234567, 6, lcg);
  buildOffer(b, 1, "NoteFlare-AB12", md5, 1234567, 6, lcg);
  CHECK(memcmp(a.magic, "PNU", 3) == 0);
  CHECK_EQ(a.version, 1);
  CHECK_EQ(a.group, 1);
  CHECK(strcmp(a.ssid, "NoteFlare-AB12-up") == 0);
  CHECK_EQ(strlen(a.pass), OFFER_PASS_LEN);       // terminated inside the 16 bytes
  CHECK(memcmp(a.pass, b.pass, sizeof a.pass) != 0);   // a new one every time
  for (int i = 0; i < OFFER_PASS_LEN; i++) CHECK(strchr("abcdefghijkmnpqrstuvwxyz23456789", a.pass[i]));
  CHECK(memcmp(a.md5, md5, 16) == 0);
  CHECK_EQ(a.size, 1234567);
  CHECK_EQ(a.channel, 6);
}

TEST(long_hotspot_name_is_cut_and_terminated) {
  OtaOffer o;
  buildOffer(o, 1, "AVeryLongHotspotNameThatGoesOn", nullptr, 0, 1, lcg);
  CHECK_EQ(strlen(o.ssid), sizeof o.ssid - 1);
  CHECK_EQ(o.ssid[sizeof o.ssid - 1], 0);
}
