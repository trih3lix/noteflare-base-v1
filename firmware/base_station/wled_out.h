// LED renderer + WLED output.
//
// The base draws the notes onto a range of LEDs and streams the pixels to a WLED controller
// over Wi-Fi with DDP (UDP port 4048, WLED's realtime protocol; on by default in
// WLED > Config > Sync Interfaces > Realtime). The base does the drawing, WLED only shows the
// pixels, so the response is the same whatever effect is chosen (~5-15 ms on a home network).
// While the base streams, WLED's own effect pauses. After idleSec of silence the base stops
// sending and WLED goes back to its own effect/preset by itself (its realtime timeout, 2.5 s).
//
// What the drawing reacts to, besides notes (see applyMessage() in base_station.ino):
//   pitch bend        held keys slide along the strip (per channel, so MPE controllers bend per note)
//   aftertouch        channel or poly pressure brightens held keys
//   mod wheel (CC1)   white sparkle over the lit keys
//   sustain (CC64)    released keys stay lit until the pedal comes up (handled in the .ino)
//   MIDI clock        a pulse on every beat, stronger on the "1" (counted from Start)
//   drum channel      GM drum notes become hits instead of keys: kick = whole-range thump,
//                     snare/clap = white burst from the middle, hi-hat = sparks,
//                     toms = ripples placed by pitch, cymbals = shower of sparks
// The same frame is shown on the settings page's live preview, so it can be checked without a WLED.
#pragma once
#include <WiFiUdp.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>

const uint16_t DDP_PORT       = 4048;
const uint16_t DDP_MAX_PIXELS = 480;     // 1440 bytes of RGB per UDP packet
const uint32_t KEEPALIVE_DDP  = 1000;    // resend a still frame this often so WLED doesn't time out
const uint8_t  MAX_RIPPLES    = 32;

WiFiUDP   ddpUdp;
IPAddress wledIp;                        // 0.0.0.0 = not found yet
String    wledIpFor;                     // the wledHost that wledIp was looked up for
uint32_t  wledLookupAt = 0;

uint8_t   ledBuf[MAX_LEDS * 3];          // finished frame, in WLED order
nf::StripLimiter stripLimiter;           // setting strip_limit
uint16_t  acc[MAX_LEDS * 3];             // additive mixing buffer
uint8_t   spark[MAX_LEDS];               // sparkle layer (mod wheel, hi-hats, cymbals), fades by itself
int16_t   spanA[128], spanB[128];        // LEDs [a, b) for each note, a = -1 if the note isn't shown
float     noteLevel[128];                // 0-1, fades out after release
uint8_t   noteVel[128];                  // last velocity, kept while fading
uint8_t   gammaLut[256];

// Expression state, written by the MIDI code
uint8_t   noteChan[128];                 // channel (0-15) each note was last played on
int16_t   chanBend[16];                  // -8192..8191
uint8_t   chanPressure[16];              // channel aftertouch
uint8_t   polyPressure[128];             // poly aftertouch
uint8_t   modWheel = 0;                  // CC1, latest of any channel
bool      pedal[16];                     // sustain pedal down, per channel
int8_t    effectOverride = -1;           // set by Program Change on the control channel (live only); -1 = use cfg.effect
int16_t   brightnessOverride = -1;       // set by CC7 on the control channel (live only); -1 = use cfg.brightness
bool      ledsDirty = false;             // a note changed: draw the next frame now instead of waiting
bool      blackout = false;              // web page Blackout: strip and glasses dark, MIDI still tracked

// MIDI clock
uint32_t  clockTicks = 0;                // 24 per beat, since Start
uint32_t  lastClockAt = 0, beatAt = 0;
bool      beatStrong = false, clockRunning = true;
float     bpm = 0;

// Drum hits
float     kickAmp = 0, cymbalAmp = 0;
uint32_t  drumAt = 0;
// drumRing + drumSeq (and beatSeq + beatStrong) are written here on the loop core and copied by the radio task
// on the other core: both sides hold cueLock, so a frame never carries a new count with old hits.
portMUX_TYPE cueLock = portMUX_INITIALIZER_UNLOCKED;
volatile uint8_t drumRing[4][2];         // last 4 hits for the glasses, newest first (note, velocity)
volatile uint8_t drumSeq = 0, beatSeq = 0;

struct Ripple {
  float center;
  uint32_t born;
  uint8_t note, vel;
  bool live;
  bool force;              // drawn whatever the effect (drum hits)
  float r, g, b;           // colour, if force
};
Ripple    ripples[MAX_RIPPLES];
uint8_t   rippleNext = 0;

