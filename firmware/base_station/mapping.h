// MIDI Learn: any knob, fader, pad or button on any controller can drive NoteFlare.
//
// On the settings page tap Learn next to a function, then move a knob or hit a pad: that
// control (CC or note, and its channel) is bound to the function. Bound controls only drive
// their function: a bound pad doesn't light a key, a bound CC1 doesn't add sparkle.
//
// Endless knobs (MPK mini IV, the APC40's cue knob) send "relative" values instead of a
// position. When a knob is learned the next few values are watched: the same value repeating
// (e.g. 1, 1, 1 or 65, 65) means relative, and the binding switches to it by itself.
//
// Changes made by knobs are saved like changes on the page (2 s after the last one), and the
// page refreshes itself to show them.
//
// Stored as one setting ("map"): "fn:kind.ch.num.mode;..." where kind 1 = CC, 2 = note,
// ch 0-15 or 16 = any channel, mode 0 = absolute, 1 = relative (1-63 up, 65-127 down),
// 2 = relative around 64 (65+ up, 63- down).
#pragma once

void startDemo();           // base_station.ino
void allNotesOff(int ch);   // base_station.ino

enum MapFn : uint8_t {
  FN_BRIGHT, FN_FADE, FN_WIDTH, FN_SPEED, FN_HUE, FN_BG, FN_BEAT, FN_EFFECT, FN_PALETTE,
  FN_BLACKOUT, FN_ALLOFF, FN_DEMO, FN_NEXT_FX, FN_NEXT_PAL, FN_FX1, FN_FX2, FN_FX3, FN_FX4, FN_FX5,
  FN_COUNT
};
const char *const FN_KEYS[FN_COUNT] = {"bright", "fade", "width", "speed", "hue", "bg", "beat", "effect", "palette",
                                       "blackout", "alloff", "demo", "nextfx", "nextpal", "fx1", "fx2", "fx3", "fx4", "fx5"};
const uint8_t FN_TRIGGERS_FROM = FN_BLACKOUT;   // functions from here on are buttons, not knobs

struct Bind { uint8_t kind, ch, num, mode; };
Bind     binds[FN_COUNT];
int8_t   mapLearn = -1;          // function waiting for a control, -1 = none
uint32_t mapLearnAt = 0;
uint16_t cfgRev = 0;             // bumped when MIDI changes a setting, so the page reloads them
uint8_t  lastTrigValue[FN_COUNT];
float    hueNow = -1;            // accent colour hue (0-1), kept so a relative knob can turn it

struct RelWatch { int8_t fn; uint8_t last, repeats, count; uint32_t until; };
RelWatch relWatch = {-1, 0, 0, 0, 0};

// The colour modes in the order a knob or "next" button walks through them
const uint8_t PALETTE_ORDER[5] = {0, 1, 2, 4, 3};

String mapToString() {
  String s;
  for (int f = 0; f < FN_COUNT; f++) {
    const Bind &b = binds[f];
    if (!b.kind) continue;
    s += String(FN_KEYS[f]) + ":" + b.kind + "." + b.ch + "." + b.num + "." + b.mode + ";";
  }
  return s;
}

void parseMap(const String &s) {
  memset(binds, 0, sizeof binds);
  int start = 0;
  while (start < (int)s.length()) {
    int end = s.indexOf(';', start);
    if (end < 0) end = s.length();
    String item = s.substring(start, end);
    start = end + 1;
    int colon = item.indexOf(':');
    if (colon < 0) continue;
    String key = item.substring(0, colon);
    int v[4] = {0, 0, 0, 0}, n = 0, pos = colon + 1;
    while (n < 4 && pos <= (int)item.length()) {
      int dot = item.indexOf('.', pos);
      if (dot < 0) dot = item.length();
      v[n++] = item.substring(pos, dot).toInt();
      pos = dot + 1;
    }
    for (int f = 0; f < FN_COUNT; f++)
      if (key == FN_KEYS[f] && v[0] >= 1 && v[0] <= 2 && v[1] <= 16 && v[2] <= 127 && v[3] <= 2)
        binds[f] = {(uint8_t)v[0], (uint8_t)v[1], (uint8_t)v[2], (uint8_t)v[3]};
  }
}

void storeMap() {
  cfg.midiMap = mapToString();
  settingsDirtyAt = millis();
  cfgRev++;
}

// "All off" from the page or a mapped button: notes, pedals, drum hits and live overrides
void panicAll() {
  allNotesOff(-1);
  kickAmp = cymbalAmp = 0;
  for (Ripple &rp : ripples) rp.live = false;
  memset(spark, 0, sizeof spark);
  effectOverride = brightnessOverride = -1;
  ledsDirty = true;
}

float colorHue(uint32_t c) {
  float r = (c >> 16 & 255) / 255.0f, g = (c >> 8 & 255) / 255.0f, b = (c & 255) / 255.0f;
  float mx = max(r, max(g, b)), mn = min(r, min(g, b)), d = mx - mn;
  if (d <= 0) return 0;
  float h = mx == r ? (g - b) / d : mx == g ? 2 + (b - r) / d : 4 + (r - g) / d;
  h /= 6;
  return h < 0 ? h + 1 : h;
}

uint32_t hueColor(float h, float level) {
  float r, g, b;
  hsv(h, 1, 255 * level, r, g, b);
  return (uint32_t)lroundf(r) << 16 | (uint32_t)lroundf(g) << 8 | (uint32_t)lroundf(b);
}

// value 0-127 for absolute knobs, or a signed step for relative ones
int knobInt(int cur, int lo, int hi, const Bind &b, uint8_t v, int step) {
  if (b.mode == 0 || b.kind == 2) return lo + (long)(hi - lo) * v / 127;
  int d = b.mode == 1 ? (v < 64 ? v : v - 128) : v - 64;
  return constrain(cur + d * step, lo, hi);
}

