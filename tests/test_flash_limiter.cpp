#include "harness.h"
#include "../firmware/base_station/src/flash_limiter.h"
#include <cstring>

using namespace nf;

static GlassesFrame blank() {
  GlassesFrame f;
  memset(&f, 0, sizeof f);
  memcpy(f.magic, "PN2", 3);
  f.version = 3;
  f.group = 1;
  f.beatLevel = 100;
  return f;
}
static const uint32_t ORANGE = 0xFFA000, RED = 0xFF0000;   // ORANGE: an amber that is not a red flash

static void hit(GlassesFrame &f, uint8_t note, uint8_t vel) {
  for (int i = 3; i > 0; i--) { f.drums[i][0] = f.drums[i - 1][0]; f.drums[i][1] = f.drums[i - 1][1]; }
  f.drums[0][0] = note; f.drums[0][1] = vel;
  f.drumSeq++;
}

TEST(frame_layout_unchanged) { CHECK_EQ(sizeof(GlassesFrame), 231); }

TEST(red_is_judged_after_gamma) {
  CHECK(FlashLimiter::saturatedRed(0xFF0000));
  CHECK(FlashLimiter::saturatedRed(0xFF3000));   // a little green: still a red flash
  CHECK(FlashLimiter::saturatedRed(0xFF5000));   // the default accent: 93 % red light after gamma, so it counts
  CHECK(!FlashLimiter::saturatedRed(0xFFA000));  // amber: not a red flash
  CHECK(!FlashLimiter::saturatedRed(0x400000));  // dim red: not counted
  CHECK(!FlashLimiter::saturatedRed(0xFFFFFF));
  CHECK(!FlashLimiter::saturatedRed(0));
}

TEST(drum_hits_faster_than_3_a_second_are_demoted) {
  FlashLimiter L;
  GlassesFrame f = blank();
  L.process(f, 0, ORANGE);
  int full = 0, soft = 0;
  for (uint32_t t = 100; t < 1100; t += 125) {   // 8 hits a second
    hit(f, 36, 120);
    GlassesFrame out = f;
    L.process(out, t, ORANGE);
    if (out.drums[0][1] == 120) full++; else if (out.drums[0][1] == 30) soft++;
    memcpy(f.drums, f.drums, sizeof f.drums);
  }
  CHECK(full <= 3);
  CHECK(full >= 2);
  CHECK_EQ(full + soft, 8);   // every hit still shows: nothing dropped
}

TEST(a_demoted_hit_stays_demoted_in_repeats) {
  FlashLimiter L;
  GlassesFrame f = blank();
  L.process(f, 0, ORANGE);
  hit(f, 38, 100);
  GlassesFrame a = f; L.process(a, 10, ORANGE);    // allowed
  hit(f, 38, 100);
  GlassesFrame b = f; L.process(b, 50, ORANGE);    // 40 ms later: demoted
  CHECK_EQ(b.drums[0][1], 25);
  CHECK_EQ(b.drums[1][1], 100);                    // the earlier hit is untouched
  GlassesFrame c = f; L.process(c, 75, ORANGE);    // keepalive with the same drumSeq
  CHECK_EQ(c.drums[0][1], 25);
  GlassesFrame d = f; L.process(d, 900, ORANGE);   // much later, still the same hit
  CHECK_EQ(d.drums[0][1], 25);
}

TEST(red_accent_allows_only_2_a_second) {
  FlashLimiter L;
  GlassesFrame f = blank();
  L.process(f, 0, RED);
  int full = 0;
  for (uint32_t t = 100; t < 1100; t += 125) {
    hit(f, 36, 120);
    GlassesFrame out = f;
    L.process(out, t, RED);
    if (out.drums[0][1] == 120) full++;
  }
  CHECK(full <= 2);
}

TEST(slow_drums_pass_untouched) {
  FlashLimiter L;
  GlassesFrame f = blank();
  L.process(f, 0, ORANGE);
  for (uint32_t t = 400; t < 4400; t += 400) {     // 2.5 hits a second
    hit(f, 36, 120);
    GlassesFrame out = f;
    L.process(out, t, ORANGE);
    CHECK_EQ(out.drums[0][1], 120);
  }
  CHECK_EQ(L.demoted(), 0);
}

