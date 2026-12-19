// Firmware updates over Wi-Fi (no USB needed after the first flash with an OTA partition layout).
//
// Base:    the page uploads a base .bin to /api/ota/base; it's written to the spare app slot and the
//          base restarts into it. A file built for the wrong chip is refused.
// Glasses: the glasses aren't on Wi-Fi, so the base relays:
//          1. the page uploads a glasses .bin to /api/ota/glasses; the base keeps it in its own spare
//             app slot (the one a base update would use next) and works out its MD5;
//          2. "Send to glasses" (/api/ota/offer) opens a short-lived hidden Wi-Fi network on the
//             base's channel with a one-time password, and broadcasts an OtaOffer over ESP-NOW twice
//             a second: network name, password, size and MD5;
//          3. glasses that don't already have that MD5, aren't playing and have the battery for it
//             join, download /fw/glasses.bin, check the MD5, install, restart, and report the
//             first bytes of the MD5 in their status so the page can tick them off.
//          The offer ends after OFFER_MS, or when the page stops it.
//          On the setup hotspot the base can't run a second network, so for the offer it swaps the hotspot
//          for the hidden update network (phones drop off) for OFFER_HOTSPOT_MS, then brings the hotspot back.
//          The hotspot password itself never goes out over ESP-NOW.
#pragma once
#include <Update.h>
#include <MD5Builder.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include "src/ota_offer.h"

const uint32_t OFFER_MS      = 20UL * 60 * 1000;   // how long the glasses update stays open (~25 s per pair, one at a time)
const uint32_t OFFER_HOTSPOT_MS = 5UL * 60 * 1000;  // the same, from the setup hotspot (phones are off it meanwhile)
const uint32_t OFFER_SWAP_DELAY_MS = 600;          // hotspot: answer the page first, then swap the network
const uint16_t CHIP_ID_S3    = 9;                  // esp_image_header_t.chip_id
const uint16_t CHIP_ID_C3    = 5;

using nf::OtaOffer;   // src/ota_offer.h

// The stored glasses image (in the base's spare app slot) and the current offer
struct {
  uint32_t size = 0;            // 0 = none
  uint8_t  md5[16];
  char     md5Hex[33] = "";
  uint8_t  fw[2] = {0, 0};      // version read from the image's app description, if it has one
} glassesImg;
uint32_t offerUntil = 0;        // millis(); 0 = not offering
bool     offerAp = false;       // we opened the AP for the offer (and close it after)
bool     offerSwapped = false;  // the setup hotspot was replaced by the update network (brought back after)
uint32_t offerSwapAt = 0;       // hotspot: when to swap (millis(); 0 = no swap waiting)
// The offer the radio task broadcasts (other core): built whole in startOffer(), then published under offerLock
OtaOffer offer;
bool     offerLive = false;
portMUX_TYPE offerLock = portMUX_INITIALIZER_UNLOCKED;
void stopOffer();
Preferences otaPrefs;
String   otaError;              // last upload problem, for the page
uint32_t otaReceived = 0;       // bytes of the upload in progress
uint32_t lastServeMs = 0;       // how long the last glasses download took, for the page

const esp_partition_t *spareSlot() { return esp_ota_get_next_update_partition(nullptr); }

uint16_t imageChip(const uint8_t *buf, size_t len) { return len >= 14 && buf[0] == 0xE9 ? buf[12] | buf[13] << 8 : 0xFFFF; }

void loadGlassesImg() {
  otaPrefs.begin("ota", true);
  glassesImg.size = otaPrefs.getUInt("gsize", 0);
  if (glassesImg.size) {
    otaPrefs.getBytes("gmd5", glassesImg.md5, 16);
    otaPrefs.getBytes("gfw", glassesImg.fw, 2);
  }
  otaPrefs.end();
  // the slot may have been reused by a base update since
  const esp_partition_t *p = spareSlot();
  uint8_t head[16];
  if (glassesImg.size && (!p || esp_partition_read(p, 0, head, sizeof head) != ESP_OK || imageChip(head, sizeof head) != CHIP_ID_C3))
    glassesImg.size = 0;
  for (int i = 0; i < 16; i++) sprintf(glassesImg.md5Hex + 2 * i, "%02x", glassesImg.md5[i]);
  if (!glassesImg.size) glassesImg.md5Hex[0] = 0;
}

