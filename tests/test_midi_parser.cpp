#include "harness.h"
#include "../firmware/base_station/src/midi_parser.h"
#include <vector>

using nf::MidiEvent;
using nf::MidiParser;

static std::vector<MidiEvent> feedAll(MidiParser &p, std::vector<uint8_t> bytes) {
  std::vector<MidiEvent> out;
  for (uint8_t b : bytes) { MidiEvent e = p.feed(b); if (e.kind != MidiEvent::NONE) out.push_back(e); }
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