uint8_t   learnStep = 0, learnFirst = 0;   // "learn range": 1 = waiting for the lowest key, 2 = highest
uint32_t  testUntil = 0;                   // "light up range" test pattern
uint32_t  previewUntil = 0;                // the web page's live preview is open
uint32_t  lastActivity = 0, lastDdp = 0;
nf::FramePacer framePacer;
bool glassesOn();          // base_station.ino
bool      streaming = false;
// A WLED that stops answering (switched off, unplugged): every DDP send fails. Streaming at it anyway
// floods the radio (in Both mode it starved the glasses broadcasts until the Wi-Fi driver gave up,
// 2026-11-30). After WLED_DOWN_MS of failed sends, stop and send one probe frame every WLED_PROBE_MS.
const uint32_t WLED_DOWN_MS = 2000, WLED_RETRY_DOWN_MS = 300, WLED_PROBE_MS = 10000;
bool      wledDown = false;
uint32_t  ddpFailSince = 0, ddpProbeAt = 0, wledBackAt = 0;
// True until millis() reaches t; clears t once it has passed, so it can't come back on when
// millis() wraps (every 49.7 days, e.g. a classroom base that is never switched off)
inline bool timerRunning(uint32_t &t, uint32_t now) {
  if (!t) return false;
  if ((int32_t)(now - t) < 0) return true;
  t = 0;
  return false;
}
uint32_t  ddpFrames = 0;                   // for the frames-per-second readout
float     ddpFps = 0;

const bool IS_WHITE[12] = {1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1};

// ---------- Matrix panels ----------
// On a 2D panel the effects are drawn on one line as wide as the panel, then laid out over its
// rows by the chosen look. A plain strip: the line is the whole range and is sent as it is.
int       lineLen = 60;                    // LEDs the effects draw on: the strip, or one matrix row
int       matrixRows = 0;                  // 0 = not a matrix
uint8_t   rollBuf[MAX_LEDS * 3];           // piano roll history, row 0 = newest (after gamma)
uint32_t  rollAt = 0;

void updateGeometry() {
  int w = cfg.matrixW, rows = w ? cfg.ledCount / w : 0;
  int oldLen = lineLen, oldRows = matrixRows;
  if (w >= 2 && rows >= 2) { lineLen = w; matrixRows = rows; }
  else { lineLen = cfg.ledCount; matrixRows = 0; }
  if (lineLen != oldLen || matrixRows != oldRows) {
    memset(rollBuf, 0, sizeof rollBuf);
    memset(spark, 0, sizeof spark);
  }
}

// Where pixel (x, y) of the picture is in the WLED's LED order. y = 0 is the top row.
int matrixIndex(int x, int y) {
  int W = lineLen, H = matrixRows;
  if (cfg.matrixFlip) { y = H - 1 - y; x = W - 1 - x; }
  switch (cfg.matrixWiring) {
    case 1:  return y * W + ((y & 1) ? W - 1 - x : x);   // rows, zig-zag
    case 2:  return x * H + y;                           // columns, top to bottom
    case 3:  return x * H + ((x & 1) ? H - 1 - y : y);   // columns, zig-zag
    default: return y * W + x;                           // rows left to right (WLED 2D maps the wiring itself)
  }
}

// ---------- Note -> LED map ----------

// Recomputed whenever the range, layout or LED count changes
void rebuildMap() {
  updateGeometry();
  int low = min(cfg.noteLow, cfg.noteHigh), high = max(cfg.noteLow, cfg.noteHigh);
  int n = lineLen;
  for (int i = 0; i < 128; i++) spanA[i] = spanB[i] = -1;

  int whites = 0;
  for (int note = low; note <= high; note++) whites += IS_WHITE[note % 12];

  if (cfg.layout == 1 && whites > 0) {
    // Piano: white keys share the LEDs equally, black keys sit narrow on the boundary
    float w = (float)n / whites;
    int wi = 0;
    for (int note = low; note <= high; note++) {
      int a, b;
      if (IS_WHITE[note % 12]) {
        a = wi * n / whites;
        b = (wi + 1) * n / whites;
        wi++;
      } else {
        float x = wi * w, half = max(0.5f, 0.3f * w);
        a = lroundf(x - half);
        b = lroundf(x + half);
      }
      a = constrain(a, 0, n - 1);
      b = constrain(b, a + 1, n);
      spanA[note] = a;
      spanB[note] = b;
    }
  } else {
    // Even: every semitone gets the same width
    int keys = high - low + 1;
    for (int note = low; note <= high; note++) {
      int i = note - low;
      int a = (long)i * n / keys, b = (long)(i + 1) * n / keys;
      a = constrain(a, 0, n - 1);
      b = constrain(b, a + 1, n);
      spanA[note] = a;
      spanB[note] = b;
    }
  }

  if (cfg.fold) {
    for (int note = 0; note < 128; note++) {
      if (spanA[note] >= 0) continue;
      int m = note;
      while (m < low) m += 12;
      while (m > high) m -= 12;
      if (m >= low && m <= high) {
        spanA[note] = spanA[m];
        spanB[note] = spanB[m];
      }
    }
  }
}

