// Settings that can be changed without reflashing: from the web page, the USB serial
// port ("set key value") or the BOOT button. Stored in flash (NVS) and kept across power cycles.
//
// Every setting is one row in FIELDS below. The web page, the serial commands, the JSON
// the page reads and the flash storage all work from that table, so adding a setting
// means adding a member to Settings and one row to FIELDS.
#pragma once
#include <Preferences.h>
#include "src/settings_rules.h"
#include "src/pin_rules.h"

const uint16_t MAX_LEDS = 1200;   // longest WLED range the base will drive (3 DDP packets per frame)

enum : uint8_t { MODE_GLASSES, MODE_WLED, MODE_BOTH };
const char *const MODE_NAMES[]    = {"glasses", "wled", "both"};
const char *const EFFECT_NAMES[]  = {"keys", "glow", "ripple", "comet", "flash"};
const char *const PALETTE_NAMES[] = {"pitch", "rainbow", "velocity", "single", "channel"};
// black keys: the same five, or "same" = follow the white keys' colours
const char *const PALETTE_BLACK_NAMES[] = {"pitch", "rainbow", "velocity", "single", "channel", "same"};
const uint8_t PALETTE_SAME = 5;
const char *const LAYOUT_NAMES[]  = {"even", "piano"};
const char *const MATRIX_STYLE_NAMES[]  = {"bars", "roll", "tall"};   // bars rise / notes scroll up / whole column
const char *const MATRIX_WIRING_NAMES[] = {"wled", "rows_zigzag", "cols", "cols_zigzag"};   // wled = rows left to right
const char *const STATUS_LED_NAMES[] = {"all", "notes", "off"};   // status LED: everything / note flashes only / dark

struct Settings {
  // What the base sends notes to
  uint8_t  mode        = MODE_GLASSES;
  uint8_t  statusLed   = 0;              // STATUS_LED_NAMES
  uint8_t  midiChannel = 0;              // 0 = listen on all channels, 1-16 = only that one
  uint8_t  ctlCh       = 0;              // control channel (0 = off): its Program Change 1-5 picks the effect,
                                         // CC7 sets strip brightness; its notes are ignored
  bool     sustain     = true;           // sustain pedal (CC64) keeps released keys lit, glasses too
  uint16_t drumMask    = 1 << 9;         // channels whose notes are drum hits (GM map), not keys: bit 0 = ch 1;
                                         // default ch 10. Several for an SP-404MKII (a channel per bank).
                                         // Drums never light keys on the glasses.

  // Expression (WLED strip and preview)
  uint8_t  bendRange   = 2;              // pitch bend slides keys this many semitones (0 = off)
  bool     pressure    = true;           // aftertouch brightens held keys
  bool     modSparkle  = true;           // mod wheel adds sparkle
  bool     flashLimit  = true;           // glasses flash limiter (docs/flash_limiter.md): at most 3 view-wide
                                         // flashes a second, 2 for a red accent
  bool     stripLimit  = true;           // the same for the WLED strip / matrix (measured on the drawn frame)
  bool     gentle      = false;          // gentle mode: glow only, no beat pulse, sparkle or drum flashes, slow fades
  uint8_t  beatLevel   = 100;            // MIDI clock beat pulse strength (0 = off)

  // Network. Glasses-only mode never joins the home Wi-Fi.
  String   wifiSsid;
  String   wifiPass;
  String   apPass      = "noteflare";    // setup hotspot password (8-63 characters)
  bool     apAlways    = true;           // glasses mode: keep the setup hotspot on
  String   hostname    = "noteflare";    // http://noteflare.local
  String   pin;                          // settings PIN (digits); empty = anyone on the network can change settings
  String   midiMap;                      // MIDI Learn bindings, see mapping.h

  // Which LEDs on the WLED controller
  String   wledHost;                     // IP address, or the WLED's mDNS name e.g. wled-lounge.local
  uint16_t ledStart    = 0;              // first LED (0 = first LED on the WLED)
  uint16_t ledCount    = 60;
  bool     reverse     = false;          // lowest note at the far end
  // 2D matrix panel (e.g. 8x32): the notes run across the columns and the panel adds a look
  uint16_t matrixW     = 0;              // LEDs per row; 0 = a plain strip. Rows = ledCount / matrixW
  uint8_t  matrixStyle = 0;              // MATRIX_STYLE_NAMES
  uint8_t  matrixWiring = 0;             // MATRIX_WIRING_NAMES; "wled" = WLED's 2D setup does the mapping
  bool     matrixFlip  = false;          // panel mounted upside down
  uint8_t  matrixScroll = 12;            // piano roll: rows per second

