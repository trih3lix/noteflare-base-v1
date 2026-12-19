// NoteFlare - MIDI-to-light base station for the Piano Sunglasses (ESP32-S3-Zero)
//
// Keyboard DIN MIDI OUT -> H11L1 -> GPIO5
// DAW <-> native USB MIDI (shows up as "NoteFlare" on the computer)
// Outputs, picked on the settings page ("Send notes to"):
//   Glasses  ESP-NOW broadcast -> glasses (the original behaviour)
//   WLED     the base draws the notes and streams them to a WLED LED strip over Wi-Fi (wled_out.h)
//   Both     both at once
//
// Merges notes from the keyboard and the DAW into one 128-note state. The glasses get the
// whole state on every change plus every 25 ms (KEEPALIVE_MS; 50 ms while also streaming to a WLED),
// so a lost packet is corrected on the next
// one and no key can get stuck lit. Keyboard messages are also passed on to the DAW over USB.
//
// Changing settings (no reflashing needed):
//   Phone/PC browser  Glasses mode: join the Wi-Fi "NoteFlare-XXXX" (password noteflare),
//                     the page pops up, or open http://192.168.4.1
//                     WLED/Both mode: http://noteflare.local on the home Wi-Fi
//   BOOT button       press: next mode (Glasses -> WLED -> Both), the base restarts
//                     hold 3 s: restart into the setup hotspot (if the home Wi-Fi changed)
//   USB serial        "help" lists commands, e.g.  set mode wled   set wled_host 192.168.1.50
//
// Status LED (onboard RGB):
//   at power-up, 1 s in the mode colour: magenta = Glasses, orange = WLED, white = Both
//   dim cyan = joining the home Wi-Fi, cyan blink every 3 s = setup hotspot is on
//   green flash = DIN MIDI, blue flash = USB MIDI, solid red = radio failed to start
//
// Arduino IDE setup (esp32 core 3.x by Espressif Systems; built and tested with 3.3.7):
//   Tools > Board:            "ESP32S3 Dev Module"
//   Tools > USB Mode:         "USB-OTG (TinyUSB)"        <-- required for USB MIDI
//   Tools > USB CDC On Boot:  "Disabled"                 <-- the sketch starts its own USB serial port
//                                                        (after setting its own USB ID, see setup())
//   Tools > Upload Mode:      "USB-OTG CDC (TinyUSB)"    (later uploads reset the board themselves)
//   Tools > Flash Size:       "4MB",  PSRAM: "Disabled"
//   Tools > Partition Scheme: "Minimal SPIFFS (1.9MB APP with OTA)"  <-- needed for updates over Wi-Fi
//                             (two app slots: the base's own updates and the glasses-image relay use
//                             the spare slot; "Huge APP (No OTA)" has none, so both would fail)
// arduino-cli FQBN:
//   esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,UploadMode=cdc,FlashSize=4M,PSRAM=disabled,PartitionScheme=min_spiffs
// First upload only: hold BOOT, tap RESET, release BOOT, pick the COM port that appears, upload,
// then tap RESET. After that the "NoteFlare" serial port resets the board for each upload.
// No extra libraries needed.

#include <USB.h>
#include <USBCDC.h>
#include <USBMIDI.h>

#if ARDUINO_USB_CDC_ON_BOOT
#error "Set Tools > USB CDC On Boot to Disabled: with it on, USB starts before setup() and the board keeps the chip's default USB ID, which Windows hands to Espressif's debug driver instead of MIDI."
#endif
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include "src/midi_parser.h"
#include "src/frame_pacer.h"
#include "src/radio_health.h"
#include "src/radio_sched.h"
#include "src/diag.h"

#define FW_VERSION "1.6"            // NoteFlare v1.6 (shown on the settings page and by "status")

// ---------------- Wiring / fixed settings ----------------
// (everything else is on the settings page, see settings.h)
const int      MIDI_RX_PIN     = 5;    // <- H11L1 pin 4
const int      MIDI_TX_PIN     = 6;    // not connected (no MIDI out)
const int      STATUS_LED_PIN  = 21;   // onboard RGB LED: 21 on the Waveshare ESP32-S3-Zero, 48 on most Super Minis; -1 if none
const int      BUTTON_PIN      = 0;    // BOOT button

const uint8_t  GROUP           = 1;    // must match the glasses; change if two rigs share a room

// Radio to the glasses (sent from its own task on core 0, so a slow settings-page request can't hold it up).
// Broadcast: one packet serves every pair of glasses, however many there are, so there are no ACKs.
// Instead each change is repeated and the whole state is re-sent regularly; the timing (gap between new
// frames, repeats, keepalive) is in src/radio_sched.h.
const bool     FAST_RADIO      = false;  // off: tested 2026-11-20 on core 3.3.7, setting any rate on the base's
                                         // broadcast peer (11g 6M, HT20 MCS0) and the glasses heard nothing at all.
                                         // The base stays at the 1 Mbps default; the glasses' replies use 6M fine.
const wifi_phy_rate_t RADIO_RATE = WIFI_PHY_RATE_6M;   // used only with FAST_RADIO

const bool     LOG_MIDI        = true; // print received MIDI to the USB serial port when it's open
// ------------------------------------------

// Every note's velocity (0 = not sounding): what the glasses and the WLED strip show
struct NoteState {
  uint8_t velocity[128];
};
NoteState state = {{0}};

