#include "harness.h"
#include "../firmware/base_station/src/midi_parser.h"
#include <vector>

using nf::MidiEvent;
using nf::MidiParser;

static std::vector<MidiEvent> feedAll(MidiParser &p, std::vector<uint8_t> bytes) {
  std::vector<MidiEvent> out;
  for (uint8_t b : bytes) { MidiEvent e = p.feed(b, 0); if (e.kind != MidiEvent::NONE) out.push_back(e); }
  return out;
}

TEST(note_on_and_running_status) {
  MidiParser p;
  auto ev = feedAll(p, {0x90, 60, 100, 64, 90, 60, 0});
  CHECK_EQ(ev.size(), 3);
  CHECK_EQ(ev[0].status, 0x90); CHECK_EQ(ev[0].d1, 60); CHECK_EQ(ev[0].d2, 100);
  CHECK_EQ(ev[1].d1, 64); CHECK_EQ(ev[2].d2, 0);
}

TEST(one_data_byte_messages) {
  MidiParser p;
  auto ev = feedAll(p, {0xC3, 5, 7, 0xD0, 99});
  CHECK_EQ(ev.size(), 3);
  CHECK_EQ(ev[0].status, 0xC3); CHECK_EQ(ev[0].d1, 5); CHECK_EQ(ev[0].d2, 0);
  CHECK_EQ(ev[1].d1, 7);
  CHECK_EQ(ev[2].status, 0xD0);
}

TEST(realtime_inside_a_message) {
  MidiParser p;
  auto ev = feedAll(p, {0x90, 60, 0xF8, 100});
  CHECK_EQ(ev.size(), 2);
  CHECK_EQ(ev[0].kind, MidiEvent::REALTIME); CHECK_EQ(ev[0].status, 0xF8);
  CHECK_EQ(ev[1].kind, MidiEvent::CHANNEL); CHECK_EQ(ev[1].d2, 100);
}

TEST(sysex_cancels_running_status_and_is_skipped) {
  MidiParser p;
  auto ev = feedAll(p, {0x90, 60, 100, 0xF0, 1, 2, 3, 0xF7, 61, 100});
  CHECK_EQ(ev.size(), 1);
  CHECK(p.strayBytes() >= 3);
}

TEST(song_position) {
  MidiParser p;
  auto ev = feedAll(p, {0xF2, 0x10, 0x02});
  CHECK_EQ(ev.size(), 1);
  CHECK_EQ(ev[0].kind, MidiEvent::SONG_POSITION);
  CHECK_EQ(ev[0].position, (2 << 7) | 0x10);
}

TEST(stray_data_before_any_status_is_dropped) {
  MidiParser p;
  auto ev = feedAll(p, {0x00, 0x40, 0x90, 60, 1});
  CHECK_EQ(ev.size(), 1);
  CHECK_EQ(p.strayBytes(), 2);
}

TEST(interrupted_message_is_dropped) {
  MidiParser p;
  auto ev = feedAll(p, {0x90, 60, 0x80, 61, 0});
  CHECK_EQ(ev.size(), 1);
  CHECK_EQ(ev[0].status, 0x80); CHECK_EQ(ev[0].d1, 61);
}

TEST(one_stray_active_sensing_byte_does_not_arm) {
  MidiParser p;
  p.feed(0xFE, 100);
  CHECK(!p.senseArmed());
  CHECK(!p.senseTimedOut(5000));
  p.feed(0xFE, 3000);            // a second one, but 2.9 s later: still not armed
  CHECK(!p.senseArmed());
}

TEST(two_sensing_bytes_arm_then_silence_times_out_once) {
  MidiParser p;
  p.feed(0xFE, 1000);
  p.feed(0xFE, 1300);
  CHECK(p.senseArmed());
  CHECK(!p.senseTimedOut(1600));  // 300 ms of quiet: fine
  p.feed(0x90, 1600); p.feed(60, 1601); p.feed(100, 1602);
  CHECK(!p.senseTimedOut(1900));  // any byte counts
  CHECK(p.senseTimedOut(1940));   // 338 ms of nothing
  CHECK(!p.senseTimedOut(2500));  // only once
  CHECK(!p.senseArmed());
}

TEST(sensing_rearms_after_timeout) {
  MidiParser p;
  p.feed(0xFE, 0); p.feed(0xFE, 300);
  CHECK(p.senseTimedOut(1000));
  p.feed(0xFE, 5000);
  CHECK(!p.senseArmed());
  p.feed(0xFE, 5300);
  CHECK(p.senseArmed());
}

TEST(sensing_times_wrap_safely) {
  MidiParser p;
  p.feed(0xFE, 0xFFFFFE00u); p.feed(0xFE, 0xFFFFFE00u + 300);   // last byte at 0xFFFFFF2C
  CHECK(p.senseArmed());
  CHECK(!p.senseTimedOut(0x00000010u));   // 228 ms after the last byte, across the wrap
  CHECK(p.senseTimedOut(0x00000100u));    // 468 ms
}

TEST(sensing_does_not_disturb_a_message) {
  MidiParser p;
  p.feed(0x90, 0); p.feed(60, 0);
  MidiEvent e = p.feed(0xFE, 0);
  CHECK_EQ(e.kind, MidiEvent::REALTIME);
  e = p.feed(100, 0);
  CHECK_EQ(e.kind, MidiEvent::CHANNEL);
  CHECK_EQ(e.d2, 100);
}
