// Wi-Fi, ESP-NOW and the settings web page.
//
// The radio can only be on one channel at a time, and ESP-NOW to the glasses uses whatever
// channel the Wi-Fi is on:
//   Glasses mode      no home Wi-Fi. Setup hotspot "NoteFlare-XXXX" on channel 1 (or, with the
//                     hotspot turned off, ESP-NOW alone on channel 1 like the original firmware).
//   WLED / Both mode  joins the home Wi-Fi, so the channel is the router's. The glasses scan
//                     the channels until they hear the base. If the home Wi-Fi isn't found
//                     within 15 s (on stage, say) the base opens the setup hotspot on channel 1
//                     instead, and keeps retrying the home Wi-Fi: once a minute in WLED-only mode,
//                     every 3 minutes in Both mode while nobody is playing (a router that boots
//                     slower than the base after a power cut).
#pragma once
#include <WebServer.h>
#include <DNSServer.h>
#include <HTTPClient.h>
#include <esp_mac.h>
#include "web_page.h"
#include "src/web_rules.h"
#include "src/pin_rules.h"

void startDemo();           // base_station.ino
String otaJson();           // ota.h
void allNotesOff(int ch);   // base_station.ino
#include <mdns.h>

enum NetState : uint8_t { NET_RADIO, NET_CONNECTING, NET_ONLINE, NET_HOTSPOT };
const char *const NET_NAMES[] = {"radio", "connecting", "online", "hotspot"};

const uint32_t CONNECT_TIMEOUT_MS = 15000;
const uint32_t RETRY_MS           = 60000;
const uint32_t RETRY_BOTH_MS      = 180000;   // Both mode: the retry scan briefly takes the glasses' channel away
const uint8_t  HOTSPOT_CHANNEL    = 1;

NetState  netState = NET_RADIO;
uint32_t  netSince = 0;
uint32_t  restartAt = 0;
uint32_t  offlineSince = 0;
String    apName;
WebServer web(80);
DNSServer dns;
bool      dnsOn = false;

// ---- Status from the glasses (battery, link) ----
struct __attribute__((packed)) GlassesStatus {
  char     magic[3];       // "PNS"
  uint8_t  version;        // 1
  uint8_t  group;
  uint16_t millivolts;
  uint8_t  percent;
  uint8_t  flags;          // bit 0 USB plugged into a computer, bit 1 battery low
  int8_t   baseRssi;
  uint8_t  fw[2];
  uint8_t  lossPct;        // v2: frames from the base that never arrived (no copy of them), % over the last ~5 s
  uint16_t otaTag;         // v3: first 2 bytes of the MD5 of the last over-the-air update installed (0 = none)
  uint8_t  kind;           // v4: what sent it, see CLIENT_KINDS (v1-3 = glasses)
};
const int GLASSES_STATUS_V1 = sizeof(GlassesStatus) - 4, GLASSES_STATUS_V2 = sizeof(GlassesStatus) - 3,
          GLASSES_STATUS_V3 = sizeof(GlassesStatus) - 1;
// Every ESP-NOW wearable sends the same status; only glasses take the base's firmware updates
const char *const CLIENT_KINDS[] = {"glasses", "cuff", "urchin", "pendant"};
const int NUM_CLIENT_KINDS = sizeof CLIENT_KINDS / sizeof CLIENT_KINDS[0];
struct GlassesSeen {
  uint8_t  mac[6];
  GlassesStatus st;
  int8_t   rssi;           // how strongly the base hears these glasses
  uint32_t at;             // millis() of the last report, 0 = slot free
};
const int MAX_GLASSES = 64;   // two class sets; more than this and the longest-silent pair is replaced
const uint32_t GLASSES_GONE_MS = 20000;   // about 3 missed reports (every 5-6 s)
GlassesSeen glassesSeen[MAX_GLASSES];
portMUX_TYPE glassesLock = portMUX_INITIALIZER_UNLOCKED;

bool foreignBaseRecent(uint32_t now) { uint32_t t = foreignBaseAt; return t && now - t < 5000; }