// Must match the glasses sketch. One packet carries the keys and the colours (v1.0 sent two).
struct __attribute__((packed)) GlassesFrame {
  char    magic[3];        // "PN2"
  uint8_t version;         // 3 (v1.3; 2 = the frame without the effect block, still read by the glasses)
  uint8_t group;
  uint8_t seq;             // +1 per new frame; repeats keep the number (the glasses count lost frames)
  uint8_t wifiChannel;     // the channel the base is on (glasses that hear it on a neighbouring channel move over)
  uint8_t brightness;      // glasses brightness 0-255 (setting "glasses_bright")
  uint8_t palette[2];      // white, black: 0 pitch, 1 rainbow, 2 velocity, 3 single, 4 channel
  uint8_t color[2][3];     // white, black colour (RGB) for "single"
  uint8_t velocity[128];   // per MIDI note, 0 = key up
  uint8_t channel[64];     // MIDI channel 0-15 each note was last played on, two notes per byte (even note low)
  // v3: the strip's look and the drum pads, so the glasses do the same (knobs bound with MIDI Learn included)
  uint8_t effect;          // 0 keys, 1 glow, 2 ripple, 3 comet, 4 flash
  uint8_t spread;          // glow halo / ripple width, strip LEDs
  uint8_t speed;           // ripple / comet travel, strip LEDs per second
  uint16_t fadeMs;         // released keys fade over this long
  uint8_t background[3];   // shown on dark keys
  uint8_t modWheel;        // CC1 (0 when Mod wheel sparkle is off)
  uint8_t beatSeq;         // +1 per MIDI clock beat
  uint8_t beatLevel;       // beat pulse strength, 0 = off
  uint8_t beatStrong;      // 1 = this beat is the "1"
  int16_t bendCents;       // pitch bend of the channel last played, in cents (range setting applied)
  uint8_t drumSeq;         // +1 per drum hit
  uint8_t drums[4][2];     // the last 4 drum hits, newest first: note, velocity
};
static_assert(sizeof(GlassesFrame) <= 250, "ESP-NOW v1 payload limit");

const uint8_t BROADCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

volatile bool changed = true;   // set by the note code, taken by the radio task
volatile bool otaServing = false;   // a pair is downloading an update: keep the air clear (ota.h)
volatile uint32_t radioAirUs = 0;    // smoothed time from esp_now_send to "sent" (queue + air), for "status"
volatile uint32_t radioSentAt = 0;
volatile uint32_t radioFrames = 0;
// Diagnostics for the 2026-11-30 radio stall (shown in "status" as "diag")
volatile uint32_t radioFails = 0, radioCbs = 0, radioTaskTick = 0, radioFailSince = 0;
volatile int      radioLastErr = 0;
volatile uint32_t ddpFails = 0;
// MIDI in -> the first glasses frame that carries it (set by the note code, measured by the radio task)
volatile uint32_t latencyFrom = 0;   // micros() of the oldest note change not yet sent; 0 = none
nf::LatencyStats latency;            // written by the radio task, read for "status"
// Another NoteFlare base heard on our channel (its glasses frames): both would drive the same glasses
volatile uint32_t foreignBaseAt = 0;
uint8_t foreignBaseMac[6];
// Radio watchdog: in Both / Glasses mode the Wi-Fi driver can stop underneath us under heavy load
// (ESP-NOW then fails with ESP_ERR_ESPNOW_NOT_INIT and the web page is gone too). Restart the base
// after 3 s of failed sends (src/radio_health.h; planned pauses left out); the count survives the restart (shown in "status").
RTC_NOINIT_ATTR uint32_t stallMagic, stallRestarts, stallLastErr;
// The last stall, kept across the restart for "status": uptime (s), last Wi-Fi event, and what the
// driver said when asked for its mode / AP info at that moment (0 = fine, else an esp_err_t)
RTC_NOINIT_ATTR uint32_t stallAtS, stallWifiEv, stallModeErr, stallApErr, stallReinits, stallReinitOk;
nf::RadioHealth radioHealth;              // radio task only (src/radio_health.h)
volatile bool radioStalled = false;       // the radio task's verdict, for radioWatchdog() in loop()
// Planned radio pause (Wi-Fi scan, update network up/down): failed sends until then don't count
volatile uint32_t radioPauseUntil = 0;
void radioPause(uint32_t ms) { radioPauseUntil = nf::pauseUntil(millis(), ms); }
volatile int      wifiLastEvent = -1;
volatile uint32_t wifiLastEventAt = 0, wifiStops = 0, wifiDisconnects = 0;
uint32_t statusOffAt = 0;
int      lastNote = -1;

USBMIDI usbMidi("NoteFlare");      // MIDI port name the DAW shows
USBCDC  LogSerial;                  // USB serial port for the MIDI log, commands and uploads

#include "settings.h"
#include "wled_out.h"
#include "mapping.h"
#include "net.h"
#include "ota.h"
#include "looks.h"

bool glassesOn() { return cfg.mode == MODE_GLASSES || cfg.mode == MODE_BOTH; }
bool wledOn()    { return cfg.mode == MODE_WLED || cfg.mode == MODE_BOTH; }

// ---------- Radio task ----------
//
// Reads state.velocity and the settings without a lock: they are single bytes written by loop() on
// the other core, so the worst case is a frame that is one note behind, fixed by the next one.

GlassesFrame frame = {{'P', 'N', '2'}, 3, GROUP, 0, 0, 255, {0, 0}, {{0}}, {0}, {0}};

void onRadioSent(const esp_now_send_info_t *, esp_now_send_status_t) {
  radioCbs++;
  uint32_t us = micros() - radioSentAt;
  radioAirUs = radioAirUs ? (radioAirUs * 7 + us) / 8 : us;
}