void initWled() {
  // gamma 2.2, but never round a lit pixel down to off: dim fades and backgrounds stay visible
  for (int i = 0; i < 256; i++) gammaLut[i] = max(i ? 1 : 0, (int)lroundf(powf(i / 255.0f, 2.2f) * 255));
  for (int c = 0; c < 16; c++) chanBend[c] = 0;
  rebuildMap();
}

// ---------- Colour ----------

void hsv(float h, float s, float v, float &r, float &g, float &b) {
  h = fmodf(h, 1.0f);
  if (h < 0) h += 1;
  h *= 6;
  int i = (int)h;
  float f = h - i, p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
  switch (i % 6) {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    default: r = v; g = p; b = q; break;
  }
}

void accentColor(float &r, float &g, float &b) {
  r = (cfg.color >> 16) & 0xFF;
  g = (cfg.color >> 8) & 0xFF;
  b = cfg.color & 0xFF;
}

inline bool isBlackNote(uint8_t note) { return (0x54A >> (note % 12)) & 1; }   // C# D# F# G# A#

// Colours used by a note: white keys follow `palette` / `color`; black keys their own pair unless "same"
inline uint8_t paletteFor(uint8_t note) {
  return isBlackNote(note) && cfg.paletteBlack != PALETTE_SAME ? cfg.paletteBlack : cfg.palette;
}
inline uint32_t accentFor(uint8_t note) {
  return isBlackNote(note) && cfg.paletteBlack != PALETTE_SAME ? cfg.colorBlack : cfg.color;
}

// Colour of a note at full level, 0-255 per channel
void noteColor(uint8_t note, uint8_t vel, float &r, float &g, float &b) {
  switch (paletteFor(note)) {
    case 0:   // pitch: C red, round the colour wheel each octave (same as the glasses)
      hsv((note % 12) / 12.0f, 1, 255, r, g, b);
      break;
    case 1: { // rainbow across the strip
      float pos = spanA[note] >= 0 ? (spanA[note] + spanB[note]) * 0.5f / lineLen : 0;
      hsv(pos * 0.83f, 1, 255, r, g, b);
      break;
    }
    case 2:   // velocity: soft = blue, hard = red
      hsv(0.66f * (1 - (vel - 1) / 126.0f), 1, 255, r, g, b);
      break;
    case 4:   // MIDI channel: each instrument of a multi-track song gets its own colour
      hsv(noteChan[note] * 0.381966f, 1, 255, r, g, b);   // golden-ratio steps keep neighbours apart
      break;
    default: {
      uint32_t c = accentFor(note);
      r = (c >> 16) & 0xFF; g = (c >> 8) & 0xFF; b = c & 0xFF;
    }
  }
}

inline void addPixel(int i, float r, float g, float b, float amount) {
  if (i < 0 || i >= lineLen || amount <= 0) return;
  uint16_t *p = &acc[i * 3];
  p[0] = min(255, p[0] + (int)(r * amount));
  p[1] = min(255, p[1] + (int)(g * amount));
  p[2] = min(255, p[2] + (int)(b * amount));
}

// Fills [a, b) with partial LEDs at the ends, so a bending key slides smoothly
void addSpan(float a, float b, float r, float g, float bl, float amount) {
  for (int i = (int)floorf(a); i < (int)ceilf(b); i++) {
    float cover = min(b, (float)i + 1) - max(a, (float)i);
    if (cover > 0) addPixel(i, r, g, bl, amount * min(cover, 1.0f));
  }
}

// ---------- Events from the MIDI side ----------

void spawnRipple(float center, uint8_t note, uint8_t vel, bool force, float r, float g, float b) {
  Ripple &rp = ripples[rippleNext];
  rippleNext = (rippleNext + 1) % MAX_RIPPLES;
  rp.center = center;
  rp.born = millis();
  rp.note = note;
  rp.vel = vel;
  rp.live = true;
  rp.force = force;
  rp.r = r; rp.g = g; rp.b = b;
}

void wledNoteOn(uint8_t note, uint8_t vel) {
  lastActivity = millis();

  if (learnStep == 1) {
    learnFirst = note;
    learnStep = 2;
  } else if (learnStep == 2 && note != learnFirst) {
    cfg.noteLow = min(note, learnFirst);
    cfg.noteHigh = max(note, learnFirst);
    learnStep = 0;
    rebuildMap();
    settingsDirtyAt = millis();
  }

  if (spanA[note] < 0) return;
  spawnRipple((spanA[note] + spanB[note] - 1) * 0.5f, note, vel, false, 0, 0, 0);
}

