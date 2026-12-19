// The glasses update offer ("PNU" v1), broadcast over ESP-NOW while an update is open. Plain C++, tested on the
// PC. The layout must stay byte-for-byte as the glasses expect it.
//
// The offer names a hidden Wi-Fi network that exists only for this update, with a one-time password. It never
// carries the setup hotspot's password: an ESP-NOW broadcast can be heard by anyone nearby.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace nf {

struct __attribute__((packed)) OtaOffer {
  char     magic[3];   // "PNU"
  uint8_t  version;    // 1
  uint8_t  group;
  char     ssid[24];
  char     pass[16];
  uint8_t  md5[16];
  uint32_t size;
  uint8_t  channel;    // the base's Wi-Fi channel
};
static_assert(sizeof(OtaOffer) == 66, "the glasses read a 66-byte offer");

constexpr int OFFER_PASS_LEN = 12;   // one-time password length (fits pass[16] with its terminator)

// Fills a complete offer: network "<apName>-up" (cut to fit), a fresh OFFER_PASS_LEN-character password
// from rnd(), the image's MD5 and size, and the channel.
void buildOffer(OtaOffer &o, uint8_t group, const char *apName, const uint8_t md5[16], uint32_t size,
                uint8_t channel, uint32_t (*rnd)());

}  // namespace nf
