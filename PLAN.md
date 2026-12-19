# Base firmware v1.7: fix plan

Working list for issues #1-16. One iteration = one row: branch, fix, host tests + ESP32 compile, PR with
"Fixes #n", merge, tick the row here (in the same PR). No base is flashed while this list is open; hardware
checks collect in "Bench checklist" below for the end.

## Rules
- Branch from `origin/main` as `fix/<issue>-<slug>`. One PR per row, squash-merge once `tools/build.ps1` passes.
- `tools/build.ps1` = host tests (`tests/run_tests.ps1`, zig/g++/clang++/cl) + `arduino-cli compile` for the
  V1 FQBN (esp32 core 3.3.7). Report flash size in each PR body. The app slot is 1.9 MB (`min_spiffs`).
- Testable logic goes in `firmware/base_station/src/` as plain C++ (no Arduino headers), each with
  `tests/test_*.cpp`. The sketch includes them. Arduino builds `src/` recursively.
- Keep the glasses protocol (PN2 v3 / PNS v1-v4 / PNU v1) byte-for-byte: no glasses update needed.
- This repo is public and MIT: write everything in V1's own code, and copy nothing from elsewhere.
- `FW_VERSION` becomes "1.7" in the last row.

## Rows (in order)
| # | Issue(s) | Work | Status |
|---|---|---|---|
| 1 | #14 (tests part) | `tests/harness.h`, `tests/run_tests.ps1`, `tools/build.ps1`; move the DIN parser into `src/midi_parser.*` (behaviour unchanged) with tests | done |
| 2 | #7, #6 | Arm sensing on two 0xFE within 1 s; timeout clears DIN only. Tests | done |
| 3 | #4, #5 | `settingsFrozen`; range-check loaded settings (`src/settings_rules.*`, tests) | done |
| 4 | #8, #10 | Read once / `portMUX` around drum ring / `beatStrong` before `beatSeq`; Both mode 40 fps for every frame | done |
| 5 | #1, #2 | Always the hidden one-time update network; offer built locally, published under a lock | done |
| 6 | #3 | `radioPause()` around scans and AP switches; radio health in `src/radio_health.h` with tests | done |
| 7 | #9 | Send scheduler in `src/radio_sched.*` (7 ms gap, +4/+12 repeats, skip stale repeats) with tests | done |
| 8 | #11 | `X-NoteFlare` header on POSTs + Host check (`src/web_rules.*`, tests); page + `ota_push.ps1` | done |
| 9 | #13 | Rate gate for discover / WLED lookup, PIN when set | done |
| 10 | #12 | PIN 4-8 digits, constant-time compare, per-client throttle, first PIN from hotspot only, OTA needs a PIN; page + `ota_push.ps1` + guide note | done |
| 11 | #14 (rest) | `latency_us`, `foreign_base`, wearables 32 -> 64 | done |
| 12 | #16 | Presets: 8 slots + default, page, serial, PC 9-16 on the control channel | done (named "Saved looks") |
| 13 | #15 | Flash limiter: design note first (`docs/flash_limiter.md`), then glasses-frame limiter + tests | done |
| 14 | #15 | Strip limiter (`strip_limit`), gentle mode, page | done |
| 15 | - | `FW_VERSION` 1.7, README/serial help, final full build, bench checklist complete | done |

## Bench checklist (for Jason, after row 15)
Filled in as rows land: what to check on a real base, and what each row could not prove on the PC.

- [ ] Row 1: play a keyboard over DIN with a DAW open: notes, sustain, pitch bend, MIDI clock and Song Position
  all still reach the glasses/strip and the DAW (the DIN parser moved to `src/midi_parser.*`).
- [ ] Row 2: keyboard that sends Active Sensing (most Yamaha/Roland): hold a DAW note over USB and a pedalled
  chord on the keyboard, pull the DIN cable: the keyboard's notes go out within ~0.35 s, the DAW note stays lit.
  A keyboard that doesn't send sensing: notes never clear by themselves.
- [ ] Row 3: Factory reset from the page right after turning a MIDI-Learn knob: after the restart every setting
  is default (hotspot `NoteFlare-XXXX`, no PIN). Optional: write `mode` = 9 into NVS with a scratch sketch,
  flash v1.7: the base starts in Glasses mode and `status` shows `"bad_settings":"mode"`.
- [ ] Row 4: Both mode with a ripple effect and drums: the strip runs about 40 fps (DDP packet count in
  `status`), drum hits on the glasses match the pads, the beat pulse's strong "1" lands on the downbeat, and a
  30-minute soak shows no `stallRestarts`. Program Change on the control channel switches effects cleanly.