void onRadioReceive(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  if (info && len > 0 && nf::isBaseFrame(data, len, GROUP)) {   // another base: we never hear our own frames
    memcpy(foreignBaseMac, info->src_addr, 6);
    foreignBaseAt = millis() | 1;
    return;
  }
  if ((len != sizeof(GlassesStatus) && len != GLASSES_STATUS_V1 && len != GLASSES_STATUS_V2 &&
       len != GLASSES_STATUS_V3) || !info) return;
  GlassesStatus st = {};
  memcpy(&st, data, len);   // older glasses send no loss byte / update tag / kind: they stay 0 (= glasses)
  const GlassesStatus *s = &st;
  if (memcmp(s->magic, "PNS", 3) != 0 || s->version < 1 || s->group != GROUP) return;
  uint32_t now = millis();
  portENTER_CRITICAL(&glassesLock);
  int slot = -1, spare = -1;   // spare: a free slot, else the pair heard from longest ago
  for (int i = 0; i < MAX_GLASSES; i++) {
    GlassesSeen &g = glassesSeen[i];
    if (g.at && memcmp(g.mac, info->src_addr, 6) == 0) { slot = i; break; }
    if (spare >= 0 && !glassesSeen[spare].at) continue;
    if (!g.at || spare < 0 || now - g.at > now - glassesSeen[spare].at) spare = i;
  }
  if (slot < 0) slot = spare;
  memcpy(glassesSeen[slot].mac, info->src_addr, 6);
  glassesSeen[slot].st = *s;
  glassesSeen[slot].rssi = info->rx_ctrl ? info->rx_ctrl->rssi : 0;
  glassesSeen[slot].at = now ? now : 1;
  portEXIT_CRITICAL(&glassesLock);
}

// Glasses heard from in the last 20 s; lowOnly = only those reporting a low battery
int glassesCount(bool lowOnly = false) {
  int n = 0;
  uint32_t now = millis();
  for (auto &g : glassesSeen)
    if (g.at && now - g.at < GLASSES_GONE_MS && (!lowOnly || (g.st.flags & 2))) n++;
  return n;
}

String glassesJson() {
  String s = "[";
  uint32_t now = millis();
  GlassesSeen copy[MAX_GLASSES];
  portENTER_CRITICAL(&glassesLock);
  memcpy(copy, glassesSeen, sizeof copy);
  portEXIT_CRITICAL(&glassesLock);
  bool first = true;
  for (auto &g : copy) {
    if (!g.at || now - g.at >= GLASSES_GONE_MS) continue;
    char id[5];
    snprintf(id, sizeof id, "%02X%02X", g.mac[4], g.mac[5]);
    s += first ? "{" : ",{";
    first = false;
    s += "\"id\":\"" + String(id) + "\",\"kind\":\"" + String(g.st.kind < NUM_CLIENT_KINDS ? CLIENT_KINDS[g.st.kind] : "other") + "\"";
    s += ",\"pct\":" + String(g.st.percent) + ",\"mv\":" + String(g.st.millivolts);
    s += ",\"usb\":" + String(g.st.flags & 1 ? "true" : "false") + ",\"low\":" + String(g.st.flags & 2 ? "true" : "false");
    s += ",\"rssi\":" + String(g.rssi) + ",\"base_rssi\":" + String(g.st.baseRssi);
    s += ",\"fw\":\"" + String(g.st.fw[0]) + "." + String(g.st.fw[1]) + "\",\"loss\":" + String(g.st.lossPct);
    char tag[5];
    snprintf(tag, sizeof tag, "%02x%02x", g.st.otaTag & 255, g.st.otaTag >> 8);
    s += ",\"ota\":\"" + String(g.st.otaTag ? tag : "") + "\"";
    s += ",\"age\":" + String((now - g.at) / 1000) + "}";
  }
  return s + "]";
}