void sparkAt(int i, uint8_t v) {
  if (i >= 0 && i < lineLen && spark[i] < v) spark[i] = v;
}

// General MIDI drum map (channel 10 by default)
void drumHit(uint8_t note, uint8_t vel) {
  if (cfg.gentle) return;   // gentle mode: no drum flashes on the strip or the glasses
  uint32_t now = millis();
  portENTER_CRITICAL(&cueLock);
  for (int i = 3; i > 0; i--) { drumRing[i][0] = drumRing[i - 1][0]; drumRing[i][1] = drumRing[i - 1][1]; }
  drumRing[0][0] = note;
  drumRing[0][1] = vel;
  drumSeq = drumSeq + 1;
  portEXIT_CRITICAL(&cueLock);
  changed = true;   // the glasses get it in the next frame, not the next keepalive
  lastActivity = drumAt = now;
  int n = lineLen;
  float v = vel / 127.0f;
  float r, g, b;
  if (note == 35 || note == 36) {                                   // kick
    kickAmp = max(kickAmp, 0.4f + 0.6f * v);
  } else if (note == 37 || note == 38 || note == 39 || note == 40) { // rim, snare, clap
    spawnRipple((n - 1) * 0.5f, note, vel, true, 255, 255, 255);
  } else if (note == 42 || note == 44 || note == 46 || note == 54 || note == 69 || note == 70) {  // hats, shakers
    int count = max(2, n / 20);
    for (int k = 0; k < count; k++) sparkAt(random(n), 120 + 135 * v);
  } else if (note == 41 || note == 43 || note == 45 || note == 47 || note == 48 || note == 50) {  // toms, low to high
    float pos = (note - 41) / 9.0f * (n - 1);
    noteColor(note, vel, r, g, b);
    spawnRipple(pos, note, vel, true, r, g, b);
  } else if (note == 49 || note == 51 || note == 52 || note == 53 || note == 55 || note == 57 || note == 59) {  // cymbals
    cymbalAmp = max(cymbalAmp, 0.5f + 0.5f * v);
  } else {                                                          // anything else: a ripple placed by note
    float pos = (note % 24) / 23.0f * (n - 1);
    noteColor(note, vel, r, g, b);
    spawnRipple(pos, note, vel, true, r, g, b);
  }
}

// 0xF8 clock, 0xFA start, 0xFB continue, 0xFC stop
void clockMessage(uint8_t b, bool fromDin) {
  uint32_t now = millis();
  // Clock from both inputs at once (DAW and drum machine) would count every tick twice:
  // follow whichever source sent the last tick, until it has been quiet for half a second
  static bool clockFromDin = false;
  if (b == 0xF8) {
    if (fromDin != clockFromDin && lastClockAt && now - lastClockAt < 500) return;
    clockFromDin = fromDin;
  }
  if (b == 0xFA) { clockTicks = 0; clockRunning = true; return; }
  if (b == 0xFB) { clockRunning = true; return; }
  if (b == 0xFC) { clockRunning = false; return; }
  if (b != 0xF8) return;
  if (!clockRunning) {          // DAWs keep sending clock while stopped: track nothing, so Continue lands right
    lastClockAt = now;
    return;
  }
  static uint32_t beatStart = 0;
  if (clockTicks % 24 == 0) {
    if (beatStart && now - beatStart > 100 && now - beatStart < 3000)
      bpm = bpm ? bpm * 0.7f + 0.3f * (60000.0f / (now - beatStart)) : 60000.0f / (now - beatStart);
    beatStart = now;
    if (clockRunning) {
      beatAt = now;
      portENTER_CRITICAL(&cueLock);   // the flag and the count go out together
      beatStrong = (clockTicks / 24) % 4 == 0;
      beatSeq = beatSeq + 1;
      portEXIT_CRITICAL(&cueLock);
      changed = true;
      if (cfg.beatLevel) lastActivity = now;
    }
  }
  clockTicks++;
  lastClockAt = now;
}

// Song Position Pointer: in 16th notes since the start of the song (6 clocks each)
void songPosition(uint16_t sixteenths) {
  clockTicks = (uint32_t)sixteenths * 6;
}

// ---------- Drawing ----------

