# Flash limiter (v1.7, issue #15)

## Why
The glasses sit a few centimetres from the wearer's eyes and fill most of their view. Music can ask for
large, fast, bright changes: a flash on every drum hit, the beat pulse, the "flash" effect on every note,
a big chord landing. Large-area changes faster than about three flashes a second can trigger seizures in
people with photosensitive epilepsy. Saturated red is the worst case.

The common guidelines (WCAG 2.x "three flashes", ITU-R BT.1702, Ofcom/Harding) agree on:
- a **flash** is a pair of opposing changes in brightness (bright then dark, or dark then bright);
- **no more than 3 flashes in any 1 second** over a large part of the view;
- **saturated red** flashes are treated more strictly.

## What the base can and can't do
The **strip**: the base draws every pixel itself (`ledBuf`), so it can measure brightness and limit it
directly.

The **glasses**: they draw from the frame the base sends (keys, colours, effect, drum hits, beat), using their
own firmware. The base never sees their pixels. So the base limits the **triggers it sends**. Each
trigger that would make a large change of the whole view is a "big transition". Each one is a whole flash
(the view lights, then fades), so big transitions must be at least `GAP_MS` apart. A trigger that would break that is **demoted** (made smaller or softer), not dropped,
so the music still shows:

| Trigger | Counts as a big transition when | Demoted to |
|---|---|---|
| Drum hit (glasses flash on hits) | always | the hit's velocity cut to 1/4 |
| Beat pulse | `beat_level` > 0 | that beat sent with `beat_level` 1/4 |
| Effect "flash" (whole view on each note) | each new note-on | effect "glow" until 1 s passes with no breach |
| Chord: 4 or more keys start in one frame | always | not demoted (that's the player), but counted, so drums and beat are held back |
| Background change (a look or knob) | its brightness changes by more than 10 % | not demoted, counted |

`GAP_MS` = **333 ms** (3 flashes per second). When the colour that flashes (the accent colour, which kick,
beat and flash use) is **saturated red**, judged after gamma (red at least 80 % of the displayed light),
`GAP_MS` = **500 ms**. The default accent `#FF5000` (orange) counts: after gamma 93 % of its light is red, so
the default look is held to 2 flashes a second; amber `#FFA000` and lighter are not. Triggers in the same frame are one flash. A demoted drum hit or beat stays demoted in
every later frame (repeats and keepalives), so a lost packet can't bring the full flash back.

The limiter sits between building the frame and sending it, on the radio task, so nothing bypasses it:
not the page, MIDI Learn knobs, Program Change or the demo. It never touches what the player plays: notes
still light, so latency is unchanged.

## Gentle mode
`gentle` (default off) is for audiences and wearers who want less motion: no flash effect (it becomes glow),
no beat pulse, no mod-wheel sparkle, no drum flashes, and fades of at least 0.6 s. It goes on top of the
limiter.

## The strip
`strip_limit` (default on) measures the strip's mean brightness each frame (after gamma). If it would rise or
fall by more than 10 % of full within `GAP_MS` of the last big change (same `GAP_MS` as above), the frame is blended toward the
previous one, so the change is spread out instead of snapping. Small parts of the strip (a few keys) are not
limited, only changes of the whole strip's level.

## Settings
| Key | Default | |
|---|---|---|
| `flash_limit` | on | glasses limiter (above). Turning it off needs the PIN. The page says what it does. |
| `strip_limit` | on | strip limiter |
| `gentle` | off | gentle mode |

## Limits of this design (bench checks needed)
- The glasses limiter works from the triggers, not from measured light. How bright a demoted drum hit or beat
  really is depends on the glasses firmware. **Check with a photodiode or a phone's slow-motion camera at the
  eye position** before using glasses near an audience (see PLAN.md bench checklist).
- A glasses-side cap (brightness, current, its own flash limit) would be the stronger guard. It needs a
  glasses firmware update and is not part of this change.
- The 10 % / 333 ms / red-80 % numbers come from the guidelines above, not from measurements on this
  hardware.
