# NoteFlare Base Station v1

A small do-it-yourself box that turns live MIDI into light. Plug in a keyboard's MIDI OUT
(5-pin DIN) or a computer (USB-C, where it shows up as a MIDI device called "NoteFlare"), and
it sends every note as light, by one of these:

- **ESP-NOW radio** to NoteFlare wearables (glasses, pendants and the like)
- **Wi-Fi to a [WLED](https://kno.wled.ge) LED strip or matrix** (DDP stream), which the base draws itself
- **Both** at once

You change settings in a phone browser (a setup hotspot, or `http://noteflare.local` on your
home Wi-Fi), with the BOOT button, or over the USB serial port. New firmware can be sent over Wi-Fi.

This is v1: an ESP32-S3-Zero, an H11L1 opto-isolator and a DIN socket on a 3 x 7 cm perfboard,
in a printed snap-together box. It's open source. NoteFlare v2 (a custom circuit board with
more features) is a separate product and isn't in this repo.

![Box, DIN end](base_box_render_din_end.png)

## What's new in v1.7

- **Flash limiters** for the glasses and the strip: whole-view flashes from drums, the beat pulse and the Flash
  effect are held to 3 a second (2 with a red accent), softened rather than dropped. On by default. A
  **gentle mode** removes flashes and fast motion altogether. See [docs/flash_limiter.md](docs/flash_limiter.md),
  and check the light at the eye before using glasses near an audience.
- **Saved looks**: 8 looks plus the default one, recalled from the page, serial or Program Change 9-16 on the
  control channel.
- **Security**: the settings page only answers to its own address and to itself (no cross-site changes),
  PINs are 4-8 digits with a wrong-PIN lockout, and Wi-Fi updates need a PIN. The glasses-update offer
  never sends the hotspot password over the radio.
- **Reliability**: a stray Active Sensing byte or a quiet keyboard no longer clears the computer's notes,
  bad stored settings can't stop the base starting, a Wi-Fi scan can't trip the radio watchdog, and the
  radio leaves more air for repeats when you play fast.
- **Diagnostics** in `status`: MIDI-to-radio latency, another base on the same channel, how often the
  limiters acted.

The build guide PDF still describes v1.6 for setup; the PIN and update steps above are the differences.

## Build one

Everything is in the **[Base Station Build Guide (PDF)](NoteFlare_Base_Station_Build_Guide.pdf)**:
parts list, board layout, soldering, printing, first upload and troubleshooting.

| What | Files |
|---|---|
| Firmware (Arduino, ESP32 core 3.x) | [firmware/base_station](firmware/base_station) |
| Case: box and snap-on lid | `base_box.stl`, `base_lid.stl` (`base_lid.3mf` has the clear music-note window painted) |
| Soldering jigs (optional) | `solder_jig_cradle.stl`, `solder_jig_headers.stl` |
| Schematic and board layout | [docs/base_station_schematic.svg](docs/base_station_schematic.svg), [docs/base_station_layout.png](docs/base_station_layout.png) |
| Guide source | [docs/guide/guide_base.html](docs/guide/guide_base.html) |

## Firmware

Arduino IDE with the **esp32 core 3.x by Espressif** (tested with 3.3.7). No extra libraries.
The board settings are at the top of [base_station.ino](firmware/base_station/base_station.ino):

- Board: ESP32S3 Dev Module
- USB Mode: USB-OTG (TinyUSB). **This one is required for USB MIDI.**
- USB CDC On Boot: Disabled
- Upload Mode: USB-OTG CDC (TinyUSB)
- Flash Size: 4MB; PSRAM: Disabled
- Partition Scheme: Minimal SPIFFS (1.9MB APP with OTA)

With arduino-cli the FQBN is:

```
esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,UploadMode=cdc,FlashSize=4M,PSRAM=disabled,PartitionScheme=min_spiffs
```

For the first upload only: hold BOOT, tap RESET, release BOOT, upload, then tap RESET. After that the
board resets itself for each upload, and [tools/ota_push.ps1](tools/ota_push.ps1) can build
and send new firmware over Wi-Fi.

Since v1.7, updates over Wi-Fi (base and glasses firmware) need a settings PIN of 4 to 8 digits. Set the
first one from a phone on the base's setup hotspot (`NoteFlare-XXXX`; hold BOOT 3 s to start it), or over
USB serial with `set pin 1234`. Then `.\tools\ota_push.ps1 -Pin 1234`.

### Nothing lights up?

With default settings, the status LED on the board shows the mode colour (magenta) for about 1 s at power-up,
then blinks cyan briefly every 3 s while the setup hotspot is on. Between blinks it's dark. If you don't see that:

1. **Tap RESET.** After the first upload with BOOT and RESET, the firmware doesn't start until you do.
2. **Look for the `NoteFlare-XXXX` Wi-Fi hotspot on your phone.** If it shows up, the firmware is running,
   so check the LED: go to step 3. If it doesn't, go to step 4. (A base set to join your home Wi-Fi
   doesn't show the hotspot while it's connected.)
3. **Check the LED pin.** `STATUS_LED_PIN` near the top of
   [base_station.ino](firmware/base_station/base_station.ino) is 21, for the Waveshare ESP32-S3-Zero. Most
   ESP32-S3 Super Minis use 48. Change it to match your board and upload again. If you see the mode colour at
   power-up but no blinks, the pin is right: check that the status LED setting is `all` (`set status_led all`
   over USB serial).
4. **Check the board and the Arduino settings.** An **ESP32-S3** is required. Set USB Mode to USB-OTG (TinyUSB),
   which USB MIDI needs, and USB CDC On Boot to Disabled (the sketch won't compile with it on). Set the rest as
   listed above, then upload again with the BOOT and RESET steps, and tap RESET at the end.

A solid red LED is a different problem: the radio didn't start.

## Tools

- `tools/build.ps1`: run the PC-side tests and compile the firmware (flashes nothing)
- `tools/ota_push.ps1`: build the firmware and update a base over Wi-Fi (Windows PowerShell, arduino-cli)
- `docs/base_serial_log.ps1`: log the base's USB serial output with timestamps
- `docs/mock_base_server.py`: a fake base, so you can work on the settings page without hardware
  (`python docs/mock_base_server.py`, then open http://localhost:8765)

## Rebuilding the models and drawings

The STLs are generated by scripts, so change the script and rebuild rather than editing an STL.
Use [Blender](https://www.blender.org) 5.1 and run from this folder:

```
blender -b --factory-startup --python docs/build_base_box.py      # base_box.stl, base_lid.stl
blender -b --factory-startup --python docs/build_solder_jigs.py   # the two jigs
blender -b --factory-startup --python docs/build_base_box.py --python docs/render_base_box.py   # renders
```

The schematic and layout drawings come from `python docs/draw_base_schematic.py` and
`python docs/draw_base_layout.py` (matplotlib, schemdraw).

Print settings and notes from the original build: 0.6 mm nozzle and 0.2 mm layers, in PLA or PETG.

## Licence

MIT: see [LICENSE](LICENSE). Use it, change it, sell what you build with it. Just keep the
copyright notice.