- [ ] Row 5: glasses update from the home Wi-Fi (Both/WLED mode): a pair joins `NoteFlare-XXXX-up` and updates.
  From the setup hotspot (Glasses mode, `ap_pass` set to 20 characters): the page warns, the phone drops off,
  a pair updates within the 5 minutes, then `NoteFlare-XXXX` comes back with the same password and the phone
  rejoins. Glasses keep showing notes during both (ESP-NOW over the swapped network).
- [ ] Row 6: Glasses mode, glasses lit: press Scan on the page 5 times in a row, offer and stop a glasses update,
  and (Both mode) pull the router: `status` → `diag` shows no new `stall_restarts`/`reinits`. Then a real stall
  (if one shows up in a Both-mode soak) still restarts the base after ~3 s.
- [ ] Row 7: fast trills and runs for 60 s in Glasses and in Both mode: the glasses' `loss` % in the page's list
  stays at or below v1.6's, no stuck keys, and the latency still feels immediate (new frames are now >= 7 ms
  apart; the second of two notes closer than that waits up to 5 ms).
- [ ] Row 8: the page works at http://noteflare.local, at the base's IP and at http://192.168.4.1 on the hotspot
  (save a setting, blackout, panic, upload). From another origin (e.g. a local HTML file with a form posting to
  http://noteflare.local/api/config) the base answers 400 "didn't come from the NoteFlare page". `curl -H
  "Host: evil.example" http://<ip>/api/status` → 400. `ota_push.ps1` still updates.
- [ ] Row 9: page "Find WLED" and "Load segments" still work; a second press within 10 s says "Busy: try again in N s";
  with a PIN set they ask for it. While playing, pressing them shows at most one ~1-3 s pause per 10 s.
- [ ] Row 10 (before flashing v1.7, note: **v1.7 refuses Wi-Fi updates until a PIN is set**; flash it over USB
  or set the PIN first). With no PIN: set one from the home Wi-Fi → refused with the hotspot/USB hint; from a
  phone on the hotspot → saved; `set pin 1234` on serial → saved; `set pin 12` → refused. Six wrong PINs from
  one phone → "try again in 30 s", a second phone still unlocks. Base and glasses uploads: refused without a
  PIN, work with it (page and `ota_push.ps1 -Pin`). A 1-3 digit PIN from v1.6 still unlocks.
- [ ] Row 11: play for a minute: `status` → `latency_us` avg in the low milliseconds, max under ~15 ms. Power a
  second base (or a v2) on the same channel: within 5 s `foreign_base` is true, the page shows the warning chip and
  the status LED does a yellow triple blink every 4 s; it clears ~5 s after the other base goes off.
- [ ] Row 12: save two looks from the page (needs the PIN if set), recall them by tapping (no PIN) and by Program
  Change 9/10 on the control channel; strip and glasses change, the page's controls follow. "Default look" puts
  the look back to the built-in one without touching Wi-Fi/mode/MIDI/PIN. Survives a restart. Serial: `look`,
  `look 2`, `look save 3 Test`, `look clear 3`.
- [ ] Row 13 (**before any audience use**): glasses on a dummy head or a phone in slow motion (240 fps) at the eye
  position, flash limiter on, accent orange (red rule): play 8th-note kicks at 140 BPM with the beat pulse on and
  the Flash effect, then a red accent. Count full-brightness whole-view flashes per second: no more than 2 (red)
  or 3 (amber `#FFA000`); the softened ones clearly dimmer. Notes always light immediately. `status` →
  `flash_demoted` rises. Then turn the limiter off and confirm the difference is visible.
- [ ] Row 14: strip in WLED mode: Flash effect with fast notes and a strobing look (background flipping by knob)
  are slowed to at most 3 big changes a second (`strip_limited` rises); normal playing looks unchanged. Gentle
  mode on: glow only on strip and glasses, no beat pulse, sparkle or drum flashes, slow fades.

### Before flashing v1.7 onto the living-room base
- From v1.6 to v1.7: `.\tools\ota_push.ps1` (add `-Pin <PIN>` if the v1.6 base has one) works as before.
- After that, v1.7 refuses Wi-Fi updates until a PIN is set: set one from a phone on the hotspot or over USB
  (`set pin 1234`), then `.\tools\ota_push.ps1 -Pin 1234` for later updates.
- After flashing: `status` shows `"version":"1.7"`, no `bad_settings`, the glasses light, the strip streams.