void forgetGlassesImg() {
  glassesImg.size = 0;
  glassesImg.md5Hex[0] = 0;
  otaPrefs.begin("ota", false);
  otaPrefs.putUInt("gsize", 0);
  otaPrefs.end();
}

String otaJson() {
  const esp_partition_t *run = esp_ota_get_running_partition();
  String s = "{\"slot\":\"" + String(run ? run->label : "?") + "\"";
  s += ",\"glasses_size\":" + String(glassesImg.size);
  s += ",\"glasses_md5\":\"" + String(glassesImg.md5Hex) + "\"";
  s += ",\"glasses_fw\":\"" + (glassesImg.fw[0] || glassesImg.fw[1] ? String(glassesImg.fw[0]) + "." + String(glassesImg.fw[1]) : String("")) + "\"";
  s += ",\"offer_s\":" + String(offerUntil ? (offerUntil - millis()) / 1000 : 0);
  s += ",\"last_serve_ms\":" + String(lastServeMs);
  wifi_ps_type_t ps = WIFI_PS_NONE;
  esp_wifi_get_ps(&ps);
  s += ",\"ps\":" + String((int)ps);
  s += ",\"error\":\"" + jsonEscape(otaError) + "\"}";
  return s;
}

// Firmware uploads (base and glasses): only from the page or ota_push.ps1, and only once a PIN is set.
// Sets otaError ("locked" = wrong/missing PIN, answered with 403) and returns false when refused.
bool uploadAllowed() {
  if (const char *why = requestProblem()) { otaError = why; return false; }
  if (!cfg.pin.length()) { otaError = "Set a settings PIN first (Security, on this page): firmware uploads need one"; return false; }
  String why;
  PinCheck c = checkPin(why);
  if (c == PIN_WAIT) { otaError = why; return false; }
  if (c == PIN_WRONG) { otaError = "locked"; return false; }
  return true;
}

// ---- Base update ----

void handleBaseUpload() {
  HTTPUpload &up = web.upload();
  if (up.status == UPLOAD_FILE_START) {
    otaError = "";
    otaReceived = 0;
    if (!uploadAllowed()) return;
    stopOffer();                   // the spare slot is about to be overwritten
    forgetGlassesImg();
    if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) otaError = "Couldn't start the update: " + String(Update.errorString());
  } else if (up.status == UPLOAD_FILE_WRITE && !otaError.length()) {
    if (otaReceived == 0 && imageChip(up.buf, up.currentSize) != CHIP_ID_S3) {
      otaError = imageChip(up.buf, up.currentSize) == CHIP_ID_C3 ? "That's the glasses firmware. Use \"Load glasses firmware\" for it."
                                                                 : "That isn't a base firmware file (.bin for the ESP32-S3).";
      Update.abort();
      return;
    }
    if (Update.write(up.buf, up.currentSize) != up.currentSize) { otaError = "Write failed: " + String(Update.errorString()); Update.abort(); }
    otaReceived += up.currentSize;
  } else if (up.status == UPLOAD_FILE_END && !otaError.length()) {
    if (!Update.end(true)) otaError = "The file didn't check out: " + String(Update.errorString());
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    otaError = "Upload cut off";
  }
}

void handleBaseDone() {
  if (otaError == "locked") return sendLocked();
  if (otaError.length()) return sendJson("{\"error\":\"" + jsonEscape(otaError) + "\"}", 400);
  sendJson("{\"ok\":true,\"restart\":true}");
  restartAt = millis() + 800;
}

// ---- Glasses image: stored in the spare slot ----

MD5Builder uploadMd5;

// The glasses firmware carries the text "PNGLASSES-FW M.m" (FW_TAG in glasses.ino): find it
void findGlassesVersion(const esp_partition_t *p) {
  static const char TAG[] = "PNGLASSES-FW ";
  const int T = sizeof TAG - 1;
  static uint8_t buf[4096 + 32];
  glassesImg.fw[0] = glassesImg.fw[1] = 0;
  for (uint32_t at = 0; at < glassesImg.size; at += 4096) {
    uint32_t n = min<uint32_t>(sizeof buf, glassesImg.size - at);
    if (esp_partition_read(p, at, buf, n) != ESP_OK) return;
    for (uint32_t i = 0; i + T + 3 < n; i++)
      if (buf[i] == 'P' && memcmp(buf + i, TAG, T) == 0) {
        int ma = 0, mi = 0;
        if (sscanf((const char *)buf + i + T, "%d.%d", &ma, &mi) == 2) { glassesImg.fw[0] = ma; glassesImg.fw[1] = mi; }
        return;
      }
  }
}

