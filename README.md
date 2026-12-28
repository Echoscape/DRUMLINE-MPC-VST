# ECHOSCAPE — Drumline

A marching drumline in a box for the Akai MPC standalone (MPC OS), by ECHOSCAPE.

![The LINE page](docs/line.png)

## What it does

- **24 loops** in four styles: Corps, Show, Street and Club. Each one sets its own kit, feel and effects.
- **LOOP or PADS.** With LOOP on, pressing Play on the MPC plays the loop. With PADS on, Play stays silent and pads A01 to A16 hold that loop's strokes, so you can play it by hand and record it into a sequence.
- **Drums**: snare, four tuned tenors, four tuned basses and cymbals, in five kits. Pitch, tone, length, level, left/right and effect sends for each. Or blend in your own WAVs.
- **Step sequencer**: 32 steps, four rows, 23 strokes (flams, drags, buzzes, rimshots and more) and up to four ratchet hits per step.
- **Rolls**: an arpeggiator for held pads, ratchets, random velocity, drag, flam width and roll speed. Hold a Buzz or Roll pad and press harder to swell.
- **Space**: room, plate, stadium, gated, reverse and tunnel reverbs, a synced delay, slapback and blur.
- **Pad corners** on MPCs with MPCe pads: a different stroke in each corner of every pad. MPE has to be on for the track.

## Status

2.0.0 is a rebuild from scratch, tested in simulation only. Which corner sends which values is a best guess until it has been tried on an MPC with MPCe pads.
It replaces 1.0.0, whose source is lost and whose touch screen did not show on an MPC Live III. The cause was never proven.
Projects made with 1.0.0 open with 2.0.0's own starting sound.

## Downloads

- [`Drumline-1.0.0-MPC-Gen1-arm32.zip`](releases/Drumline-1.0.0-MPC-Gen1-arm32.zip) — 1.2M
- [`Drumline-1.0.0-MPC-Gen2-arm64.zip`](releases/Drumline-1.0.0-MPC-Gen2-arm64.zip) — 1.2M

| Zip | For |
|---|---|
| Gen1 | MPC Live / Live II / One / X / Force (32-bit OS) |
| Gen2 | MPC Live III / One gen2 / XL / Key 37 gen2 (64-bit OS) |

## Build

Needs the [MPC Plugin SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk) 1.2, Node with Playwright, and Python with Pillow.

```
python3 <sdk>/tools/build.py . --target native --no-ui     # writes build/params.json
node skin/art/render.js && python3 skin/build_skins.py     # draws the touch screen
python3 <sdk>/tools/build.py . --no-ui                     # builds both MPC generations and checks them
python3 tools/make_zips.py                                 # dist/
g++ -O2 -std=c++17 -I<sdk>/framework -Isrc tests/plugin_test.cpp -o plugin_test -lpthread && ./plugin_test
```

`src/DrumEngine.h` is the sound, `src/Loops.h` the loops, `src/Drumline.cpp` the instrument. `skin/art/pages.js` draws every picture.

More from ECHOSCAPE: https://thumper1.bandcamp.com · https://ko-fi.com/jamiestarrmusic