// Lays the drawn line (acc, one value per column) out over the matrix rows into ledBuf.
// Returns true while the piano roll still has something scrolling.
bool composeMatrix(uint32_t now, int bright, const uint8_t *bg, bool test) {
  int W = lineLen, H = matrixRows;
  memset(ledBuf, 0, cfg.ledCount * 3);   // LEDs past the last full row stay dark
  bool busy = false;

  // The current line after brightness and gamma, left to right as seen (Reverse flips it)
  static uint8_t line[MAX_LEDS * 3];
  static float level[MAX_LEDS];
  for (int x = 0; x < W; x++) {
    int src = cfg.reverse ? W - 1 - x : x;
    uint16_t *p = &acc[src * 3];
    level[x] = max(p[0], max(p[1], p[2])) / 255.0f;
    for (int c = 0; c < 3; c++) line[x * 3 + c] = gammaLut[p[c] * bright / 255];
  }

  if (cfg.matrixStyle == 1) {
    // Piano roll: the newest row at the bottom, older rows move up and fade
    uint32_t step = 1000 / max((uint8_t)2, cfg.matrixScroll);
    if (now - rollAt >= step) {
      rollAt = now - rollAt > 4 * step ? now : rollAt + step;
      memmove(&rollBuf[W * 3], rollBuf, (H - 1) * W * 3);
      for (int i = W * 3; i < H * W * 3; i++) rollBuf[i] = rollBuf[i] * 7 / 8;
    }
    memcpy(rollBuf, line, W * 3);          // the bottom row follows the keys live
    for (int i = W * 3; i < H * W * 3 && !busy; i++) busy = rollBuf[i] > 0;
  }

  for (int y = 0; y < H; y++) {
    int fromBottom = H - 1 - y;
    for (int x = 0; x < W; x++) {
      uint8_t px[3];
      if (cfg.matrixStyle == 1) {
        memcpy(px, &rollBuf[(fromBottom * W + x) * 3], 3);
      } else if (cfg.matrixStyle == 0) {
        // Bars: height = how bright the column is, colour at full strength, soft top pixel
        float cover = constrain(level[x] * H - fromBottom, 0.0f, 1.0f);
        int src = cfg.reverse ? W - 1 - x : x;
        for (int c = 0; c < 3; c++) {
          float full = level[x] > 0 ? acc[src * 3 + c] / level[x] : 0;
          px[c] = cover > 0 ? gammaLut[(int)(full * cover) * bright / 255] : 0;
        }
      } else {
        memcpy(px, &line[x * 3], 3);       // tall keys: the whole column
      }
      if (test) {
        // Test pattern: dim white, top row blue, top-left green, bottom-right red
        px[0] = px[1] = px[2] = 30;
        if (y == 0) { px[0] = px[1] = 0; px[2] = 200; }
        if (x == 0 && y == 0) { px[0] = 0; px[1] = 255; px[2] = 0; }
        if (x == W - 1 && y == H - 1) { px[0] = 255; px[1] = 0; px[2] = 0; }
      }
      uint8_t *out = &ledBuf[matrixIndex(x, y) * 3];
      for (int c = 0; c < 3; c++) out[c] = blackout ? 0 : min(255, px[c] + bg[c]);
    }
  }
  return busy || test;
}

// The picture as seen, row by row from the top (for the web page's preview)
uint8_t matrixPixel(int x, int y, int c) { return ledBuf[matrixIndex(x, y) * 3 + c]; }