void addBroadcastPeer(wifi_interface_t ifx) {
  esp_now_del_peer(BROADCAST);
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, BROADCAST, 6);
  peer.channel = 0;   // whatever channel the radio is on
  peer.ifidx = ifx;
  peer.encrypt = false;
  esp_now_add_peer(&peer);
  // Faster rate for the broadcasts (see FAST_RADIO: off, the glasses stopped hearing the base with it)
  if (!FAST_RADIO) return;
  esp_now_rate_config_t rate = {};
  rate.phymode = WIFI_PHY_MODE_11G;
  rate.rate = RADIO_RATE;
  esp_err_t e = esp_now_set_peer_rate_config(BROADCAST, &rate);
  if (e != ESP_OK && LogSerial) LogSerial.printf("ESP-NOW rate not set (%d), using 1 Mbps\n", e);
}

void startMdns() {
  MDNS.end();
  if (MDNS.begin(cfg.hostname.c_str())) MDNS.addService("http", "tcp", 80);
}

void startHotspot() {
  radioPause(15000);   // the switch to the hotspot channel is not a dead radio
  WiFi.setAutoReconnect(false);
  WiFi.disconnect();
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(apName.c_str(), cfg.apPass.c_str(), HOTSPOT_CHANNEL);
  dns.start(53, "*", WiFi.softAPIP());   // phones pop up the settings page when they join
  dnsOn = true;
  addBroadcastPeer(WIFI_IF_AP);
  startMdns();
  netState = NET_HOTSPOT;
  netSince = millis();
  if (LogSerial) LogSerial.printf("Setup hotspot %s on channel %u: http://192.168.4.1\n", apName.c_str(), HOTSPOT_CHANNEL);
}

void wentOnline() {
  if (dnsOn) { dns.stop(); dnsOn = false; }
  if (WiFi.getMode() == WIFI_AP_STA) WiFi.softAPdisconnect(true);
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);            // connecting can turn power save back on (slow web page, slow updates)
  esp_wifi_set_ps(WIFI_PS_NONE);
  addBroadcastPeer(WIFI_IF_STA);
  startMdns();
  netState = NET_ONLINE;
  netSince = millis();
  if (LogSerial) LogSerial.printf("On %s as http://%s.local (%s), channel %d\n", cfg.wifiSsid.c_str(),
                                  cfg.hostname.c_str(), WiFi.localIP().toString().c_str(), WiFi.channel());
}

// ---------- Web page handlers ----------

void sendJson(const String &s, int code = 200) { web.send(code, "application/json", s); }

// ---- Request checks (src/web_rules.*) ----
// Host: the base answers only to its own names and addresses, so a page on another site that points its
// own name at the base (DNS rebinding) can't read or change anything.
bool hostOk() {
  String ip = WiFi.localIP().toString(), ap = WiFi.softAPIP().toString(), local = cfg.hostname + ".local";
  const char *names[] = {ip.c_str(), ap.c_str(), local.c_str(), cfg.hostname.c_str()};
  return nf::hostAllowed(web.hostHeader().c_str(), names, 4);
}
const char *requestProblem() {   // nullptr = fine; for every POST
  if (!hostOk()) return "Refused: open the settings page at the base's own address";
  // A page on another site can send a plain form POST here, but not one with a custom header
  if (web.header("X-NoteFlare") != "1") return "Refused: this request didn't come from the NoteFlare page";
  return nullptr;
}
bool refuse(const char *why) {
  sendJson(String("{\"errors\":[\"") + why + "\"],\"error\":\"" + why + "\"}", 400);
  return false;
}
bool postOk() { const char *p = requestProblem(); return p ? refuse(p) : true; }

// ---- Settings PIN (src/pin_rules.*) ----
// The page and tools/ota_push.ps1 send it in the X-NoteFlare-Pin header; a "pin" field still works.
nf::PinThrottle pinThrottle;
String requestPin() {
  String h = web.header("X-NoteFlare-Pin");
  return h.length() ? h : web.arg("pin");
}
uint32_t clientIp() { return (uint32_t)web.client().remoteIP(); }
bool viaHotspot() { return web.client().localIP() == WiFi.softAPIP(); }   // a phone on the base's own hotspot

