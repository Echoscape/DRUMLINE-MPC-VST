#!/usr/bin/env python3
"""Splits the finished build into one zip per MPC generation, in dist/."""
import json, os, zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NAME = "ECHOSCAPE - VST - Drumline"
BUILD, OUT = os.path.join(ROOT, "build", NAME), os.path.join(ROOT, "dist")
GENERATIONS = {
    "Gen1": ("arm32", "file64", "MPC Live, Live II, One, One+, X, X SE, Key 61, Key 37 and Force (32-bit)"),
    "Gen2": ("arm64", "file32", "MPC Live III, MPC XL and later 64-bit MPCs"),
}
INSTALL = """ECHOSCAPE Drumline {version} - MPC standalone, {gen}
============================================================

For: {models}

Needs MPC OS 3.10.1 or later with External Plugin Support turned on:
  Preferences > Enhancements (Beta) > Enable Enhancements and External Plugin Support.

Install
  1. Unzip.
  2. Updating? Move your own WAVs out of "{name}/Content/Samples" first, then delete the old
     "{name}" folder.
  3. Copy the new folder "{name}" into a folder named "VST2 Plugins"
     at the top of your MPC's drive (internal drive, SD card or USB stick). Create it if needed. Put your WAVs back.
  4. Restart the MPC, then load Drumline as a plugin instrument.

Play
  LINE   Pick a loop. LOOP: Play on the MPC plays it. PADS: you play its strokes on pads A01 to A16.
  LOOPS  All 24 loops. New Beat makes a variation, Undo brings the original back.
  DRUMS  Pitch, tone, length and level for each drum. MIX: left/right and effects. YOUR WAVS: your own sounds.
  STEPS  Tap a step to paint the stroke shown at the left of its row. Tap the row's name for the next stroke.
  PADS   What every pad plays, and every corner of an MPCe pad. Corners need MPE on for the track.
         Wrong drums on the pads? Tap LEARN PAD 1, then hit pad A01.
  FX     Arpeggiator, ratchets, random velocity, drag and blur. SPACE: reverbs, gate and delay.

ECHOSCAPE - https://www.thumpermusic.us
"""

version = json.load(open(os.path.join(BUILD, "plugin.json")))["version"]
os.makedirs(OUT, exist_ok=True)
for gen, (arch, drop, models) in GENERATIONS.items():
    path = os.path.join(OUT, "ECHOSCAPE-Drumline-v%s-MPC-%s.zip" % (version, gen))
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
        for folder, _, files in os.walk(BUILD):
            for f in sorted(files):
                full = os.path.join(folder, f)
                rel = os.path.join(NAME, os.path.relpath(full, BUILD))
                if f.endswith(".so") and arch not in f:
                    continue
                if rel == os.path.join(NAME, "plugin.json"):
                    info = json.load(open(full))
                    info.pop(drop, None)
                    z.writestr(rel, json.dumps(info, indent=2))
                else:
                    z.write(full, rel)
        z.writestr("INSTALL.txt", INSTALL.format(version=version, gen=gen, models=models, name=NAME))
    print(path, "%.1f MB" % (os.path.getsize(path) / 1e6))