TEST(beat_pulse_is_demoted_after_a_drum_flash) {
  FlashLimiter L;
  GlassesFrame f = blank();
  L.process(f, 0, ORANGE);
  hit(f, 36, 120);
  GlassesFrame a = f; L.process(a, 1000, ORANGE);
  f.beatSeq++;                                     // a beat 100 ms after the kick
  GlassesFrame b = f; L.process(b, 1100, ORANGE);
  CHECK_EQ(b.beatLevel, 25);
  GlassesFrame c = f; L.process(c, 1125, ORANGE);  // the same beat in the next frame
  CHECK_EQ(c.beatLevel, 25);
  f.beatSeq++;                                     // the next beat, 500 ms later
  GlassesFrame d = f; L.process(d, 1600, ORANGE);
  CHECK_EQ(d.beatLevel, 100);
}

TEST(kick_on_the_beat_is_one_flash) {
  FlashLimiter L;
  GlassesFrame f = blank();
  L.process(f, 0, ORANGE);
  hit(f, 36, 120);
  f.beatSeq++;
  GlassesFrame a = f; L.process(a, 1000, ORANGE);
  CHECK_EQ(a.drums[0][1], 120);
  CHECK_EQ(a.beatLevel, 100);
}

TEST(flash_effect_becomes_glow_when_notes_come_fast) {
  FlashLimiter L;
  GlassesFrame f = blank();
  f.effect = 4;
  L.process(f, 0, ORANGE);
  int flashes = 0;
  for (int k = 0; k < 10; k++) {                   // a note every 100 ms
    memset(f.velocity, 0, sizeof f.velocity);
    f.velocity[60 + k] = 100;
    GlassesFrame out = f;
    L.process(out, 100 + k * 100, ORANGE);
    if (out.effect == 4) flashes++;
  }
  CHECK(flashes <= 2);
  memset(f.velocity, 0, sizeof f.velocity);        // stop playing for over a second
  GlassesFrame q = f; L.process(q, 2500, ORANGE);
  f.velocity[70] = 100;
  GlassesFrame r = f; L.process(r, 3000, ORANGE);
  CHECK_EQ(r.effect, 4);                           // back to flash
}

TEST(notes_are_never_touched) {
  FlashLimiter L;
  GlassesFrame f = blank();
  L.process(f, 0, ORANGE);
  for (int k = 0; k < 20; k++) {
    memset(f.velocity, 0, sizeof f.velocity);
    for (int n = 0; n < 6; n++) f.velocity[40 + (k + n) % 40] = 90;   // a big chord every 50 ms
    hit(f, 36, 120);
    GlassesFrame out = f;
    L.process(out, 100 + k * 50, ORANGE);
    CHECK(memcmp(out.velocity, f.velocity, sizeof f.velocity) == 0);
  }
}

TEST(big_chords_hold_back_drums) {
  FlashLimiter L;
  GlassesFrame f = blank();
  L.process(f, 0, ORANGE);
  for (int n = 48; n < 54; n++) f.velocity[n] = 100;   // a 6-note chord
  GlassesFrame a = f; L.process(a, 1000, ORANGE);
  hit(f, 36, 120);                                     // a kick 100 ms later
  GlassesFrame b = f; L.process(b, 1100, ORANGE);
  CHECK_EQ(b.drums[0][1], 30);
}

TEST(millis_wrap) {
  FlashLimiter L;
  GlassesFrame f = blank();
  L.process(f, 0xFFFFFF00u, ORANGE);
  hit(f, 36, 120);
  GlassesFrame a = f; L.process(a, 0xFFFFFF80u, ORANGE);
  hit(f, 36, 120);
  GlassesFrame b = f; L.process(b, 0x00000010u, ORANGE);   // 144 ms later, across the wrap
  CHECK_EQ(b.drums[0][1], 30);
  hit(f, 36, 120);
  GlassesFrame c = f; L.process(c, 0x00000200u, ORANGE);   // 640 ms after the last full one
  CHECK_EQ(c.drums[0][1], 120);
}