enum PinCheck : uint8_t { PIN_OK, PIN_WRONG, PIN_WAIT };
PinCheck checkPin(String &why) {
  if (!cfg.pin.length()) return PIN_OK;
  uint32_t now = millis(), ip = clientIp();
  if (uint32_t w = pinThrottle.retryMs(ip, now)) {
    why = "Too many wrong PINs: try again in " + String((w + 999) / 1000) + " s";
    return PIN_WAIT;
  }
  String given = requestPin();
  if (nf::pinMatches(given.c_str(), given.length(), cfg.pin.c_str(), cfg.pin.length())) {
    pinThrottle.succeeded(ip, now);
    return PIN_OK;
  }
  if (given.length()) pinThrottle.failed(ip, now);   // no PIN at all is not a guess
  return PIN_WRONG;
}
void sendLocked() { sendJson("{\"errors\":[\"Wrong or missing PIN\"],\"locked\":true}", 403); }

// With a PIN set, every change needs it
bool pinOk() {
  if (!postOk()) return false;
  String why;
  switch (checkPin(why)) {
    case PIN_OK:    return true;
    case PIN_WAIT:  return refuse(why.c_str());
    default:        sendLocked(); return false;
  }
}

String statusJson() {
  String s = "{\"mode\":" + String(cfg.mode);
  s += ",\"net\":\"" + String(NET_NAMES[netState]) + "\"";
  s += ",\"ssid\":\"" + jsonEscape(cfg.wifiSsid) + "\"";
  s += ",\"ip\":\"" + WiFi.localIP().toString() + "\"";
  s += ",\"rssi\":" + String(netState == NET_ONLINE ? WiFi.RSSI() : 0);
  s += ",\"channel\":" + String(WiFi.channel());
  s += ",\"hotspot\":\"" + jsonEscape(apName) + "\"";
  s += ",\"wled_ip\":\"" + (wledIp == IPAddress((uint32_t)0) ? String("") : wledIp.toString()) + "\"";
  s += ",\"streaming\":" + String(streaming ? "true" : "false") + ",\"wled_down\":" + String(wledDown ? "true" : "false");
  s += ",\"fps\":" + String((int)lroundf(ddpFps));
  s += ",\"last_note\":" + String(lastNote);
  int sounding = 0;
  bool anyPedal = false;
  for (int i = 0; i < 128; i++) sounding += state.velocity[i] > 0;
  for (int c = 0; c < 16; c++) anyPedal |= pedal[c];
  s += ",\"notes\":" + String(sounding);
  s += ",\"pedal\":" + String(anyPedal ? "true" : "false");
  bool clockOn = lastClockAt && millis() - lastClockAt < 1000;
  s += ",\"bpm\":" + String(clockOn ? (int)lroundf(bpm) : 0);
  s += ",\"clock\":" + String(clockOn && clockRunning ? "true" : "false");
  s += ",\"learn\":" + String(learnStep);
  s += ",\"map_learn\":" + String(mapLearn);
  s += ",\"cfg_rev\":" + String(cfgRev);
  s += ",\"locked\":" + String(cfg.pin.length() ? "true" : "false");
  if (settingsBad.length()) s += ",\"bad_settings\":\"" + jsonEscape(settingsBad) + "\"";
  s += ",\"blackout\":" + String(blackout ? "true" : "false");
  s += ",\"effect_now\":" + String(effectOverride >= 0 ? effectOverride : cfg.effect);
  s += ",\"bright_now\":" + String(brightnessOverride >= 0 ? brightnessOverride : cfg.brightness);
  s += ",\"glasses\":" + glassesJson();
  s += ",\"radio_us\":" + String(radioAirUs) + ",\"radio_frames\":" + String(radioFrames);
  s += ",\"latency_us\":{\"last\":" + String(latency.lastUs) + ",\"avg\":" + String(latency.avgUs) +
       ",\"max\":" + String(latency.maxUs) + "}";
  bool foreign = foreignBaseRecent(millis());
  s += ",\"foreign_base\":" + String(foreign ? "true" : "false");
  if (foreign) {
    char m[18];
    snprintf(m, sizeof m, "%02X:%02X:%02X:%02X:%02X:%02X", foreignBaseMac[0], foreignBaseMac[1], foreignBaseMac[2],
             foreignBaseMac[3], foreignBaseMac[4], foreignBaseMac[5]);
    s += ",\"foreign_mac\":\"" + String(m) + "\"";
  }
  s += ",\"flash_demoted\":" + String(flashLimiter.demoted()) + ",\"strip_limited\":" + String(stripLimiter.limited());
  s += ",\"diag\":{\"fails\":" + String(radioFails) + ",\"err\":" + String(radioLastErr) + ",\"cbs\":" + String(radioCbs) +
       ",\"task_ms_ago\":" + String(millis() - radioTaskTick) + ",\"ddp_fails\":" + String(ddpFails) +
       ",\"wifi\":" + String((int)WiFi.status()) + ",\"heap\":" + String(ESP.getFreeHeap()) +
       ",\"heap_min\":" + String(ESP.getMinFreeHeap()) + ",\"stall_restarts\":" + String(stallRestarts) +
       ",\"stall_err\":" + String(stallLastErr) + ",\"stall_at_s\":" + String(stallAtS) +
       ",\"stall_wifi_ev\":" + String(stallWifiEv) + ",\"stall_mode_err\":" + String(stallModeErr) +
       ",\"stall_ap_err\":" + String(stallApErr) + ",\"reinits\":" + String(stallReinits) +
       ",\"reinit_ok\":" + String(stallReinitOk) +",\"reset\":" + String((int)esp_reset_reason()) +
       ",\"wifi_ev\":" + String(wifiLastEvent) + ",\"wifi_ev_s\":" + String(wifiLastEventAt / 1000) +
       ",\"wifi_stops\":" + String(wifiStops) + ",\"wifi_disc\":" + String(wifiDisconnects) + ",\"internal\":" + String(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)) + "}";
  s += ",\"ota\":" + otaJson();
  s += ",\"uptime\":" + String(millis() / 1000);
  s += ",\"version\":\"" FW_VERSION "\"}";
  return s;
}