  // Which notes go where
  uint8_t  noteLow     = 21;             // A0, lowest key of an 88-key piano
  uint8_t  noteHigh    = 108;            // C8
  uint8_t  layout      = 0;              // 0 even: every semitone gets the same width; 1 piano: white keys equal, black keys narrow on the boundary
  bool     fold        = true;           // notes outside the range move by octaves into it

  // Look
  uint8_t  effect      = 0;              // see EFFECT_NAMES
  uint8_t  palette     = 0;              // see PALETTE_NAMES
  uint32_t color       = 0xFF5000;       // accent: the "single" palette, kick drum and beat pulse
  uint8_t  paletteBlack = PALETTE_SAME;  // black keys' colours (PALETTE_BLACK_NAMES); "same" = as the white keys
  uint32_t colorBlack  = 0x7A3CFF;       // black keys' colour when paletteBlack is "single"
  uint32_t background  = 0x000000;       // shown on the range while streaming (keep it dim)
  uint8_t  brightness  = 180;            // 0-255, on top of WLED's own brightness and power limit
  uint8_t  glassesBright = 255;          // glasses brightness 10-255 (all pairs; they still cap big chords)
  uint16_t fadeMs      = 400;            // how long a released key takes to fade out
  uint8_t  spread      = 3;              // glow halo / ripple width, in LEDs
  uint8_t  speed       = 60;             // ripple / comet travel, LEDs per second
  uint16_t idleSec     = 30;             // after this many quiet seconds hand the strip back to WLED (0 = never)
};

Settings cfg;

enum FieldType : uint8_t { F_U8, F_U16, F_BOOL, F_STR, F_COLOR };
const uint8_t SECRET  = 1;   // never sent back to the web page
const uint8_t RESTART = 2;   // takes effect after a restart

struct Field {
  const char        *key;      // also the NVS key and the web form field id (max 15 characters)
  FieldType          type;
  void              *ptr;
  uint16_t           lo, hi;   // number range, or min/max string length
  uint8_t            flags;
  const char *const *names;    // optional names accepted instead of numbers
  uint8_t            nameCount;
};

const Field FIELDS[] = {
  {"mode",       F_U8,    &cfg.mode,        0, 2,        RESTART, MODE_NAMES, 3},
  {"status_led", F_U8,    &cfg.statusLed,   0, 2,        0, STATUS_LED_NAMES, 3},
  {"midi_ch",    F_U8,    &cfg.midiChannel, 0, 16,       0},
  {"ctl_ch",     F_U8,    &cfg.ctlCh,       0, 16,       0},
  {"sustain",    F_BOOL,  &cfg.sustain,     0, 1,        0},
  {"drum_chs",   F_U16,   &cfg.drumMask,    0, 65535,    0},
  {"bend_range", F_U8,    &cfg.bendRange,   0, 24,       0},
  {"pressure",   F_BOOL,  &cfg.pressure,    0, 1,        0},
  {"mod_sparkle",F_BOOL,  &cfg.modSparkle,  0, 1,        0},
  {"flash_limit",F_BOOL,  &cfg.flashLimit,  0, 1,        0},
  {"strip_limit",F_BOOL,  &cfg.stripLimit,  0, 1,        0},
  {"gentle",     F_BOOL,  &cfg.gentle,      0, 1,        0},
  {"beat_level", F_U8,    &cfg.beatLevel,   0, 255,      0},
  {"wifi_ssid",  F_STR,   &cfg.wifiSsid,    0, 32,       RESTART},
  {"wifi_pass",  F_STR,   &cfg.wifiPass,    0, 63,       RESTART | SECRET},
  {"ap_pass",    F_STR,   &cfg.apPass,      8, 63,       RESTART | SECRET},
  {"ap_always",  F_BOOL,  &cfg.apAlways,    0, 1,        RESTART},
  {"hostname",   F_STR,   &cfg.hostname,    1, 24,       RESTART},
  {"pin",        F_STR,   &cfg.pin,         0, 8,        SECRET},
  {"map",        F_STR,   &cfg.midiMap,     0, 400,      0},
  {"wled_host",  F_STR,   &cfg.wledHost,    0, 63,       0},
  {"led_start",  F_U16,   &cfg.ledStart,    0, 9999,     0},
  {"led_count",  F_U16,   &cfg.ledCount,    1, MAX_LEDS, 0},
  {"reverse",    F_BOOL,  &cfg.reverse,     0, 1,        0},
  {"matrix_w",   F_U16,   &cfg.matrixW,     0, MAX_LEDS, 0},
  {"matrix_style", F_U8,  &cfg.matrixStyle, 0, 2,        0, MATRIX_STYLE_NAMES, 3},
  {"matrix_wiring", F_U8, &cfg.matrixWiring, 0, 3,       0, MATRIX_WIRING_NAMES, 4},
  {"matrix_flip", F_BOOL, &cfg.matrixFlip,  0, 1,        0},
  {"matrix_scroll", F_U8, &cfg.matrixScroll, 2, 60,      0},
  {"note_low",   F_U8,    &cfg.noteLow,     0, 127,      0},
  {"note_high",  F_U8,    &cfg.noteHigh,    0, 127,      0},
  {"layout",     F_U8,    &cfg.layout,      0, 1,        0, LAYOUT_NAMES, 2},
  {"fold",       F_BOOL,  &cfg.fold,        0, 1,        0},
  {"effect",     F_U8,    &cfg.effect,      0, 4,        0, EFFECT_NAMES, 5},
  {"palette",    F_U8,    &cfg.palette,     0, 4,        0, PALETTE_NAMES, 5},
  {"color",      F_COLOR, &cfg.color,       0, 0,        0},
  {"palette_black", F_U8, &cfg.paletteBlack, 0, 5,      0, PALETTE_BLACK_NAMES, 6},
  {"color_black", F_COLOR, &cfg.colorBlack, 0, 0,       0},
  {"background", F_COLOR, &cfg.background,  0, 0,        0},
  {"brightness", F_U8,    &cfg.brightness,  0, 255,      0},
  {"glasses_bright", F_U8, &cfg.glassesBright, 10, 255, 0},
  {"fade_ms",    F_U16,   &cfg.fadeMs,      0, 5000,     0},
  {"spread",     F_U8,    &cfg.spread,      0, 50,       0},
  {"speed",      F_U8,    &cfg.speed,       5, 255,      0},
  {"idle_sec",   F_U16,   &cfg.idleSec,     0, 3600,     0},
};
const int FIELD_COUNT = sizeof FIELDS / sizeof FIELDS[0];