void runFunction(uint8_t f, const Bind &b, uint8_t v) {
  if (f >= FN_TRIGGERS_FROM) {
    // buttons: a note-on, or a CC crossing up through 64 (buttons send 127 then 0)
    if (b.kind == 1) {
      bool fire = v >= 64 && lastTrigValue[f] < 64;
      lastTrigValue[f] = v;
      if (!fire) return;
    }
    switch (f) {
      case FN_BLACKOUT: blackout = !blackout; changed = true; ledsDirty = true; return;
      case FN_ALLOFF:   panicAll(); return;
      case FN_DEMO:     startDemo(); return;
      case FN_NEXT_FX:  cfg.effect = (cfg.effect + 1) % 5; break;
      case FN_NEXT_PAL: {
        int i = 0;
        while (i < 5 && PALETTE_ORDER[i] != cfg.palette) i++;
        cfg.palette = PALETTE_ORDER[(i + 1) % 5];
        break;
      }
      default:          cfg.effect = f - FN_FX1; break;   // FX1-FX5
    }
    effectOverride = -1;
    settingsDirtyAt = millis();
    cfgRev++;
    ledsDirty = true;
    return;
  }

  bool relative = b.kind == 1 && b.mode != 0;
  int d = !relative ? 0 : b.mode == 1 ? (v < 64 ? v : v - 128) : v - 64;
  switch (f) {
    case FN_BRIGHT:
      cfg.brightness = knobInt(cfg.brightness, 0, 255, b, v, 4);
      brightnessOverride = -1;
      break;
    case FN_FADE:  cfg.fadeMs = knobInt(cfg.fadeMs, 0, 3000, b, v, 50); break;
    case FN_WIDTH: cfg.spread = knobInt(cfg.spread, 0, 30, b, v, 1); break;
    case FN_SPEED: cfg.speed = knobInt(cfg.speed, 5, 255, b, v, 4); break;
    case FN_BEAT:  cfg.beatLevel = knobInt(cfg.beatLevel, 0, 255, b, v, 4); break;
    case FN_HUE:
      if (hueNow < 0) hueNow = colorHue(cfg.color);
      hueNow = relative ? fmodf(hueNow + d / 96.0f + 1, 1) : v / 128.0f;
      cfg.color = hueColor(hueNow, 1);
      break;
    case FN_BG: {   // background: the accent colour, from off to dim
      if (hueNow < 0) hueNow = colorHue(cfg.color);
      static int level = 0;
      level = knobInt(level, 0, 48, b, v, 1);
      cfg.background = level ? hueColor(hueNow, level / 255.0f) : 0;
      break;
    }
    case FN_EFFECT:
      cfg.effect = relative ? (cfg.effect + (d > 0 ? 1 : 4)) % 5 : v * 5 / 128;
      effectOverride = -1;
      break;
    case FN_PALETTE: {
      int i = 0;
      while (i < 5 && PALETTE_ORDER[i] != cfg.palette) i++;
      i = relative ? (i + (d > 0 ? 1 : 4)) % 5 : v * 5 / 128;
      cfg.palette = PALETTE_ORDER[i];
      break;
    }
  }
  settingsDirtyAt = millis();
  cfgRev++;
  ledsDirty = true;
}

// Called for every channel message before anything else. Returns true if a mapping used it.
bool mapMessage(uint8_t type, uint8_t ch, uint8_t d1, uint8_t d2) {
  bool noteOn = type == 0x90 && d2 > 0;
  bool noteOff = type == 0x80 || (type == 0x90 && d2 == 0);
  uint32_t now = millis();

  if (mapLearn >= 0 && now - mapLearnAt > 30000) mapLearn = -1;   // gave up waiting
  if (mapLearn >= 0 && (type == 0xB0 || noteOn)) {
    Bind nb = {(uint8_t)(type == 0xB0 ? 1 : 2), ch, d1, 0};
    for (int f = 0; f < FN_COUNT; f++)   // one control drives one function
      if (binds[f].kind == nb.kind && binds[f].num == nb.num && (binds[f].ch == ch || binds[f].ch == 16)) binds[f].kind = 0;
    binds[mapLearn] = nb;
    if (nb.kind == 1) relWatch = {mapLearn, d2, 0, 1, now + 3000};
    lastTrigValue[mapLearn] = d2;
    if (LogSerial) LogSerial.printf("Learned %s = %s %u on ch %u\n", FN_KEYS[mapLearn], nb.kind == 1 ? "CC" : "note", d1, ch + 1);
    mapLearn = -1;
    storeMap();
    return true;
  }

  if (type != 0xB0 && !noteOn && !noteOff) return false;
  uint8_t kind = type == 0xB0 ? 1 : 2;
  bool used = false;
  for (int f = 0; f < FN_COUNT; f++) {
    Bind &b = binds[f];
    if (b.kind != kind || b.num != d1 || (b.ch != 16 && b.ch != ch)) continue;
    used = true;
    if (noteOff) continue;             // a bound pad's release: nothing to do, but don't let it reach the keys
    if (relWatch.fn == f && now < relWatch.until) {
      // the same value twice in a row: a relative (endless) knob
      relWatch.repeats += d2 == relWatch.last;
      relWatch.last = d2;
      relWatch.count++;
      if (relWatch.repeats >= 2) {
        b.mode = (d2 <= 15 || d2 >= 113) ? 1 : (d2 >= 50 && d2 <= 78) ? 2 : 0;
        relWatch.fn = -1;
        storeMap();
      } else if (relWatch.count < 4) {
        continue;   // not sure yet what kind of knob it is: don't jump the value meanwhile
      }
    }
    runFunction(f, b, d2);
  }
  return used;
}
