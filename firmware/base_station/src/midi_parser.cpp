#include "midi_parser.h"

namespace nf {

MidiEvent MidiParser::feed(uint8_t b, uint32_t now) {
  MidiEvent e;
  lastByteAt_ = now;               // any byte counts as "still there"
  if (b == 0xFE && !senseArmed_) {
    if (senseSeen_ && now - senseAt_ <= SENSE_ARM_MS) senseArmed_ = true;
    else { senseSeen_ = true; senseAt_ = now; }
  }
  if (b >= 0xF8) {                 // realtime: report it, keep the message being collected
    e.kind = MidiEvent::REALTIME;
    e.status = b;
    return e;
  }
  if (b & 0x80) {                  // status byte: a half-collected message is dropped
    running_ = b < 0xF0 ? b : 0;   // SysEx and system common cancel running status
    spp_ = b == 0xF2;
    count_ = 0;
    return e;
  }
  if (spp_) {
    data_[count_++] = b;
    if (count_ == 2) {
      e.kind = MidiEvent::SONG_POSITION;
      e.position = (uint16_t)(data_[1] << 7 | data_[0]);
      spp_ = false;
      count_ = 0;
    }
    return e;
  }
  if (!running_) { stray_++; return e; }   // SysEx body or a stray byte
  data_[count_++] = b;
  uint8_t type = running_ & 0xF0;
  uint8_t need = (type == 0xC0 || type == 0xD0) ? 1 : 2;
  if (count_ < need) return e;
  count_ = 0;
  e.kind = MidiEvent::CHANNEL;
  e.status = running_;
  e.d1 = data_[0];
  e.d2 = need == 2 ? data_[1] : 0;
  return e;
}

bool MidiParser::senseTimedOut(uint32_t now) {
  if (!senseArmed_ || now - lastByteAt_ <= SENSE_TIMEOUT_MS) return false;
  senseArmed_ = senseSeen_ = false;
  return true;
}

}  // namespace nf