// Applies a batch of key=value pairs. Shared by the web page and the serial "set" command.
String applySettings(const String *keys, const String *values, int n, bool &needRestart) {
  String errors = "[";
  needRestart = false;
  uint8_t oldCh = cfg.midiChannel;
  uint16_t oldDrum = cfg.drumMask;
  bool oldSustain = cfg.sustain;
  for (int i = 0; i < n; i++) {
    const Field *f = findField(keys[i]);
    if (!f) continue;
    String err = setField(*f, values[i]);
    if (err.length()) {
      if (errors.length() > 1) errors += ",";
      errors += "\"" + jsonEscape(err) + "\"";
    } else if (f->flags & RESTART) {
      needRestart = true;
    }
    if (keys[i] == "effect" || keys[i] == "ctl_ch") effectOverride = -1;
    if (keys[i] == "brightness" || keys[i] == "ctl_ch") brightnessOverride = -1;
  }
  // Notes held under the old filters would never get their note-off: clear them
  if (cfg.midiChannel != oldCh || cfg.drumMask != oldDrum || cfg.sustain != oldSustain) allNotesOff(-1);
  rebuildMap();
  parseMap(cfg.midiMap);
  settingsDirtyAt = millis();
  return errors + "]";
}

void handleConfigPost() {
  if (!pinOk()) return;
  int n = web.args();
  std::vector<String> keys(n + 1), values(n + 1);
  for (int i = 0; i < n; i++) {
    keys[i] = web.argName(i);
    values[i] = web.arg(i);
    if (keys[i] == "pin") keys[i] = "";   // the PIN that unlocked this request, not a new one
    if (keys[i] == "new_pin") {
      keys[i] = "pin";
      // The FIRST PIN only from a phone on the base's own hotspot (or USB serial): otherwise anyone on the
      // home Wi-Fi could set one before the owner does and lock them out.
      if (!cfg.pin.length() && values[i].length() && !viaHotspot())
        return (void)refuse("Set the first PIN from a phone on the base's hotspot (hold BOOT 3 s), or over USB: set pin 1234");
    }
  }
  bool restart;
  String errors = applySettings(keys.data(), values.data(), n, restart);
  if (restart) {
    saveSettings();
    restartAt = millis() + 800;
  }
  sendJson("{\"errors\":" + errors + ",\"restart\":" + (restart ? "true" : "false") + "}");
}