Preferences prefs;
uint32_t    settingsDirtyAt = 0;   // save shortly after the last change, not on every slider move

const Field *findField(const String &key) {
  for (const Field &f : FIELDS)
    if (key == f.key) return &f;
  return nullptr;
}

String colorHex(uint32_t c) {
  char buf[8];
  snprintf(buf, sizeof buf, "#%06lX", (unsigned long)(c & 0xFFFFFF));
  return buf;
}

// Sets one field from text. Returns "" if it worked, otherwise what was wrong.
String setField(const Field &f, String v) {
  v.trim();
  switch (f.type) {
    case F_U8:
    case F_U16: {
      long n = -1;
      for (int i = 0; i < f.nameCount; i++)
        if (v.equalsIgnoreCase(f.names[i])) n = i;
      if (n < 0) {
        if (!v.length()) return String(f.key) + ": empty";
        for (char ch : v)
          if (!isDigit(ch)) return String(f.key) + ": not a number";
        n = v.toInt();
      }
      if (n < f.lo || n > f.hi) return String(f.key) + ": must be " + f.lo + "-" + f.hi;
      if (f.type == F_U8) *(uint8_t *)f.ptr = n;
      else *(uint16_t *)f.ptr = n;
      return "";
    }
    case F_BOOL:
      v.toLowerCase();
      *(bool *)f.ptr = v == "1" || v == "true" || v == "on" || v == "yes";
      return "";
    case F_STR:
      if (v.length() > f.hi) return String(f.key) + ": at most " + f.hi + " characters";
      if (v.length() < f.lo) return String(f.key) + ": at least " + f.lo + " characters";
      if (f.ptr == &cfg.pin && !nf::pinFormatOk(v.c_str(), v.length())) return "PIN: 4 to 8 digits (or empty for no PIN)";
      if (f.ptr == &cfg.hostname)
        for (char ch : v)
          if (!isAlphaNumeric(ch) && ch != '-') return "hostname: letters, digits and - only";
      *(String *)f.ptr = v;
      return "";
    case F_COLOR: {
      if (v.startsWith("#")) v.remove(0, 1);
      if (v.length() != 6) return String(f.key) + ": use #RRGGBB";
      for (char ch : v)
        if (!isHexadecimalDigit(ch)) return String(f.key) + ": use #RRGGBB";
      *(uint32_t *)f.ptr = strtoul(v.c_str(), nullptr, 16);
      return "";
    }
  }
  return "?";
}

String settingsBad;   // keys whose stored value was out of range at start-up (shown in "status"); defaults used