void handleGlassesUpload() {
  HTTPUpload &up = web.upload();
  const esp_partition_t *p = spareSlot();
  if (up.status == UPLOAD_FILE_START) {
    otaError = "";
    otaReceived = 0;
    if (!uploadAllowed()) return;
    if (!p) { otaError = "This base has no spare firmware slot (flash it once over USB with the OTA layout)"; return; }
    stopOffer();
    forgetGlassesImg();
    uploadMd5.begin();
  } else if (up.status == UPLOAD_FILE_WRITE && !otaError.length()) {
    if (otaReceived == 0 && imageChip(up.buf, up.currentSize) != CHIP_ID_C3) {
      otaError = imageChip(up.buf, up.currentSize) == CHIP_ID_S3 ? "That's the base firmware. Use \"Update the base\" for it."
                                                                 : "That isn't a glasses firmware file (.bin for the ESP32-C3).";
      return;
    }
    if (otaReceived + up.currentSize > p->size) { otaError = "File too big"; return; }
    // erase each 4 KB sector as the data reaches it (no long pause up front)
    uint32_t end = otaReceived + up.currentSize;
    for (uint32_t s = (otaReceived + 4095) & ~4095UL; s < end; s += 4096) esp_partition_erase_range(p, s, 4096);
    if (otaReceived == 0) esp_partition_erase_range(p, 0, 4096);
    if (esp_partition_write(p, otaReceived, up.buf, up.currentSize) != ESP_OK) { otaError = "Write failed"; return; }
    uploadMd5.add(up.buf, up.currentSize);
    otaReceived = end;
  } else if (up.status == UPLOAD_FILE_END && !otaError.length()) {
    if (otaReceived < 1024) { otaError = "File too small"; return; }
    uploadMd5.calculate();
    uploadMd5.getBytes(glassesImg.md5);
    glassesImg.size = otaReceived;
    findGlassesVersion(p);
    otaPrefs.begin("ota", false);
    otaPrefs.putUInt("gsize", glassesImg.size);
    otaPrefs.putBytes("gmd5", glassesImg.md5, 16);
    otaPrefs.putBytes("gfw", glassesImg.fw, 2);
    otaPrefs.end();
    for (int i = 0; i < 16; i++) sprintf(glassesImg.md5Hex + 2 * i, "%02x", glassesImg.md5[i]);
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    otaError = "Upload cut off";
  }
}

void handleGlassesDone() {
  if (otaError == "locked") return sendLocked();
  if (otaError.length()) return sendJson("{\"error\":\"" + jsonEscape(otaError) + "\"}", 400);
  sendJson(otaJson());
}

// The glasses download it from here (only while an offer is open)
void handleGlassesBin() {
  const esp_partition_t *p = spareSlot();
  if (!offerUntil || !glassesImg.size || !p) return web.send(404, "text/plain", "No update on offer");
  WiFiClient c = web.client();
  web.setContentLength(glassesImg.size);
  web.send(200, "application/octet-stream", "");
  static uint8_t buf[4096];
  otaServing = true;   // the radio task sends the glasses frames 5x a second instead of 40 meanwhile
  uint32_t t0 = millis();
  for (uint32_t at = 0; at < glassesImg.size && c.connected();) {
    uint32_t n = min<uint32_t>(sizeof buf, glassesImg.size - at);
    if (esp_partition_read(p, at, buf, n) != ESP_OK) break;
    if (c.write(buf, n) != n) break;
    at += n;
  }
  otaServing = false;
  lastServeMs = millis() - t0;
}

// ---- The offer ----