// The two lookups below stop the base for up to ~3 s (no notes, no strip): PIN when one is set, and each
// at most once per 10 s, so nobody on the network can keep the base frozen.
nf::RateGate wledGate(10000), discoverGate(10000);
bool rateOk(nf::RateGate &g) {
  uint32_t now = millis();
  if (g.take(now)) return true;
  String why = "Busy: try again in " + String((g.waitMs(now) + 999) / 1000) + " s";
  return refuse(why.c_str());
}

// Fetches /json/si (segments + LED count) from the WLED for the "Load segments" button
void handleWledProxy() {
  if (!pinOk() || !rateOk(wledGate)) return;
  String host = web.hasArg("host") && web.arg("host").length() ? web.arg("host") : cfg.wledHost;
  String q = web.arg("q");
  if (q != "si" && q != "info" && q != "state") return sendJson("{\"error\":\"bad query\"}", 400);
  if (netState != NET_ONLINE && netState != NET_HOTSPOT) return sendJson("{\"error\":\"Not on a network\"}");
  IPAddress ip;
  if (!resolveHost(host, ip, 800)) return sendJson("{\"error\":\"Can't find " + jsonEscape(host) + " on the network\"}");
  HTTPClient http;
  http.setConnectTimeout(1000);
  http.setTimeout(1500);
  http.begin("http://" + ip.toString() + "/json/" + q);
  int code = http.GET();
  if (code != 200) {
    http.end();
    return sendJson("{\"error\":\"" + ip.toString() + " didn't answer like a WLED (" + String(code) + ")\"}");
  }
  String body = http.getString();
  http.end();
  sendJson(body);
}

void handleDiscover() {
  if (!pinOk() || !rateOk(discoverGate)) return;
  // The core's queryService() always waits 3 s; 1.2 s finds a WLED on a home network and
  // keeps the pause short (the glasses only notice after 1 s, and recover by themselves)
  String s = "[";
  mdns_result_t *results = nullptr;
  if (mdns_query_ptr("_wled", "_tcp", 1200, 20, &results) == ESP_OK) {
    bool first = true;
    for (mdns_result_t *r = results; r; r = r->next) {
      if (!r->addr || !r->hostname) continue;
      IPAddress ip(r->addr->addr.u_addr.ip4.addr);
      if (!first) s += ",";
      first = false;
      s += "{\"name\":\"" + jsonEscape(r->hostname) + "\",\"ip\":\"" + ip.toString() + "\"}";
    }
    mdns_query_results_free(results);
  }
  sendJson(s + "]");
}

// Scans in the background; the page asks again until the list is ready
void handleScan() {
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return sendJson("{\"busy\":true}");
  if (n < 0 || web.hasArg("new")) {
    WiFi.scanDelete();
    radioPause(15000);   // the scan hops channels: failed glasses sends meanwhile are not a dead radio
    WiFi.scanNetworks(true);
    return sendJson("{\"busy\":true}");
  }
  String s = "[";
  bool first = true;
  for (int i = 0; i < n; i++) {
    String ssid = WiFi.SSID(i);
    if (!ssid.length()) continue;
    bool dup = false;
    for (int j = 0; j < i; j++)
      if (WiFi.SSID(j) == ssid) dup = true;
    if (dup) continue;
    if (!first) s += ",";
    first = false;
    s += "{\"ssid\":\"" + jsonEscape(ssid) + "\",\"rssi\":" + String(WiFi.RSSI(i)) + "}";
  }
  sendJson("{\"networks\":" + s + "]}");
}