// Draws one frame into ledBuf. Returns true if anything is lit or moving.
bool renderFrame(uint32_t now, const uint8_t *held) {
  static uint32_t lastT = now;
  uint32_t dt = min(now - lastT, (uint32_t)100);   // after a pause, don't try to catch up
  lastT = now;
  int n = lineLen;
  float decay = cfg.fadeMs ? (float)dt / cfg.fadeMs : 1.0f;
  float frames = dt / 20.0f;   // decays below are tuned for 50 fps
  bool busy = false;

  for (int note = 0; note < 128; note++) {
    if (held[note]) {
      float pressure = cfg.pressure ? max(chanPressure[noteChan[note]], polyPressure[note]) / 127.0f : 0;
      noteLevel[note] = min(1.0f, 0.25f + 0.75f * held[note] / 127.0f + 0.6f * pressure);
      noteVel[note] = held[note];
    } else if (noteLevel[note] > 0) {
      noteLevel[note] = max(0.0f, noteLevel[note] - decay);
    }
    if (noteLevel[note] > 0) busy = true;
  }

  memset(acc, 0, n * 3 * sizeof acc[0]);

  float r, g, b;
  int8_t eo = effectOverride;   // read once: Program Change may reset it meanwhile
  uint8_t effect = eo >= 0 ? eo : cfg.effect;
  if (cfg.gentle && effect >= 2) effect = 1;   // gentle mode: ripple, comet and flash become glow
  int width = cfg.spread + 1;
  float semitone = (float)n / (abs(cfg.noteHigh - cfg.noteLow) + 1);   // LEDs per semitone, for bends

  if (effect == 4) {
    // Flash: the whole range shows the mix of everything sounding
    float mr = 0, mg = 0, mb = 0;
    for (int note = 0; note < 128; note++) {
      if (noteLevel[note] <= 0) continue;
      noteColor(note, noteVel[note], r, g, b);
      mr = max(mr, r * noteLevel[note]);
      mg = max(mg, g * noteLevel[note]);
      mb = max(mb, b * noteLevel[note]);
    }
    for (int i = 0; i < n; i++) addPixel(i, mr, mg, mb, 1);
  } else {
    // Keys and glow; ripple/comet show the pressed key dimmer underneath
    float keyScale = (effect == 2 || effect == 3) ? 0.35f : 1.0f;
    for (int note = 0; note < 128; note++) {
      if (noteLevel[note] <= 0 || spanA[note] < 0) continue;
      noteColor(note, noteVel[note], r, g, b);
      float lv = noteLevel[note] * keyScale;
      float shift = cfg.bendRange ? chanBend[noteChan[note]] / 8192.0f * cfg.bendRange * semitone : 0;
      float a = spanA[note] + shift, z = spanB[note] + shift;
      addSpan(a, z, r, g, b, lv);
      if (effect == 1) {
        for (int d = 1; d <= cfg.spread; d++) {
          float f = lv * (1 - (float)d / (cfg.spread + 1));
          addSpan(a - d, a - d + 1, r, g, b, f);
          addSpan(z + d - 1, z + d, r, g, b, f);
        }
      }
    }
  }

  float life = max(0.4f, cfg.fadeMs / 1000.0f * 2);
  for (Ripple &rp : ripples) {
    if (!rp.live) continue;
    bool asRing = rp.force || effect == 2;
    if (!asRing && effect != 3) { rp.live = false; continue; }
    float t = max((int32_t)0, (int32_t)(now - rp.born)) / 1000.0f;   // born can be a moment after now
    float radius = t * (rp.force ? max(cfg.speed, (uint8_t)80) : cfg.speed);
    float amp = (1 - t / (rp.force ? 0.6f : life)) * (0.3f + 0.7f * rp.vel / 127.0f);
    if (amp <= 0 || radius > n + width * 4) {
      rp.live = false;
      continue;
    }
    busy = true;
    if (rp.force) { r = rp.r; g = rp.g; b = rp.b; }
    else noteColor(rp.note, rp.vel, r, g, b);
    if (asRing) {
      // Ripple: a ring spreading out both ways
      int lo = max(0, (int)(rp.center - radius - width)), hi = min(n - 1, (int)(rp.center + radius + width));
      for (int i = lo; i <= hi; i++) {
        float d = fabsf(fabsf(i - rp.center) - radius);
        if (d < width) addPixel(i, r, g, b, amp * (1 - d / width));
      }
    } else {
      // Comet: two heads flying apart with tails pointing back at the key
      int tail = width * 4;
      for (int k = 0; k < tail; k++) {   // sub-LED positions so the heads glide
        float f = amp * (1 - (float)k / tail);
        float lo = rp.center - radius + k, hi = rp.center + radius - k;
        addSpan(lo, lo + 1, r, g, b, f);
        if (hi - lo >= 1) addSpan(hi - 1, hi, r, g, b, f);
      }
    }
  }

  // Kick: a thump over the whole range in the accent colour
  if (kickAmp > 0.01f) {
    accentColor(r, g, b);
    for (int i = 0; i < n; i++) addPixel(i, r, g, b, kickAmp * 0.5f);   // half: a full-strip flash trips WLED's power limiter
    kickAmp *= powf(0.80f, frames);
    busy = true;
  } else kickAmp = 0;

  // Cymbals: a shower of sparks that thins out
  if (cymbalAmp > 0.02f) {
    int count = max(1, (int)(n * 0.08f * cymbalAmp * frames));
    for (int k = 0; k < count; k++) sparkAt(random(n), 255 * cymbalAmp);
    cymbalAmp *= powf(0.93f, frames);
    busy = true;
  } else cymbalAmp = 0;

  // Mod wheel: sparkle over whatever is lit
  if (modWheel && cfg.modSparkle && !cfg.gentle) {
    float chance = modWheel / 127.0f * 0.06f * frames;
    for (int i = 0; i < n; i++) {
      uint16_t *p = &acc[i * 3];
      if (p[0] + p[1] + p[2] > 60 && random(10000) < chance * 10000) sparkAt(i, 255);
    }
  }

  // Sparkle layer: white, fading
  bool anySpark = false;
  float sparkKeep = powf(0.82f, frames);
  for (int i = 0; i < n; i++) {
    if (!spark[i]) continue;
    anySpark = true;
    addPixel(i, 255, 255, 255, spark[i] / 255.0f);
    spark[i] = spark[i] * sparkKeep;
  }
  busy |= anySpark;

  // Beat pulse from MIDI clock
  if (cfg.beatLevel && !cfg.gentle && beatAt && now - beatAt < 200 && now - lastClockAt < 500) {
    // square root: the gamma curve would otherwise crush a dim pulse to nothing
    float amp = sqrtf(cfg.beatLevel / 255.0f * (beatStrong ? 1.0f : 0.4f)) * (1 - (now - beatAt) / 200.0f);
    accentColor(r, g, b);
    for (int i = 0; i < n; i++) addPixel(i, r, g, b, amp);
    busy = true;
  }

  if (timerRunning(testUntil, now)) {
    // Test pattern: whole range dim white, every 10th LED blue, first green, last red
    for (int i = 0; i < n; i++) {
      uint16_t *p = &acc[i * 3];
      p[0] = p[1] = p[2] = 40;
      if (i % 10 == 0) { p[0] = p[1] = 0; p[2] = 200; }
    }
    acc[0] = 0; acc[1] = 255; acc[2] = 0;
    uint16_t *last = &acc[(n - 1) * 3];
    last[0] = 255; last[1] = 0; last[2] = 0;
    busy = true;
  }

  int bright = brightnessOverride >= 0 ? brightnessOverride : cfg.brightness;
  const uint8_t bg[3] = {(uint8_t)(cfg.background >> 16), (uint8_t)(cfg.background >> 8), (uint8_t)cfg.background};
  if (matrixRows) return composeMatrix(now, bright, bg, timerRunning(testUntil, now)) || busy;
  for (int i = 0; i < n; i++) {
    int src = cfg.reverse ? n - 1 - i : i;
    for (int c = 0; c < 3; c++) {
      // background is added after gamma, as the exact value chosen, so a very dark colour still shows
      int v = gammaLut[acc[src * 3 + c] * bright / 255] + bg[c];
      ledBuf[i * 3 + c] = blackout ? 0 : min(v, 255);
    }
  }
  return busy;
}

