// The frame the base broadcasts to the glasses ("PN2" v3). Plain C++. Byte layout must stay as the glasses read it.
#pragma once
#include <stdint.h>

namespace nf {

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
static_assert(sizeof(GlassesFrame) == 231, "the glasses read a 231-byte v3 frame");

}  // namespace nf