// An /api GET that only answers to the base's own names (hostOk)
void onApiGet(const char *uri, std::function<void()> handler) {
  web.on(uri, HTTP_GET, [handler] {
    if (!hostOk()) return (void)refuse("Refused: open the settings page at the base's own address");
    handler();
  });
}

void setupWeb() {
  static const char *HEADERS[] = {"X-NoteFlare", "X-NoteFlare-Pin"};
  web.collectHeaders(HEADERS, 2);
  web.on("/", HTTP_GET, [] { web.send_P(200, "text/html", WEB_PAGE); });
  onApiGet("/api/config", [] { sendJson(settingsJson()); });
  web.on("/api/config", HTTP_POST, handleConfigPost);
  onApiGet("/api/status", [] { sendJson(statusJson()); });
  web.on("/api/wled", HTTP_POST, handleWledProxy);       // POST: they need the PIN and the X-NoteFlare header
  web.on("/api/discover", HTTP_POST, handleDiscover);
  onApiGet("/api/scan", handleScan);
  // Live preview: the current frame as hex RGB, in strip order. Keeps the renderer running
  // for 2 s after each request, even in Glasses mode.
  onApiGet("/api/frame", [] {
    previewUntil = millis() + 2000;
    static const char HEX_DIGITS[] = "0123456789abcdef";
    int bytes = cfg.ledCount * 3;
    String s;
    s.reserve(bytes * 2 + 2);
    if (matrixRows) {
      // A matrix: the picture row by row from the top, whatever the wiring (the page knows the width)
      for (int y = 0; y < matrixRows; y++)
        for (int x = 0; x < lineLen; x++)
          for (int c = 0; c < 3; c++) {
            uint8_t v = matrixPixel(x, y, c);
            s += HEX_DIGITS[v >> 4];
            s += HEX_DIGITS[v & 15];
          }
    } else {
      for (int i = 0; i < bytes; i++) {
        s += HEX_DIGITS[ledBuf[i] >> 4];
        s += HEX_DIGITS[ledBuf[i] & 15];
      }
    }
    web.send(200, "text/plain", s);
  });
  web.on("/api/learn", HTTP_POST, [] { if (!pinOk()) return; learnStep = 1; sendJson("{}"); });
  web.on("/api/test", HTTP_POST, [] { if (!pinOk()) return; testUntil = millis() + 5000; lastActivity = millis(); sendJson("{}"); });
  web.on("/api/reboot", HTTP_POST, [] { if (!pinOk()) return; restartAt = millis() + 500; sendJson("{}"); });
  web.on("/api/demo", HTTP_POST, [] { if (!pinOk()) return; startDemo(); previewUntil = millis() + 2000; sendJson("{}"); });
  web.on("/api/factory", HTTP_POST, [] { if (!pinOk()) return; resetSettings(); restartAt = millis() + 500; sendJson("{}"); });
  web.on("/api/blackout", HTTP_POST, [] {
    if (!pinOk()) return;
    blackout = web.arg("on") == "1";
    changed = true;
    ledsDirty = true;
    sendJson("{}");
  });
  // All off: clears every note, pedal, drum hit and override (a panic button; no PIN needed)
  web.on("/api/panic", HTTP_POST, [] { if (!postOk()) return; panicAll(); sendJson("{}"); });
  // MIDI Learn: f = function index (mapping.h), -1 = stop waiting
  web.on("/api/maplearn", HTTP_POST, [] {
    if (!pinOk()) return;
    int f = web.arg("f").toInt();
    mapLearn = f >= 0 && f < FN_COUNT ? f : -1;
    mapLearnAt = millis();
    sendJson("{}");
  });
  web.onNotFound([] {
    if (netState == NET_HOTSPOT) {   // captive portal: send every other address to the page
      web.sendHeader("Location", "http://192.168.4.1/");
      web.send(302, "text/plain", "");
    } else {
      web.send(404, "text/plain", "Not found");
    }
  });
  web.begin();
}

// ---------- Start / run ----------