// ---------- Network ----------

// Works for a plain IP address or an mDNS name (with or without ".local").
// A name lookup blocks for up to timeoutMs, so the play loop uses a short one: anything
// over ~1 s would make the glasses think the base had gone (prefer an IP address).
bool resolveHost(String host, IPAddress &ip, uint32_t timeoutMs = 1500) {
  host.trim();
  if (host.startsWith("http://")) host.remove(0, 7);
  int slash = host.indexOf('/');
  if (slash >= 0) host.remove(slash);
  if (!host.length()) return false;
  if (ip.fromString(host)) return true;
  if (host.endsWith(".local")) host.remove(host.length() - 6);
  ip = MDNS.queryHost(host, timeoutMs);
  return ip != IPAddress((uint32_t)0);
}

// Tell WLED to leave realtime mode now (its own effect comes back at once instead of after
// its 2.5 s timeout). Short timeout: this runs in the main loop.
void handBack() {
  HTTPClient http;
  http.setConnectTimeout(300);
  http.setTimeout(300);
  http.begin("http://" + wledIp.toString() + "/json/state");
  http.addHeader("Content-Type", "application/json");
  http.POST("{\"live\":false}");
  http.end();
}

bool sendDdp() {
  bool ok = true;
  static uint8_t seq = 0;
  seq = seq % 15 + 1;
  int n = cfg.ledCount;
  for (int first = 0; first < n; first += DDP_MAX_PIXELS) {
    int count = min((int)DDP_MAX_PIXELS, n - first);
    uint32_t offset = (uint32_t)(cfg.ledStart + first) * 3;
    uint16_t len = count * 3;
    bool last = first + count >= n;
    uint8_t h[10] = {
      (uint8_t)(0x40 | (last ? 0x01 : 0)),   // version 1, "push" (show the frame) on the last packet
      seq,
      0x0B,                                   // RGB, 8 bits per channel
      0x01,                                   // destination: the display
      (uint8_t)(offset >> 24), (uint8_t)(offset >> 16), (uint8_t)(offset >> 8), (uint8_t)offset,
      (uint8_t)(len >> 8), (uint8_t)len};
    ddpUdp.beginPacket(wledIp, DDP_PORT);
    ddpUdp.write(h, sizeof h);
    ddpUdp.write(&ledBuf[first * 3], len);
    if (!ddpUdp.endPacket()) { ddpFails++; ok = false; }
  }
  ddpFrames++;
  return ok;
}