void loadSettings() {
  prefs.begin("piano", true);
  for (const Field &f : FIELDS) {
    if (!prefs.isKey(f.key)) continue;
    bool ok = true;
    switch (f.type) {
      case F_U8: {
        uint8_t v = prefs.getUChar(f.key);
        if ((ok = nf::loadedNumberOk(v, f.lo, f.hi, f.nameCount))) *(uint8_t *)f.ptr = v;
        break;
      }
      case F_U16: {
        uint16_t v = prefs.getUShort(f.key);
        if ((ok = nf::loadedNumberOk(v, f.lo, f.hi, f.nameCount))) *(uint16_t *)f.ptr = v;
        break;
      }
      case F_BOOL:  *(bool *)f.ptr = prefs.getBool(f.key); break;
      case F_STR: {
        String v = prefs.getString(f.key);
        nf::TextRule rule = f.ptr == &cfg.pin ? nf::TextRule::DIGITS
                          : f.ptr == &cfg.hostname ? nf::TextRule::HOSTNAME : nf::TextRule::ANY;
        if ((ok = nf::loadedTextOk(v.c_str(), v.length(), f.lo, f.hi, rule))) *(String *)f.ptr = v;
        break;
      }
      case F_COLOR: {
        uint32_t v = prefs.getUInt(f.key);
        if ((ok = nf::loadedColorOk(v))) *(uint32_t *)f.ptr = v;
        break;
      }
    }
    if (!ok) {   // keep the default, and write it back with the next save
      settingsBad += settingsBad.length() ? "," : "";
      settingsBad += f.key;
      settingsDirtyAt = 1;
    }
  }
  prefs.end();
  // Development builds were called Piano Glasses: move their default names over (custom ones are kept).
  if (cfg.hostname == "pianoglasses") { cfg.hostname = "noteflare"; settingsDirtyAt = 1; }
  if (cfg.apPass == "pianoglasses") { cfg.apPass = "noteflare"; settingsDirtyAt = 1; }
}

uint32_t settingsSavedAt = 0;   // the status LED blinks white twice after a save

bool settingsFrozen = false;   // set by resetSettings(): nothing may write the old settings back before the restart

void saveSettings() {
  if (settingsFrozen) return;
  settingsSavedAt = millis();
  prefs.begin("piano", false);
  for (const Field &f : FIELDS) {
    switch (f.type) {
      case F_U8:    prefs.putUChar(f.key, *(uint8_t *)f.ptr);   break;
      case F_U16:   prefs.putUShort(f.key, *(uint16_t *)f.ptr); break;
      case F_BOOL:  prefs.putBool(f.key, *(bool *)f.ptr);       break;
      case F_STR:   prefs.putString(f.key, *(String *)f.ptr);   break;
      case F_COLOR: prefs.putUInt(f.key, *(uint32_t *)f.ptr);   break;
    }
  }
  prefs.end();
  settingsDirtyAt = 0;
}

// Factory reset. The caller restarts the base soon after; until then saveSettings() does nothing, so a
// change still waiting to be saved (settingsDirtyAt) can't put the old settings back.
void resetSettings() {
  settingsFrozen = true;
  settingsDirtyAt = 0;
  prefs.begin("piano", false);
  prefs.clear();
  prefs.end();
}

String jsonEscape(const String &s) {
  String out;
  for (char ch : s) {
    if (ch == '"' || ch == '\\') { out += '\\'; out += ch; }
    else if ((uint8_t)ch < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", ch); out += b; }
    else out += ch;
  }
  return out;
}

String fieldValueText(const Field &f, bool forJson) {
  switch (f.type) {
    case F_U8:    return String(*(uint8_t *)f.ptr);
    case F_U16:   return String(*(uint16_t *)f.ptr);
    case F_BOOL:  return *(bool *)f.ptr ? "true" : "false";
    case F_COLOR: return forJson ? "\"" + colorHex(*(uint32_t *)f.ptr) + "\"" : colorHex(*(uint32_t *)f.ptr);
    case F_STR: {
      String v = (f.flags & SECRET) ? String(((String *)f.ptr)->length() ? "(set)" : "") : *(String *)f.ptr;
      if (f.flags & SECRET && forJson) v = "";   // the page shows an empty box; leave it empty to keep the old one
      return forJson ? "\"" + jsonEscape(v) + "\"" : v;
    }
  }
  return "";
}

String settingsJson() {
  String s = "{";
  for (const Field &f : FIELDS) {
    s += "\"";
    s += f.key;
    s += "\":";
    s += fieldValueText(f, true);
    s += ",";
  }
  s += "\"wifi_pass_set\":";
  s += cfg.wifiPass.length() ? "true" : "false";
  s += "}";
  return s;
}