// forceHotspot: BOOT button held at the last restart. Returns false if ESP-NOW won't start.
bool startNetwork(bool forceHotspot) {
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);   // straight from the chip; the Wi-Fi driver isn't up yet
  WiFi.setHostname(cfg.hostname.c_str());   // before mode(), or the router may not get the name
  WiFi.mode(WIFI_STA);
  char name[24];
  snprintf(name, sizeof name, "NoteFlare-%02X%02X", mac[4], mac[5]);
  apName = name;

  WiFi.persistent(false);   // settings live in our own NVS namespace, not the Wi-Fi driver's
  WiFi.setSleep(false);     // no modem sleep: the core would otherwise re-enable it when Wi-Fi starts
  esp_wifi_set_ps(WIFI_PS_NONE);
  if (esp_now_init() != ESP_OK) return false;
  esp_now_register_recv_cb(onRadioReceive);

  bool home = cfg.mode != MODE_GLASSES && cfg.wifiSsid.length() && !forceHotspot;
  if (home) {
    WiFi.begin(cfg.wifiSsid.c_str(), cfg.wifiPass.c_str());
    addBroadcastPeer(WIFI_IF_STA);
    netState = NET_CONNECTING;
    netSince = millis();
  } else if (cfg.mode != MODE_GLASSES || cfg.apAlways || forceHotspot) {
    startHotspot();
  } else {
    esp_wifi_set_channel(HOTSPOT_CHANNEL, WIFI_SECOND_CHAN_NONE);
    addBroadcastPeer(WIFI_IF_STA);
    netState = NET_RADIO;
  }
  setupWeb();
  return true;
}

void networkLoop(uint32_t now) {
  switch (netState) {
    case NET_CONNECTING:
      if (WiFi.status() == WL_CONNECTED) wentOnline();
      else if (now - netSince > CONNECT_TIMEOUT_MS) {
        if (LogSerial) LogSerial.printf("Couldn't join %s\n", cfg.wifiSsid.c_str());
        startHotspot();
      }
      break;
    case NET_HOTSPOT:
      dns.processNextRequest();
      // WLED-only: keep trying the home Wi-Fi (the scan briefly leaves channel 1, fine without glasses),
      // but not while a WLED or a phone is using the hotspot, or while someone is playing
      // Both mode too, but less often and only after a minute with nothing played (the glasses
      // lose the base for a few seconds during the scan, and find it again on the new channel)
      if (cfg.mode != MODE_GLASSES && cfg.wifiSsid.length() && WiFi.softAPgetStationNum() == 0 &&
          ((cfg.mode == MODE_WLED && now - netSince > RETRY_MS && now - lastActivity > 10000) ||
           (cfg.mode == MODE_BOTH && now - netSince > RETRY_BOTH_MS && now - lastActivity > 60000))) {
        netSince = now;
        radioPause(15000);   // the join scan leaves channel 1 for a while
        WiFi.begin(cfg.wifiSsid.c_str(), cfg.wifiPass.c_str());
      }
      if (cfg.mode != MODE_GLASSES && WiFi.status() == WL_CONNECTED) wentOnline();
      break;
    case NET_ONLINE:
      // Both mode: if the home Wi-Fi has been gone for 20 s (router off, venue), the driver's
      // reconnect scanning keeps hopping channels and the glasses lose the base. Fall back to
      // the hotspot on channel 1 instead; it tries the home Wi-Fi again every 3 minutes when idle.
      if (WiFi.status() == WL_CONNECTED) offlineSince = 0;
      else if (!offlineSince) offlineSince = now;
      else if (cfg.mode == MODE_BOTH && now - offlineSince > 20000) {
        if (LogSerial) LogSerial.println("Home Wi-Fi lost: switching to the hotspot");
        offlineSince = 0;
        startHotspot();
      }
      break;
    default:
      break;
  }
  if (netState != NET_RADIO) web.handleClient();
  if (restartAt && (int32_t)(now - restartAt) >= 0) ESP.restart();
}

bool networkUp() { return netState == NET_ONLINE || netState == NET_HOTSPOT; }
