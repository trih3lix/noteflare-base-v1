// DIN MIDI byte parser. Plain C++ (no Arduino headers) so the PC-side tests in tests/ can build it.
//
// Channel messages with running status; realtime bytes (0xF8-0xFF) may arrive in the middle of another
// message without disturbing it; Song Position Pointer is reported; SysEx bodies and the other system
// common messages are skipped; data bytes with no status byte before them are dropped.
#pragma once
#include <stdint.h>

namespace nf {

struct MidiEvent {
  enum Kind : uint8_t { NONE, CHANNEL, REALTIME, SONG_POSITION } kind = NONE;
  uint8_t status = 0;     // CHANNEL: 0x80-0xEF; REALTIME: the byte
  uint8_t d1 = 0, d2 = 0; // CHANNEL: data (d2 = 0 for one-data-byte messages)
  uint16_t position = 0;  // SONG_POSITION: sixteenths
};

class MidiParser {
 public:
  // Feed one byte; returns the completed event, or kind NONE.
  MidiEvent feed(uint8_t b);
  void reset() { running_ = 0; count_ = 0; spp_ = false; }
  uint32_t strayBytes() const { return stray_; }

 private:
  uint8_t running_ = 0;   // running status (channel messages only; 0 = none)
  uint8_t data_[2] = {0, 0};
  uint8_t count_ = 0;
  bool spp_ = false;      // collecting the two data bytes of a Song Position Pointer
  uint32_t stray_ = 0;
};

}  // namespace nf