void stopOffer() {
  portENTER_CRITICAL(&offerLock);
  offerLive = false;
  portEXIT_CRITICAL(&offerLock);
  offerUntil = 0;
  offerSwapAt = 0;
  if (offerSwapped || offerAp) radioPause(15000);   // the network change is not a dead radio
  if (offerSwapped) {   // give the phones their setup hotspot back
    offerSwapped = false;
    WiFi.softAP(apName.c_str(), cfg.apPass.c_str(), HOTSPOT_CHANNEL);
    if (LogSerial) LogSerial.println("Glasses update closed, setup hotspot back on");
  }
  if (offerAp) {
    offerAp = false;
    WiFi.softAPdisconnect(true);
    if (netState == NET_ONLINE) WiFi.mode(WIFI_STA);
    else if (netState == NET_RADIO) { WiFi.mode(WIFI_STA); esp_wifi_set_channel(HOTSPOT_CHANNEL, WIFI_SECOND_CHAN_NONE); }
    if (LogSerial) LogSerial.println("Glasses update closed");
  }
}

uint32_t offerRandom() { return esp_random(); }

void startOffer() {
  stopOffer();   // a running offer is replaced, never edited in place
  bool hotspot = netState == NET_HOTSPOT;
  uint8_t ch = hotspot ? HOTSPOT_CHANNEL : WiFi.channel();
  if (!ch) ch = HOTSPOT_CHANNEL;
  OtaOffer o;
  nf::buildOffer(o, GROUP, apName.c_str(), glassesImg.md5, glassesImg.size, ch, offerRandom);
  if (hotspot) {
    offerSwapAt = millis() + OFFER_SWAP_DELAY_MS;   // otaLoop swaps once the page has its answer
    if (!offerSwapAt) offerSwapAt = 1;
  } else {
    // a hidden network next to the home Wi-Fi, just for this
    radioPause(15000);
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(o.ssid, o.pass, ch, 1 /* hidden */, 8);
    WiFi.setSleep(false);
    esp_wifi_set_ps(WIFI_PS_NONE);
    offerAp = true;
  }
  portENTER_CRITICAL(&offerLock);
  offer = o;
  offerLive = !hotspot;   // hotspot: goes live when the network has been swapped
  portEXIT_CRITICAL(&offerLock);
  offerUntil = millis() + (hotspot ? OFFER_HOTSPOT_MS : OFFER_MS);
  if (!offerUntil) offerUntil = 1;
  if (LogSerial) LogSerial.printf("Offering glasses firmware %s (%u bytes) on %s, channel %u\n", glassesImg.md5Hex, glassesImg.size, o.ssid, ch);
}

// Called from the radio task: the offer goes out twice a second while it's open
void otaRadioTick(uint32_t now) {
  static uint32_t last = 0;
  if (now - last < 500) return;
  OtaOffer o;
  portENTER_CRITICAL(&offerLock);
  bool live = offerLive;
  if (live) o = offer;
  portEXIT_CRITICAL(&offerLock);
  if (!live) return;
  last = now;
  esp_now_send(BROADCAST, (const uint8_t *)&o, sizeof o);
}

void otaLoop(uint32_t now) {
  if (offerSwapAt && (int32_t)(now - offerSwapAt) >= 0) {   // hotspot: swap to the hidden update network
    offerSwapAt = 0;
    OtaOffer o;
    portENTER_CRITICAL(&offerLock);
    o = offer;
    portEXIT_CRITICAL(&offerLock);
    radioPause(15000);
    WiFi.softAP(o.ssid, o.pass, HOTSPOT_CHANNEL, 1 /* hidden */, 8);
    offerSwapped = true;
    portENTER_CRITICAL(&offerLock);
    offerLive = true;
    portEXIT_CRITICAL(&offerLock);
    if (LogSerial) LogSerial.println("Setup hotspot off while the glasses update (back in 5 min)");
  }
  if (offerUntil && (int32_t)(now - offerUntil) >= 0) stopOffer();
}

void setupOta() {
  loadGlassesImg();
  onApiGet("/api/ota", [] { sendJson(otaJson()); });
  web.on("/api/ota/base", HTTP_POST, handleBaseDone, handleBaseUpload);
  web.on("/api/ota/glasses", HTTP_POST, handleGlassesDone, handleGlassesUpload);
  web.on("/api/ota/offer", HTTP_POST, [] {
    if (!pinOk()) return;
    if (web.arg("on") == "1") {
      if (!glassesImg.size) return sendJson("{\"error\":\"Load the glasses firmware first\"}", 400);
      startOffer();
    } else {
      stopOffer();
    }
    sendJson(otaJson());
  });
  web.on("/fw/glasses.bin", HTTP_GET, handleGlassesBin);
}