// Call from loop(). Draws while the WLED output is on or the preview is open; sends to the WLED
// when it's on and the base is on a network.
void ledsLoop(uint32_t now, const uint8_t *held, bool wledOutput, bool online) {
  static uint32_t fpsAt = 0;
  if (now - fpsAt >= 2000) {
    ddpFps = ddpFrames * 1000.0f / (now - fpsAt);
    ddpFrames = 0;
    fpsAt = now;
  }

  bool send = wledOutput && online;
  if (send) {
    if (wledIpFor != cfg.wledHost) {   // address changed on the web page
      wledIp = IPAddress((uint32_t)0);
      wledIpFor = cfg.wledHost;
      wledLookupAt = 0;
      wledDown = false;
      ddpFailSince = 0;
    }
    // A WLED given by name can get a new address from the router: look it up again every 10 min
    IPAddress literal;
    if (wledIp != IPAddress((uint32_t)0) && !literal.fromString(cfg.wledHost) && now - wledLookupAt > 600000 &&
        now - lastActivity > 30000) {   // only when nobody is playing: the lookup pauses everything briefly
      IPAddress fresh;
      wledLookupAt = now;
      if (resolveHost(cfg.wledHost, fresh, 400)) wledIp = fresh;
    }
    if (wledIp == IPAddress((uint32_t)0)) {
      send = false;
      if (cfg.wledHost.length() && (!wledLookupAt || now - wledLookupAt >= 60000) &&
          (!wledLookupAt || now - lastActivity > 5000)) {
        wledLookupAt = now;
        send = resolveHost(cfg.wledHost, wledIp, 400);
      }
    }
  }
  if (!send) streaming = false;
  if (!send && !timerRunning(previewUntil, now) && !timerRunning(testUntil, now)) return;

  // 50 fps, new notes straight away; Both mode: 40 fps for every frame (src/frame_pacer.h)
  if (!framePacer.due(now, ledsDirty, cfg.mode == MODE_BOTH)) return;
  ledsDirty = false;
  bool busy = renderFrame(now, held) || blackout;
  // Strip flash limiter (src/strip_limiter.*): whole-strip changes at most 3 a second (2 for a red accent)
  if (cfg.stripLimit) stripLimiter.process(ledBuf, min<int>(cfg.ledCount, MAX_LEDS) * 3, now, nf::FlashLimiter::saturatedRed(cfg.color));
  if (busy) lastActivity = now;
  if (!send) return;

  // Quiet for idleSec: stop streaming and let WLED take its strip back
  bool keep = cfg.idleSec == 0 ? lastActivity != 0 : (lastActivity && now - lastActivity < cfg.idleSec * 1000UL);
  if (!keep) {
    if (streaming) handBack();
    streaming = false;
    return;
  }
  if (wledDown) {
    streaming = false;
    if (now - ddpProbeAt < WLED_PROBE_MS) return;
    ddpProbeAt = now;
    if (!sendDdp()) return;
    wledDown = false;   // the probe went out: try streaming again, but give up fast if it fails
    ddpFailSince = 0;
    wledBackAt = now;
    if (LogSerial) LogSerial.println("WLED answering again: streaming");
  }
  if (busy || now - lastDdp >= KEEPALIVE_DDP) {
    bool ok = sendDdp();
    lastDdp = now;
    streaming = true;
    uint32_t limit = now - wledBackAt < 5000 ? WLED_RETRY_DOWN_MS : WLED_DOWN_MS;
    if (ok) ddpFailSince = 0;
    else if (!ddpFailSince) ddpFailSince = now | 1;
    else if (now - ddpFailSince > limit) {
      wledDown = true;
      streaming = false;
      ddpProbeAt = now;
      if (LogSerial) LogSerial.printf("WLED %s not answering: paused, retrying every %lu s\n", wledIp.toString().c_str(),
                                      (unsigned long)(WLED_PROBE_MS / 1000));
    }
  }
}

// One frame as text for the serial "frame" command: one character per LED,
// . = dark, upper case = bright, lower case = dim (R G B Y C M W = colour)
String frameText() {
  String s;
  for (int i = 0; i < cfg.ledCount; i++) {
    uint8_t *p = &ledBuf[i * 3];
    uint8_t m = max(p[0], max(p[1], p[2]));
    if (m < 4) { s += '.'; continue; }
    bool R = p[0] > m / 2, G = p[1] > m / 2, B = p[2] > m / 2;
    char c = R && G && B ? 'w' : R && G ? 'y' : G && B ? 'c' : R && B ? 'm' : R ? 'r' : G ? 'g' : 'b';
    s += m > 60 ? (char)toupper(c) : c;
  }
  return s;
}