void buildFrame() {
  bool own = cfg.paletteBlack != PALETTE_SAME;
  uint8_t ch = 0;
  wifi_second_chan_t second;
  if (esp_wifi_get_channel(&ch, &second) == ESP_OK) frame.wifiChannel = ch;
  frame.brightness = cfg.glassesBright;
  frame.palette[0] = cfg.palette;
  frame.palette[1] = own ? cfg.paletteBlack : cfg.palette;
  uint32_t c[2] = {cfg.color, own ? cfg.colorBlack : cfg.color};
  for (int i = 0; i < 2; i++) {
    frame.color[i][0] = c[i] >> 16; frame.color[i][1] = c[i] >> 8; frame.color[i][2] = c[i];
  }
  if (blackout) memset(frame.velocity, 0, sizeof frame.velocity);
  else memcpy(frame.velocity, (const void *)state.velocity, sizeof frame.velocity);
  int8_t eo = effectOverride;   // read once: the loop core may reset it to -1 between two reads
  frame.effect = eo >= 0 ? eo : cfg.effect;
  frame.spread = cfg.spread;
  frame.speed = cfg.speed;
  frame.fadeMs = cfg.fadeMs;
  uint32_t bg = blackout ? 0 : cfg.background;
  frame.background[0] = bg >> 16; frame.background[1] = bg >> 8; frame.background[2] = bg;
  frame.modWheel = cfg.modSparkle && !blackout ? modWheel : 0;
  frame.beatLevel = blackout ? 0 : cfg.beatLevel;
  int lastCh = lastNote >= 0 ? noteChan[lastNote] : 0;
  frame.bendCents = cfg.bendRange ? (int32_t)chanBend[lastCh] * cfg.bendRange * 100 / 8192 : 0;
  portENTER_CRITICAL(&cueLock);   // the counts and what they count, from the same moment
  frame.beatSeq = beatSeq;
  frame.beatStrong = beatStrong;
  if (!blackout) {   // during Blackout the glasses get no new hits
    frame.drumSeq = drumSeq;
    for (int i = 0; i < 4; i++) { frame.drums[i][0] = drumRing[i][0]; frame.drums[i][1] = drumRing[i][1]; }
  }
  portEXIT_CRITICAL(&cueLock);
  for (int i = 0; i < 64; i++) frame.channel[i] = (noteChan[2 * i] & 15) | (noteChan[2 * i + 1] & 15) << 4;
}

void sendFrame() {
  radioSentAt = micros();
  esp_err_t e = esp_now_send(BROADCAST, (const uint8_t *)&frame, sizeof frame);
  uint32_t now = millis();
  radioHealth.sent(e == ESP_OK, now, nf::pausedAt(radioPauseUntil, now));
  radioFailSince = radioHealth.failing() ? radioHealth.failSince() | 1 : 0;
  if (e == ESP_OK) {
    radioFrames = radioFrames + 1;
    uint32_t t0 = latencyFrom;
    if (t0) { latencyFrom = 0; latency.add(micros() - t0); }
    return;
  }
  radioFails = radioFails + 1;
  if (radioLastErr != e || radioHealth.takeNewRun()) {
    radioLastErr = e;
    if (LogSerial) LogSerial.printf("[diag] esp_now_send failed: %d (0x%x) at %lu ms\n", e, e, (unsigned long)now);
  }
}

void radioTask(void *) {
  nf::RadioScheduler sched;
  for (;;) {
    uint32_t now = millis();
    otaRadioTick(now);   // a glasses update offer, while one is open
    if (glassesOn()) {
      bool c = __atomic_exchange_n(&changed, false, __ATOMIC_SEQ_CST);   // take it; a change set meanwhile stays
      nf::RadioScheduler::Action a = sched.tick(now, c, otaServing, streaming);
      if (c) changed = true;   // not sent yet (inside the gap): put it back
      if (a == nf::RadioScheduler::SEND_NEW) {
        frame.seq++;
        buildFrame();
        sendFrame();
      } else if (a == nf::RadioScheduler::RESEND) {
        sendFrame();   // same frame, same seq
      }
    }
    // Sends failing for 1.5 s: try bringing ESP-NOW back up once before the watchdog restarts the base
    if (radioHealth.wantReinit(now)) {
      stallReinits = stallReinits + 1;
      wifi_mode_t m;
      esp_err_t me = esp_wifi_get_mode(&m);
      esp_now_deinit();
      esp_err_t ie = esp_now_init();
      if (ie == ESP_OK) {
        esp_now_register_recv_cb(onRadioReceive);
        esp_now_register_send_cb(onRadioSent);
        addBroadcastPeer(netState == NET_HOTSPOT ? WIFI_IF_AP : WIFI_IF_STA);
      }
      if (LogSerial) LogSerial.printf("[diag] ESP-NOW re-init: mode err %d, init %d\n", me, ie);
    }
    if (radioHealth.takeRecovered()) {   // it came back
      stallReinitOk = stallReinitOk + 1;
      if (LogSerial) LogSerial.println("[diag] ESP-NOW back after re-init");
    }
    radioStalled = radioHealth.stalled(now);
    radioTaskTick = now;
    vTaskDelay(1);   // 1 ms
  }
}

void startRadioTask() {
  esp_now_register_send_cb(onRadioSent);
  xTaskCreatePinnedToCore(radioTask, "radio", 4096, nullptr, 5, nullptr, 0);
}

// ---------- Status LED ----------

uint32_t ledShown = 0xFFFFFFFF;

void setStatus(uint8_t r, uint8_t g, uint8_t b) {
  uint32_t c = (uint32_t)r << 16 | g << 8 | b;
  if (STATUS_LED_PIN < 0 || c == ledShown) return;
  rgbLedWrite(STATUS_LED_PIN, r, g, b);
  ledShown = c;
}

void flashStatus(uint8_t r, uint8_t g, uint8_t b) {
  if (cfg.statusLed == 2) return;               // LED set to off
  setStatus(r, g, b);
  statusOffAt = millis() + 30;
}

void showMode() {
  const uint8_t C[3][3] = {{60, 0, 60}, {80, 25, 0}, {50, 50, 50}};
  setStatus(C[cfg.mode][0], C[cfg.mode][1], C[cfg.mode][2]);
}

