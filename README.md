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

## Downloads

- [`Drumline-2.0.0-MPC-Gen1-arm32.zip`](releases/Drumline-2.0.0-MPC-Gen1-arm32.zip) — 5.9M
- [`Drumline-2.0.0-MPC-Gen2-arm64.zip`](releases/Drumline-2.0.0-MPC-Gen2-arm64.zip) — 6.0M

Older: 1.0.0 for [Gen1](releases/Drumline-1.0.0-MPC-Gen1-arm32.zip) and [Gen2](releases/Drumline-1.0.0-MPC-Gen2-arm64.zip).

| Zip | For |
|---|---|
| Gen1 | MPC Live / Live II / One / X / Force (32-bit OS) |
| Gen2 | MPC Live III / One gen2 / XL / Key 37 gen2 (64-bit OS) |

## Coming from 1.0.0

2.0.0 is a rebuild from scratch, so it sounds different, and projects made with 1.0.0 open with 2.0.0's own starting sound. Move your own WAVs out of the old folder before you delete it.

Tried on an MPC Live III. The 32-bit (Gen1) build is tested in simulation only.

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
