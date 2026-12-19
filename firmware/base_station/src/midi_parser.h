// DIN MIDI byte parser. Plain C++ (no Arduino headers) so the PC-side tests in tests/ can build it.
//
// Channel messages with running status; realtime bytes (0xF8-0xFF) may arrive in the middle of another
// message without disturbing it; Song Position Pointer is reported; SysEx bodies and the other system
// common messages are skipped; data bytes with no status byte before them are dropped.
//
// Active Sensing: a keyboard that sends 0xFE every ~300 ms and then goes quiet has been unplugged or switched
// off. The parser arms the check only after TWO 0xFE within SENSE_ARM_MS, so one stray 0xFE (a keyboard
// powering up, a glitch on the opto) can't make it believe this keyboard sends sensing.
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
  static constexpr uint32_t SENSE_ARM_MS = 1000;     // two 0xFE this close together arm the check
  static constexpr uint32_t SENSE_TIMEOUT_MS = 330;  // armed and no byte at all for this long = gone

  // Feed one byte that arrived at nowMs; returns the completed event, or kind NONE.
  MidiEvent feed(uint8_t b, uint32_t nowMs);
  // True once when an armed Active Sensing source has gone quiet; the check then disarms until it re-arms.
  bool senseTimedOut(uint32_t nowMs);
  bool senseArmed() const { return senseArmed_; }
  void reset() { running_ = 0; count_ = 0; spp_ = false; senseArmed_ = senseSeen_ = false; }
  uint32_t strayBytes() const { return stray_; }

 private:
  uint8_t running_ = 0;   // running status (channel messages only; 0 = none)
  uint8_t data_[2] = {0, 0};
  uint8_t count_ = 0;
  bool spp_ = false;      // collecting the two data bytes of a Song Position Pointer
  uint32_t stray_ = 0;
  bool senseArmed_ = false, senseSeen_ = false;   // seen = one 0xFE so far, at senseAt_
  uint32_t senseAt_ = 0, lastByteAt_ = 0;
};

}  // namespace nf