// ---------- MIDI ----------

// e.g. "DIN  note on   ch 1  C4  (60)  vel 100". Only prints while a serial monitor is open,
// so it never slows anything down when the base runs off a charger.
void logMessage(const char *source, uint8_t status, uint8_t d1, uint8_t d2) {
  if (!LOG_MIDI || !LogSerial) return;
  static const char *NAMES[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  uint8_t type = status & 0xF0, ch = (status & 0x0F) + 1;
  if (type == 0x90 || type == 0x80) {
    bool on = type == 0x90 && d2 > 0;
    LogSerial.printf("%-4s %-8s ch %2u  %s%d (%u)  vel %u\n", source, on ? "note on" : "note off",
                  ch, NAMES[d1 % 12], d1 / 12 - 1, d1, d2);
  } else {
    LogSerial.printf("%-4s msg 0x%02X ch %2u  %u %u\n", source, type, ch, d1, d2);
  }
}

// ---------- Note state ----------
//
// state.velocity (what the glasses get) holds the notes that are SOUNDING. Each note keeps a
// bit per input and channel ("slot" = source * 16 + channel, source 0 = DIN, 1 = USB):
//   heldMask       keys held down
//   susMask        released while that slot's sustain pedal was down
//   sostenutoMask  latched by the sostenuto pedal (CC66)
// A note sounds while any mask has a bit set, so the same note from the DAW and from the
// keyboard (or an overlapping re-trigger) can't switch the other one off.
// Drum-channel and control-channel notes never go in it.

const uint8_t SRC_DIN = 0, SRC_USB = 1;
uint32_t heldMask[128], susMask[128], sostenutoMask[128];
bool     slotPedal[32], slotSostenuto[32];
uint8_t  noteVelocity[128];

void updateNote(uint8_t note) {
  uint8_t vel = (heldMask[note] | susMask[note] | sostenutoMask[note]) ? noteVelocity[note] : 0;
  if (state.velocity[note] != vel) {
    if (!latencyFrom) latencyFrom = micros() | 1;
    state.velocity[note] = vel;
    changed = true;
    ledsDirty = true;
  }
}

void updatePedalSummary(uint8_t ch) {
  pedal[ch] = slotPedal[ch] || slotPedal[16 + ch];
}

// Clears notes. ch = 0-15 or -1 for all. hard = also notes held by the pedals, and the pedals
// themselves (All Sound Off, Reset, panic). Soft (CC123 All Notes Off) is like lifting every key:
// notes whose pedal is down keep sounding.
void notesOffMask(uint32_t mask, int ch, bool hard);
void allNotesOff(int ch, bool hard) {
  notesOffMask(ch < 0 ? 0xFFFFFFFFUL : ((1UL << ch) | (1UL << (16 + ch))), ch, hard);
}

// Everything from one input (SRC_DIN / SRC_USB), e.g. when the computer goes away
void clearSource(uint8_t src) {
  notesOffMask(0xFFFFUL << (16 * src), -2, true);
}

// mask = slots to clear. ch = the channel for the per-channel extras, -1 all, -2 none.
void notesOffMask(uint32_t mask, int ch, bool hard) {
  for (int note = 0; note < 128; note++) {
    uint32_t wasHeld = heldMask[note] & mask;
    heldMask[note] &= ~mask;
    if (hard) {
      susMask[note] &= ~mask;
      sostenutoMask[note] &= ~mask;
      polyPressure[note] = 0;
    } else if (cfg.sustain) {
      for (int sl = 0; sl < 32; sl++)
        if ((wasHeld >> sl & 1) && slotPedal[sl]) susMask[note] |= 1UL << sl;
    }
    updateNote(note);
  }
  if (!hard) return;
  for (int sl = 0; sl < 32; sl++)
    if (mask >> sl & 1) slotPedal[sl] = slotSostenuto[sl] = false;
  for (int c = 0; c < 16; c++) {
    if (ch == -2 || (ch >= 0 && c != ch)) { updatePedalSummary(c); continue; }
    chanPressure[c] = 0;
    updatePedalSummary(c);
  }
}

// USB host gone (cable pulled, computer asleep): set from the USB task, handled in loop()
volatile bool usbGone = false;
void onUsbEvent(void *, esp_event_base_t base, int32_t id, void *) {
  if (base == ARDUINO_USB_EVENTS && (id == ARDUINO_USB_STOPPED_EVENT || id == ARDUINO_USB_SUSPEND_EVENT)) usbGone = true;
}
void allNotesOff(int ch) { allNotesOff(ch, true); }

void setPedal(uint8_t slot, bool down) {
  slotPedal[slot] = down;
  updatePedalSummary(slot & 15);
  if (down) return;
  for (int note = 0; note < 128; note++) {
    if (!(susMask[note] >> slot & 1)) continue;
    susMask[note] &= ~(1UL << slot);
    updateNote(note);
  }
}

void setSostenuto(uint8_t slot, bool down) {
  if (down == slotSostenuto[slot]) return;
  slotSostenuto[slot] = down;
  uint32_t bit = 1UL << slot;
  for (int note = 0; note < 128; note++) {
    if (down && (heldMask[note] & bit)) sostenutoMask[note] |= bit;   // latch what is held right now
    if (!down && (sostenutoMask[note] & bit)) {
      sostenutoMask[note] &= ~bit;
      updateNote(note);
    }
  }
}

// Every channel message from either input ends up here. src = SRC_DIN or SRC_USB.
void applyMessage(uint8_t status, uint8_t d1, uint8_t d2, uint8_t src) {
  uint8_t type = status & 0xF0, ch = status & 0x0F;
  uint8_t slot = src * 16 + ch;
  uint32_t bit = 1UL << slot;

  // Knobs, faders, pads and buttons bound with MIDI Learn drive their function and nothing else
  if (mapMessage(type, ch, d1, d2)) return;

  // Control channel: Program Change 1-5 (sent as 0-4) = effect, CC7 = strip brightness. Nothing else.
  if (cfg.ctlCh && ch + 1 == cfg.ctlCh) {
    if (type == 0xC0 && d1 <= 4) effectOverride = d1;                        // live only, never saved
    if (type == 0xC0 && nf::lookForProgram(d1)) recallLook(nf::lookForProgram(d1));   // PC 9-16: saved looks 1-8
    if (type == 0xB0 && d1 == 7) brightnessOverride = d2 * 2 + (d2 > 63);    // 0-127 -> 0-255
    return;
  }

  bool drums = cfg.drumMask >> ch & 1;
  if (cfg.midiChannel && ch + 1 != cfg.midiChannel && !drums) return;

  switch (type) {
    case 0x90:
      if (d2 > 0) {
        lastNote = d1;
        if (drums) { drumHit(d1, d2); break; }
        heldMask[d1] |= bit;
        susMask[d1] &= ~bit;                 // struck again: held by the key now
        noteVelocity[d1] = d2;
        noteChan[d1] = ch;
        polyPressure[d1] = 0;
        updateNote(d1);
        wledNoteOn(d1, d2);
        break;
      }
      // Note On with velocity 0 = Note Off
    case 0x80:
      if (drums || !(heldMask[d1] & bit)) break;   // not held by this input/channel
      heldMask[d1] &= ~bit;
      if (cfg.sustain && slotPedal[slot]) susMask[d1] |= bit;
      if (!heldMask[d1]) polyPressure[d1] = 0;
      updateNote(d1);
      break;
    case 0xA0:   // poly aftertouch
      polyPressure[d1] = d2;
      break;
    case 0xB0:   // control change
      if (d1 == 64) setPedal(slot, d2 >= 64);                   // sustain
      else if (d1 == 66) setSostenuto(slot, d2 >= 64);          // sostenuto: holds only the keys down when pressed
      else if (d1 == 1) modWheel = d2;
      else if (d1 == 120) allNotesOff(ch, true);                // All Sound Off: everything, now
      else if (d1 >= 123) allNotesOff(ch, false);               // All Notes Off (+ mode messages): like lifting all keys
      else if (d1 == 121) {                                     // Reset All Controllers
        setPedal(slot, false);
        setSostenuto(slot, false);
        chanBend[ch] = 0;
        chanPressure[ch] = 0;
        modWheel = 0;
        for (int n = 0; n < 128; n++)
          if (noteChan[n] == ch) polyPressure[n] = 0;
      }
      break;
    case 0xD0:   // channel aftertouch
      chanPressure[ch] = d1;
      break;
    case 0xE0:   // pitch bend
      chanBend[ch] = (int16_t)((d2 << 7) | d1) - 8192;
      break;
  }
}

// Clock, Start, Continue, Stop, Active Sensing, Reset
void applyRealtime(uint8_t b, bool fromDin) {
  if (b == 0xFE) {
    // Active Sensing: the DIN parser tracks it (src/midi_parser.*); nothing to do here
  } else if (b == 0xFF) {                   // System Reset: back to a clean state
    if (fromDin) return;                    // on DIN a cable glitch can look like 0xFF: only trust it from the DAW
    allNotesOff(-1, true);
    for (int c = 0; c < 16; c++) { chanBend[c] = 0; chanPressure[c] = 0; }
    modWheel = 0;
    effectOverride = -1;
    brightnessOverride = -1;
  } else {
    clockMessage(b, fromDin);
  }
  if (LogSerial && LOG_MIDI && (b == 0xFA || b == 0xFB || b == 0xFC))
    LogSerial.printf("%-4s %s\n", fromDin ? "DIN" : "USB", b == 0xFA ? "start" : b == 0xFB ? "continue" : "stop");
}

void forwardToUsb(uint8_t status, uint8_t d1, uint8_t d2) {
  midiEventPacket_t p = {(uint8_t)(status >> 4), status, d1, d2};   // cable 0, CIN = message type
  usbMidi.writePacket(&p);
}

// DIN parser (src/midi_parser.*): channel messages with running status, realtime bytes (which may
// arrive in the middle of another message) and Song Position. Other SysEx / system common is skipped.
nf::MidiParser dinParser;

void dinByte(uint8_t b) {
  nf::MidiEvent e = dinParser.feed(b, millis());
  switch (e.kind) {
    case nf::MidiEvent::REALTIME:    // handle and pass on to the DAW
      applyRealtime(e.status, true);
      if (e.status != 0xFE && e.status != 0xFF) {   // never pass on Reset: a wiring glitch can look like 0xFF
        midiEventPacket_t p = {0x0F, e.status, 0, 0};
        usbMidi.writePacket(&p);
      }
      break;
    case nf::MidiEvent::SONG_POSITION:
      songPosition(e.position);
      break;
    case nf::MidiEvent::CHANNEL:
      applyMessage(e.status, e.d1, e.d2, SRC_DIN);
      forwardToUsb(e.status, e.d1, e.d2);
      logMessage("DIN", e.status, e.d1, e.d2);
      flashStatus(0, 60, 0);
      break;
    default:
      break;
  }
}

void readUsb() {
  midiEventPacket_t p;
  while (usbMidi.readPacket(&p)) {
    uint8_t cin = p.header & 0x0F;
    if (cin >= 0x8 && cin <= 0xE) {          // channel voice messages
      applyMessage(p.byte1, p.byte2 & 0x7F, p.byte3 & 0x7F, SRC_USB);
      logMessage("USB", p.byte1, p.byte2 & 0x7F, p.byte3 & 0x7F);
      if ((p.byte1 & 0xF0) == 0x90 || (p.byte1 & 0xF0) == 0x80) flashStatus(0, 0, 60);
    } else if ((cin == 0xF || cin == 0x5) && p.byte1 >= 0xF8) {   // single-byte realtime
      applyRealtime(p.byte1, false);
    } else if (cin == 0x3 && p.byte1 == 0xF2) {                  // Song Position Pointer
      songPosition(((p.byte3 & 0x7F) << 7) | (p.byte2 & 0x7F));
    }
  }
}

// ---------- Demo ----------
//
// A 7-second performance played through the same code as real MIDI: a scale, a chord held
// with the sustain pedal, a mod-wheel sparkle and pitch-bend wobble, then a drum groove.
// Started from the web page or the serial "demo" command, to try settings with no keyboard
// (the glasses show it too).

struct DemoEvent { uint16_t at; uint8_t status, d1, d2; };
std::vector<DemoEvent> demo;
size_t   demoNext = 0;
uint32_t demoStart = 0;

void startDemo() {
  demo.clear();
  uint8_t ch = cfg.midiChannel ? cfg.midiChannel - 1 : 0;
  uint8_t dr = 9;                // first drum channel (only used when there is one)
  for (int c = 15; c >= 0; c--)
    if (cfg.drumMask >> c & 1) dr = c;
  auto ev = [&](uint16_t t, uint8_t type, uint8_t a, uint8_t b) {
    demo.push_back({t, (uint8_t)(type | (type == 0xF0 ? 0 : ch)), a, b});
  };
  auto drum = [&](uint16_t t, uint8_t note, uint8_t vel) {
    demo.push_back({t, (uint8_t)(0x90 | dr), note, vel});
    demo.push_back({(uint16_t)(t + 80), (uint8_t)(0x80 | dr), note, 0});
  };
  const uint8_t scale[8] = {60, 62, 64, 65, 67, 69, 71, 72};
  for (int i = 0; i < 8; i++) {
    ev(i * 170, 0x90, scale[i], 60 + i * 9);
    ev(i * 170 + 150, 0x80, scale[i], 0);
  }
  ev(1500, 0xB0, 64, 127);                                     // pedal down
  const uint8_t chord[5] = {48, 60, 64, 67, 72};
  for (uint8_t n : chord) { ev(1500, 0x90, n, 105); ev(1750, 0x80, n, 0); }   // keys up, pedal holds
  ev(2000, 0xB0, 1, 110);                                      // mod wheel up
  for (int k = 0; k <= 10; k++) ev(2400 + k * 40, 0xE0, 0, 64 + k * 6);     // bend up
  for (int k = 0; k <= 10; k++) ev(3000 + k * 40, 0xE0, 0, 124 - k * 6);    // and back
  ev(3500, 0xE0, 0, 64);
  ev(3600, 0xB0, 1, 0);
  ev(3800, 0xB0, 64, 0);                                       // pedal up: chord fades
  const uint16_t beat = 250;
  for (int bar = 0; bar < 2 && cfg.drumMask; bar++) {
    uint16_t t0 = 4100 + bar * 8 * beat;
    for (int i = 0; i < 8; i++) drum(t0 + i * beat, 42, 70);   // hats
    drum(t0, 36, 120);                                         // kick
    drum(t0 + 2 * beat, 38, 110);                              // snare
    drum(t0 + 4 * beat, 36, 120);
    drum(t0 + 5 * beat, 36, 90);
    drum(t0 + 6 * beat, 38, 115);
  }
  if (cfg.drumMask) {
    drum(4100 + 16 * beat, 49, 127);                           // crash
    drum(4100 + 16 * beat, 36, 127);
  }
  std::stable_sort(demo.begin(), demo.end(), [](const DemoEvent &a, const DemoEvent &b) { return a.at < b.at; });
  demoStart = millis();
  demoNext = 0;
}

void demoTick(uint32_t now) {
  while (demoNext < demo.size() && now - demoStart >= demo[demoNext].at) {
    const DemoEvent &e = demo[demoNext++];
    applyMessage(e.status, e.d1, e.d2, SRC_DIN);
  }
}

// ---------- Serial commands ----------

void printSettings() {
  for (const Field &f : FIELDS) {
    LogSerial.printf("  %-11s %s", f.key, fieldValueText(f, false).c_str());
    if (f.names) {
      LogSerial.print("   (");
      for (int i = 0; i < f.nameCount; i++) LogSerial.printf("%s%d=%s", i ? " " : "", i, f.names[i]);
      LogSerial.print(")");
    }
    LogSerial.println();
  }
}

void runCommand(String line) {
  line.trim();
  if (!line.length()) return;
  String cmd = line, rest;
  int sp = line.indexOf(' ');
  if (sp > 0) { cmd = line.substring(0, sp); rest = line.substring(sp + 1); rest.trim(); }
  cmd.toLowerCase();

  if (cmd == "help") {
    LogSerial.println("Commands:\n  status            network, WLED and mode\n  get               all settings\n"
                      "  set KEY VALUE     change a setting (saved; mode/Wi-Fi ones restart the base)\n"
                      "  learn             next two keys pressed set the lowest and highest note\n"
                      "  test              light the WLED range for 5 s\n"
                      "  demo              play a 7 s demo (scale, pedal chord, bend, drums)\n"
                      "  frame             draw the LED range as text (. dark, R G B Y C M W colours, lower case = dim)\n"
                      "  midi 90 3C 64     feed raw MIDI bytes (hex) through the DIN input, e.g. note on C4\n"
                      "  look              list saved looks; look 3 recalls, look 0 = default, look save 3 NAME\n"
                      "  reboot\n"
                      "  factory           forget all settings and restart\n"
                      "e.g.  set wifi_ssid MyHouse   set wifi_pass secret   set mode wled   set wled_host 192.168.1.50");
  } else if (cmd == "status") {
    LogSerial.println(statusJson());
  } else if (cmd == "get") {
    printSettings();
  } else if (cmd == "set") {
    int s2 = rest.indexOf(' ');
    String key = s2 > 0 ? rest.substring(0, s2) : rest, value = s2 > 0 ? rest.substring(s2 + 1) : "";
    bool restart;
    String errors = applySettings(&key, &value, 1, restart);
    if (!findField(key)) LogSerial.println("Unknown setting, try: get");
    else if (errors != "[]") LogSerial.println(errors);
    else {
      saveSettings();
      LogSerial.printf("%s = %s%s\n", key.c_str(), fieldValueText(*findField(key), false).c_str(),
                       restart ? "  (restart the base to use it: reboot)" : "");
    }
  } else if (cmd == "learn") {
    learnStep = 1;
    LogSerial.println("Press the lowest key, then the highest");
  } else if (cmd == "test") {
    testUntil = millis() + 5000;
    lastActivity = millis();
  } else if (cmd == "demo") {
    startDemo();
    LogSerial.println("Playing the demo (7 s)");
  } else if (cmd == "frame") {
    previewUntil = millis() + 1000;
    renderFrame(millis(), state.velocity);
    LogSerial.println(frameText());
  } else if (cmd == "midi") {
    int count = 0;
    while (rest.length()) {
      int s2 = rest.indexOf(' ');
      String byteText = s2 > 0 ? rest.substring(0, s2) : rest;
      rest = s2 > 0 ? rest.substring(s2 + 1) : "";
      rest.trim();
      dinByte(strtoul(byteText.c_str(), nullptr, 16));
      count++;
    }
    LogSerial.printf("fed %d bytes\n", count);
  } else if (cmd == "look" || cmd == "looks") {
    // look            list    look 3   recall    look 0   default    look save 3 Ballad    look clear 3
    String sub = rest, arg;
    int sp2 = rest.indexOf(' ');
    if (sp2 > 0) { sub = rest.substring(0, sp2); arg = rest.substring(sp2 + 1); arg.trim(); }
    if (!rest.length()) {
      for (int i = 1; i <= nf::LOOK_SLOTS; i++) LogSerial.printf("  %d  %s\n", i, lookUsed[i] ? lookNames[i].c_str() : "(empty)");
    } else if (sub == "save") {
      int sp3 = arg.indexOf(' ');
      int slot = (sp3 > 0 ? arg.substring(0, sp3) : arg).toInt();
      String name = sp3 > 0 ? arg.substring(sp3 + 1) : "Look " + String(slot);
      LogSerial.println(saveLook(slot, name) ? "Saved" : "Use: look save 1-8 NAME (1-16 characters)");
    } else if (sub == "clear") {
      clearLook(arg.toInt());
      LogSerial.println("Cleared");
    } else if (isDigit(rest[0])) {
      LogSerial.println(recallLook(rest.toInt()) ? "Recalled" : "No look in that slot");
    } else {
      LogSerial.println("Use: look, look 3, look 0, look save 3 NAME, look clear 3");
    }
  } else if (cmd == "reboot") {
    ESP.restart();
  } else if (cmd == "factory") {
    resetSettings();
    ESP.restart();
  } else {
    LogSerial.println("Unknown command, try: help");
  }
}

void readSerial() {
  static String line;
  while (LogSerial.available()) {
    char c = LogSerial.read();
    if (c == '\n' || c == '\r') { runCommand(line); line = ""; }
    else if (line.length() < 200) line += c;
  }
}

// ---------- BOOT button ----------

void buttonTick(uint32_t now) {
  static uint32_t downAt = 0;
  bool down = digitalRead(BUTTON_PIN) == LOW;
  if (down && !downAt) downAt = now;
  if (downAt && now - downAt > 3000) setStatus(0, 40, 40);   // let go now for the hotspot
  if (!down && downAt) {
    uint32_t held = now - downAt;
    downAt = 0;
    if (held < 40) return;   // bounce
    if (held > 3000) {
      prefs.begin("piano", false);
      prefs.putBool("ap_once", true);
      prefs.end();
    } else {
      cfg.mode = (cfg.mode + 1) % 3;
      saveSettings();
      showMode();
      delay(700);
    }
    ESP.restart();
  }
}

// ---------- Setup / loop ----------

// Background pattern when no note flash is showing. Highest priority first:
//   yellow fast blink       MIDI Learn (key range or knob) waiting for you
//   red slow breathing      Blackout on
//   rainbow                 demo playing
//   2 white blinks          settings just saved
//   dim cyan, steady        joining the home Wi-Fi
//   red double blink /4 s   a pair of glasses reports a low battery
//   yellow triple blink /4 s  another NoteFlare base is sending to glasses on this channel
//   orange double blink /5 s  WLED address set but the strip isn't answering
//   cyan blink /3 s         setup hotspot on
//   white tick per beat     MIDI clock running (brighter on the 1)
//   magenta tick /3 s       glasses connected (one tick per pair)
//   dim orange glow         streaming to the WLED strip
// Note flashes (green = 5-pin MIDI, blue = USB) go over all of it. Setting "status_led": all / notes / off.
void statusTick(uint32_t now) {
  if (statusOffAt) {
    if ((int32_t)(now - statusOffAt) < 0) return;
    statusOffAt = 0;
  }
  if (cfg.statusLed != 0) { setStatus(0, 0, 0); return; }
  auto blinks = [&](uint32_t period, int count, uint32_t on = 70, uint32_t gap = 180) {
    uint32_t t = now % period;
    for (int k = 0; k < count; k++)
      if (t >= k * (on + gap) && t < k * (on + gap) + on) return true;
    return false;
  };
  bool clockOn = lastClockAt && now - lastClockAt < 1000 && clockRunning;
  if (learnStep || mapLearn >= 0) {
    if (now % 250 < 125) setStatus(60, 45, 0); else setStatus(0, 0, 0);
  } else if (blackout) {
    float k = 0.5f - 0.5f * cosf(now % 2400 / 2400.0f * 6.2832f);
    setStatus(4 + (uint8_t)(36 * k), 0, 0);
  } else if (demoStart && demoNext < demo.size()) {
    float r, g, b;
    hsv((now % 1500) / 1500.0f, 1, 40, r, g, b);
    setStatus(r, g, b);
  } else if (settingsSavedAt && now - settingsSavedAt < 500) {
    uint32_t t = now - settingsSavedAt;
    if (t < 80 || (t >= 200 && t < 280)) setStatus(40, 40, 40); else setStatus(0, 0, 0);
  } else if (netState == NET_CONNECTING) {
    setStatus(0, 8, 8);
  } else if (glassesOn() && glassesCount(true) && blinks(4000, 2)) {
    setStatus(70, 0, 0);
  } else if (foreignBaseRecent(now) && blinks(4000, 3)) {
    setStatus(60, 45, 0);
  } else if (wledOn() && cfg.wledHost.length() && (wledIp == IPAddress((uint32_t)0) || wledDown) && networkUp() && blinks(5000, 2)) {
    setStatus(70, 25, 0);
  } else if (netState == NET_HOTSPOT && now % 3000 < 60) {
    setStatus(0, 40, 40);
  } else if (clockOn && beatAt && now - beatAt < 50) {
    setStatus(beatStrong ? 35 : 12, beatStrong ? 35 : 12, beatStrong ? 35 : 12);
  } else if (glassesOn() && glassesCount() && blinks(3000, min(glassesCount(), 5), 40, 200) && now % 3000 > 1000) {
    setStatus(30, 0, 30);
  } else if (wledOn() && streaming) {
    setStatus(6, 2, 0);
  } else {
    setStatus(0, 0, 0);
  }
}

void setup() {
  // Own USB product ID. The default (303A:1001) is the same ID the chip's built-in
  // USB-Serial/JTAG uses, and Windows binds Espressif's WinUSB debug driver to it,
  // which swallows the MIDI interface so no DAW can see it.
  USB.VID(0x303A);
  USB.PID(0x8F43);   // was 8F42 as "Piano Glasses"; a new ID so Windows doesn't keep showing the old name
  USB.productName("NoteFlare");
  USB.manufacturerName("NoteFlare");
  usbMidi.begin();
  LogSerial.begin(115200);   // USB CDC; the baud rate is ignored
  USB.onEvent(onUsbEvent);
  USB.begin();

  Serial1.setRxBufferSize(1024);   // room for MIDI while a web request is being answered
  Serial1.begin(31250, SERIAL_8N1, MIDI_RX_PIN, MIDI_TX_PIN);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  captureDefaultLook();   // before loadSettings(): the built-in look, for "Default look"
  loadSettings();
  parseMap(cfg.midiMap);
  prefs.begin("piano", false);
  bool forceHotspot = prefs.getBool("ap_once", false);
  if (forceHotspot) prefs.remove("ap_once");
  prefs.end();

  showMode();
  initWled();

  if (!startNetwork(forceHotspot)) {
    setStatus(60, 0, 0);
    while (true) {
      if (LogSerial) LogSerial.println("ESP-NOW failed to start");
      delay(1000);
    }
  }
  if (stallMagic != 0x5748) {
    stallMagic = 0x5748;
    stallRestarts = stallLastErr = stallAtS = stallWifiEv = stallModeErr = stallApErr = stallReinits = stallReinitOk = 0;
  }
  WiFi.onEvent([](arduino_event_id_t e, arduino_event_info_t) {
    wifiLastEvent = e;
    wifiLastEventAt = millis();
    if (e == ARDUINO_EVENT_WIFI_STA_STOP) wifiStops++;
    if (e == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) wifiDisconnects++;
  });
  startRadioTask();
  setupOta();
  setupLooks();
  delay(1000);
  setStatus(0, 0, 0);
}

void radioWatchdog(uint32_t now) {
  if (!radioStalled) return;   // decided by the radio task (src/radio_health.h), pauses already left out
  uint32_t since = radioFailSince;
  if (LogSerial) LogSerial.printf("[diag] radio stalled %lu ms (err %d, last Wi-Fi event %d at %lu ms): restarting\n",
                                  (unsigned long)(now - since), radioLastErr, wifiLastEvent, (unsigned long)wifiLastEventAt);
  stallRestarts++;
  stallLastErr = radioLastErr;
  stallAtS = now / 1000;
  stallWifiEv = wifiLastEvent;
  wifi_mode_t m;
  stallModeErr = esp_wifi_get_mode(&m);
  wifi_ap_record_t ap;
  stallApErr = esp_wifi_sta_get_ap_info(&ap);
  delay(50);
  ESP.restart();
}

void loop() {
  while (Serial1.available()) dinByte(Serial1.read());
  readUsb();
  readSerial();

  uint32_t now = millis();
  // (the glasses are sent to from radioTask)
  radioWatchdog(now);

  // DIN keyboard sent Active Sensing and then went quiet: cable pulled or keyboard off
  // Only the keyboard's own notes and pedals: what the DAW holds over USB keeps sounding
  if (dinParser.senseTimedOut(now)) clearSource(SRC_DIN);

  // Computer unplugged, asleep or the DAW port closed mid-note: the note-offs will never come
  if (usbGone) {
    usbGone = false;
    clearSource(SRC_USB);
  }

  demoTick(now);
  ledsLoop(now, state.velocity, wledOn(), networkUp());
  networkLoop(now);
  otaLoop(now);

  if (settingsDirtyAt && now - settingsDirtyAt > 2000) saveSettings();
  buttonTick(now);
  statusTick(now);
}
