#!/usr/bin/env python3
"""build_skins.py - builds Drumline's MPC touch screen into ../skins/.

  F1 LINE   the loop, the Loop / Pads switch, the kit and the line itself
  F2 LOOPS  all 24 loops
  F3 DRUMS  pitch, tone, length and level for each drum; its place and effects; your own WAVs
  F4 STEPS  the step sequencer
  F5 PADS   what every pad and every corner plays
  F6 FX     arpeggiator, ratchets, random velocity, drag, blur, reverbs and delay

The pictures are drawn by art/pages.js (node skin/art/render.js) into images/, with their places in layout.json.

Usage (after a native build, so build/params.json exists):
    python3 skin/build_skins.py
"""
import json
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)
INK, SOFT, GOLD, WHITE = "ff1d1a18", "ff5b5147", "ffe0a13c", "fffffaf0"
DRUMS = ["Snare", "Tenor", "Bass", "Cymbal"]

# ---------------------------------------------------------------- order-preserving JSON
# The MPC's skin parser reads keys in order and relies on duplicate "version" keys, so the
# files are handled as lists of (key, value) pairs, never as dicts.

class Obj(list):
    pass


def load_pairs(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f, object_pairs_hook=lambda pairs: Obj(pairs))


def dump_pairs(value, indent=0):
    pad = "  " * indent
    if isinstance(value, Obj):
        if not value:
            return "{}"
        items = ["%s  %s: %s" % (pad, json.dumps(k), dump_pairs(v, indent + 1)) for k, v in value]
        return "{\n" + ",\n".join(items) + "\n" + pad + "}"
    if isinstance(value, list):
        if not value:
            return "[]"
        items = ["%s  %s" % (pad, dump_pairs(v, indent + 1)) for v in value]
        return "[\n" + ",\n".join(items) + "\n" + pad + "]"
    return json.dumps(value)


def get(obj, key):
    for k, v in obj:
        if k == key:
            return v
    raise KeyError(key)


def setk(obj, key, value):
    for i, (k, v) in enumerate(obj):
        if k == key:
            obj[i] = (k, value)
            return
    obj.append((key, value))


def O(*pairs):
    return Obj(list(pairs))

# ---------------------------------------------------------------- component helpers

def bounds(x, y, w, h, focus="No", when=None, hide=False):
    pairs = [("version", 2 if when else 1), ("acceptsHWFocus", focus), ("showWhenDataModelInvalid", "Hide" if hide else "Show"),
             ("whenVisible", "Always"), ("boundsType", "Absolute"), ("bounds", "%d %d %d %d" % (x, y, w, h))]
    if when:
        pairs.append(("additionalInvalidatingHandles", list(when)))
    return Obj(pairs)


def entry(name, kind, data, b, handle=None):
    remap = [O(("key", "Data"), ("value", handle))] if handle else []
    return O(("version", 2), ("componentData", O(("version", 1), ("name", name), ("type", kind), ("data", data))),
             ("handle remapping", O(("version", 1), ("map", remap))), ("bounds", b))


def text_style(height, colour, just, style="Bold"):
    return O(("version", 1), ("font", O(("version", 1), ("name", "Titillium Web"), ("style", style), ("height", float(height)))),
             ("colour", colour), ("justification", just), ("case", "Original"))


def background(colour="0"):
    side = lambda: O(("version", 1), ("colour", colour), ("image", ""))
    return O(("version", 1), ("focussed", side()), ("unfocussed", side()))


def component(children, actions=(), colour="0", ignore=False):
    return O(("version", 2), ("actions", list(actions)), ("backgroundData", background(colour)), ("ignoreMousePresses", ignore),
             ("disableCoarseDataWheel", False), ("componentsData", children))


def action(on, handler, extra=""):
    return O(("version", 1), ("onAction", on), ("handler", handler), ("handleName", "Data"), ("additionalData", extra))


def overlay(kind, *extra):
    lost = O(("version", 1), ("onAction", "Focus Lost"), ("handler", "Focus Lost"), ("handleName", "Focus Lost"), ("additionalData", ""))
    first = 2 if kind == "KnobOverlay" else 1
    data = O(("version", first), ("version", 1), ("actions", [lost]), *extra, ("handleName", "Data"))
    return component([entry("overlay", kind, data, bounds(0, 0, 1280, 800))], colour="ff1d1a18", ignore=True)


def touch(overlay_name):
    """Touching a control brings its Q-Links up; a double tap opens the big editor or the list."""
    return [action("Mouse Down", "Q-Link"), action("Double Click", "Show Overlay", overlay_name), action("Enter Pressed", "Show Overlay", overlay_name)]


def focus_ring(w, h):
    e = entry("focus", "Focus", O(("version", 1), ("backgroundColour", "18d43d2c"), ("outlineColour", "ffd43d2c"), ("backgroundInset", 4.0),
                                  ("outlineThickness", 2.0)), bounds(0, 0, w, h))
    setk(get(e, "bounds"), "whenVisible", "WhenFocussed")
    return e


def fader(pic, drag):
    w, h = pic["w"], pic["h"]
    knob = O(("version", 3), ("knobType", "FilmStrip"), ("filmStrip", pic["file"] + ".png"), ("numFrames", pic["frames"]), ("invert", False),
             ("dragOrientation", drag), ("handleName", "Data"))
    return component([focus_ring(w, h), entry("fader", "Knob", knob, bounds(0, 0, w, h))], touch("knob overlay"))


def value_box(w, h, height, colour, overlay_name):
    """A value on its own: drag it, or double-tap it."""
    knob = O(("version", 4), ("knobType", "ValueSlider"), ("textStyle", text_style(height, colour, "horizontallyCentred verticallyCentred")),
             ("dragOrientation", "Vertical"), ("handleName", "Data"))
    return component([focus_ring(w, h), entry("value", "Knob", knob, bounds(0, 0, w, h))], touch(overlay_name))


class Pages:
    def __init__(self, params, layout):
        self.index = {p["name"]: p["index"] for p in params}
        self.pics = {p["name"]: p for p in layout}
        self.defs = [("knob overlay", overlay("KnobOverlay", ("overlayType", "Knob With Header"), ("scaleType", "Linear"),
                                              ("polarityType", "Unipolar"), ("showMinusSign", True))),
                     ("menu overlay", overlay("MenuOverlay", ("withNumbers", False)))]
        self.items = []
        self.used = set()          # parameters with buttons or conditions

    def p(self, name):
        return "Parameter %d" % self.index[name]

    def when(self, step, count, name):
        self.used.add(self.p(name))
        return "IndexedEnabling/%d/%d/%s" % (step, count, self.p(name))

    def picture(self, name, when=None):
        q = self.pics[name]
        self.items.append(entry(name, "Image", O(("version", 2), ("imageType", "Regular"), ("colour", "0"), ("image", q["file"] + ".png")),
                                bounds(q["x"], q["y"], q["w"], q["h"], when=when)))

    def follow(self, name, param, when=None):
        """A picture strip that shows the frame of a parameter's step."""
        q = self.pics[name]
        self.items.append(entry(name, "Image", O(("version", 2), ("imageType", "FilmStrip"), ("colour", "0"), ("image", q["file"] + ".png"),
                                                 ("numFrames", q["frames"]), ("handleName", self.p(param))), bounds(q["x"], q["y"], q["w"], q["h"], when=when)))

    def pick(self, name, param, step, count, when=None):
        """One choice of several."""
        self.used.add(self.p(param))
        q = self.pics[name + "_off"]
        self.items.append(entry(name, "Button", O(("version", 2), ("onImage", self.pics[name + "_on"]["file"] + ".png"), ("offImage", q["file"] + ".png"), ("buttonId", step),
                                                  ("numButtonsInGroup", count), ("handleName", self.p(param)), ("gestureBehaviour", "Instant")),
                                bounds(q["x"], q["y"], q["w"], q["h"], when=when)))

    def press(self, name, param, when=None, at=None):
        """A button that acts once per tap. at: the picture of another place to use it on."""
        self.used.add(self.p(param))
        q = dict(self.pics[name + "_off"], **({k: self.pics[at][k] for k in "xy"} if at else {}))
        self.items.append(entry(name, "Button", O(("version", 2), ("onImage", self.pics[name + "_on"]["file"] + ".png"), ("offImage", q["file"] + ".png"), ("buttonId", 1),
                                                  ("numButtonsInGroup", 2), ("handleName", "ResetOnGestureEnd/" + self.p(param)), ("gestureBehaviour", "Hold")),
                                bounds(q["x"], q["y"], q["w"], q["h"], when=when)))

    def slide(self, name, param, drag="Horizontal", when=None):
        q = self.pics[name]
        if q["file"] not in [k for k, _ in self.defs]:
            self.defs.append((q["file"], fader(q, drag)))
        self.items.append(entry(name, q["file"], O(("version", 1), ("handleName", "Data")), bounds(q["x"], q["y"], q["w"], q["h"], "Yes", when=when), self.p(param)))

    def value(self, param, x, y, w, h, height, colour, just="horizontallyCentred verticallyCentred", style="Bold", when=None):
        self.items.append(entry(param, "Label", O(("version", 1), ("textStyle", text_style(height, colour, just, style)), ("type", "Value"),
                                                  ("handleName", self.p(param))), bounds(x, y, w, h, when=when, hide=True)))

    def box(self, name, param, x, y, w, h, height, colour, overlay_name, when=None):
        self.defs.append((name, value_box(w, h, height, colour, overlay_name)))
        self.items.append(entry(name, name, O(("version", 1), ("handleName", "Data")), bounds(x, y, w, h, "Yes", when=when), self.p(param)))

    def tab(self, number, name):
        root = component(self.items, colour="fff1e8d6")
        self.items = []
        return O(("version", 1), ("tabName", name), ("fnKeyIndex", number), ("fnKeySubIndex", 0), ("componentDefinition", root), ("qlinkBoundsData", []))


def tabs(g):
    right = "right verticallyCentred"

    def slider(name, param, when=None):
        """A slider picture with its value at the top right, above the track."""
        q = g.pics["sl_" + name]
        g.slide("sl_" + name, param, when=when)
        g.value(param, q["x"] + q["w"] - 150, q["y"] - 39, 140, 38, 44, SOFT, right, when=when)

    def switch(name, param, steps, order=None, when=None):
        for i in order or range(steps):
            g.pick(name + str(i), param, i, steps, when)

    def listen(p):
        g.press(p + "listen", "Listen", [g.when(0, 2, "Listening")])
        g.press(p + "listening", "Listen", [g.when(1, 2, "Listening")])

    # LINE
    g.picture("bg_line")
    g.press("prev", "Loop Back")
    g.press("next", "Loop Next")
    g.value("Loop", 584, 20, 534, 66, 72, GOLD)
    g.value("Loop Info", 584, 80, 534, 42, 38, WHITE, style="SemiBold")
    switch("mode", "Play Mode", 2)
    listen("")
    switch("kit", "Kit", 5)
    for name, param in [("volume", "Volume"), ("players", "Line Size"), ("intensity", "Intensity"), ("distance", "Distance")]:
        slider(name, param)
    yield g.tab(0, "LINE")
    # LOOPS
    g.picture("bg_loops")
    switch("loop", "Loop", 24)
    switch("lmode", "Play Mode", 2)
    listen("l")
    g.press("lnew", "New Beat")
    g.press("lreset", "Reset Loop")
    yield g.tab(1, "LOOPS")
    # DRUMS
    for i in range(3):
        g.picture("bg_drums%d" % i, [g.when(i, 3, "Drum Page")])
    switch("dpage", "Drum Page", 3)
    for page, names in enumerate([[("pitch", "Pitch"), ("tone", "Tone"), ("decay", "Decay"), ("level", "Level")],
                                  [("pan", "Pan"), ("reverb", "Reverb"), ("delay", "Delay")], [("mix", "WAV Mix"), ("wavpitch", "WAV Pitch")]]):
        for name, param in names:
            for i, drum in enumerate(DRUMS):
                slider("%s%d" % (name, i), drum + " " + param, [g.when(page, 3, "Drum Page")])
    for i, drum in enumerate(DRUMS):
        g.box("wav box %d" % i, drum + " WAV", 12 + i * 316 + 20, 232, 268, 70, 40, INK, "knob overlay", [g.when(2, 3, "Drum Page")])
    yield g.tab(2, "DRUMS")
    # STEPS
    g.picture("bg_steps")
    g.follow("playhead", "Playhead")
    for lane in range(4):
        g.follow("brush%d" % lane, DRUMS[lane] + " Brush")
        g.press("brushtap%d" % lane, DRUMS[lane] + " Brush Next")
    for lane in range(5):
        for s in range(16):
            cell = "cell%d_%d" % (lane, s)
            g.follow(cell, "Cell %d.%d" % (lane + 1, s + 1))
            g.press("tap%d" % lane, "Tap %d.%d" % (lane + 1, s + 1), at=cell)
    switch("page", "Step Page", 2)
    g.press("snew", "New Beat")
    g.press("sreset", "Reset Loop")
    g.press("sclear", "Clear Steps")
    listen("s")
    g.box("steps box", "Steps", 580, 516, 142, 84, 62, INK, "knob overlay")
    g.box("rate box", "Step Rate", 744, 516, 168, 84, 54, INK, "menu overlay")
    g.slide("sl_swing", "Swing")
    g.value("Swing", 940, 514, 306, 40, 44, SOFT)
    yield g.tab(3, "STEPS")
    # PADS
    g.picture("bg_pads")
    for i in range(16):
        g.follow("pad%d" % i, "Pad %d Light" % (i + 1))
        q = g.pics["pad%d" % i]
        g.value("Pad %d" % (i + 1), q["x"] + 4, q["y"] + 40, 136, 56, 39, INK)
        g.items.append(entry("selected", "Image", O(("version", 2), ("imageType", "Regular"), ("colour", "0"), ("image", g.pics["padsel_on"]["file"] + ".png")),
                             bounds(q["x"], q["y"], q["w"], q["h"], when=[g.when(i, 16, "Pad")])))
        g.press("padtap", "Pad %d Tap" % (i + 1), at="pad%d" % i)
    g.value("Pad", 859, 20, 200, 50, 56, INK)
    for i, (x, y) in enumerate([(819, 226), (664, 72), (974, 72), (664, 382), (974, 382)]):
        g.box("stroke box %d" % i, ["Pad Middle", "Pad Top Left", "Pad Top Right", "Pad Low Left", "Pad Low Right"][i], x + 4, y + 4, 272, 68, 52, INK, "menu overlay")
        g.picture("spot%d" % ((i + 4) % 5), [g.when(i + 1, 6, "Corner")])
    switch("corner", "Pad Corners", 2)
    g.box("first pad box", "First Pad", 490, 546, 164, 68, 46, INK, "knob overlay")
    g.press("learn", "Learn First Pad", [g.when(0, 2, "Learning")])
    g.press("learning", "Learn First Pad", [g.when(1, 2, "Learning")])
    g.press("padreset", "Reset Pads")
    yield g.tab(4, "PADS")
    # FX
    rolls, space = [g.when(0, 2, "FX Page")], [g.when(1, 2, "FX Page")]
    g.picture("bg_fx0", rolls)
    g.picture("bg_fx1", space)
    switch("fpage", "FX Page", 2)
    switch("arp", "Arp", 8, when=rolls)
    switch("arprate", "Arp Rate", 6, when=rolls)
    switch("roll", "Roll Speed", 4, when=rolls)
    switch("hits", "Ratchet Hits", 4, when=rolls)
    for name, param in [("ratchet", "Ratchet"), ("randvel", "Random Velocity"), ("flam", "Flam Width"), ("drag", "Drag"), ("blur", "Blur")]:
        slider(name, param, rolls)
    switch("rev", "Reverb Type", 6, when=space)
    switch("deltime", "Delay Time", 8, when=space)
    switch("ping", "Ping Pong", 2, when=space)
    for name, param in [("revsize", "Reverb Size"), ("revmix", "Reverb Mix"), ("revtone", "Reverb Tone"), ("revgate", "Gate Time"), ("slap", "Slapback"), ("blur2", "Blur"),
                        ("delmix", "Delay Mix"), ("delfb", "Delay Feedback"), ("deltone", "Delay Tone")]:
        slider(name, param, space)
    yield g.tab(5, "FX")


# The Q-Links, top row of knobs first. On an MPC with four knobs the top row comes up first.
QLINKS = [["Loop", "Volume", "Intensity", "Distance", "Kit", "Line Size", "Punch", "Snare Wires", "Reverb Mix", "Delay Mix", "Drag", "Blur", "Ratchet", "Random Velocity", "Humanize", "Swing"],
          ["Loop", "Play Mode", "Swing", "Volume", "Kit", "Line Size", "Intensity", "Distance"],
          [d + " " + n for n in ("Pitch", "Tone", "Decay", "Level") for d in DRUMS],
          ["Swing", "Steps", "Step Rate", "Ratchet", "Snare Brush", "Tenor Brush", "Bass Brush", "Cymbal Brush", "Humanize", "Random Velocity"],
          ["Pad", "Pad Middle", "First Pad", "Pad Corners", "Pad Top Left", "Pad Top Right", "Pad Low Left", "Pad Low Right"],
          ["Reverb Type", "Reverb Size", "Reverb Mix", "Gate Time", "Delay Time", "Delay Feedback", "Delay Mix", "Slapback", "Arp", "Arp Rate", "Ratchet", "Random Velocity", "Drag", "Blur", "Flam Width", "Roll Speed"]]
KNOB_ORDER = [13, 14, 15, 16, 9, 10, 11, 12, 5, 6, 7, 8, 1, 2, 3, 4]


def knobs(index, names):
    at = dict(zip(KNOB_ORDER, names))
    return O(*[("Q-Link %d" % n, index[at[n]] if at.get(n) else -1) for n in range(1, 17)])


def main():
    params_path = os.path.join(PROJECT, "build", "params.json")
    if not os.path.exists(params_path):
        sys.exit("build/params.json not found: run  python tools/build.py <project> --target native  first")
    params = json.load(open(params_path))["params"]
    layout = json.load(open(os.path.join(HERE, "layout.json")))
    g = Pages(params, layout)
    pages = list(tabs(g))
    # A button group, and a picture that comes and goes with a value, only work when the value's steps are written out here.
    steps = {p["name"]: p["choices"] for p in params if p.get("choices") and p["name"].startswith("MPE") is False}
    steps["Pad"] = ["A%02d" % (i + 1) for i in range(16)]
    steps["Corner"] = [str(i) for i in range(6)]
    for p in params:
        if g.p(p["name"]) in g.used and p["name"] not in steps:
            steps[p["name"]] = ["Off", "On"]
    info = lambda: O(("version", 1), ("type", "CompleteDescription"))
    tui = O(("pageData", O(("version", 1),
                           ("componentDefinitions", O(("version", 2), ("importFiles", []),
                                                      ("localComponentDefinitions", [O(("key", k), ("value", v)) for k, v in g.defs]))),
                           ("replacementStrings", [O(("key", g.p(n)), ("value", steps[n])) for n in sorted(steps, key=g.index.get)]),
                           ("info", info()), ("tabs", pages))))
    ql = O(("version", 4), ("info", info()),
           ("Screen Mode Q-Links", O(("version", 4), ("map", [O(("Tab", i + 1), ("SubTab", 1), ("Bank Direction", "RowTopDown"),
                                                               ("Q-Links", knobs(g.index, n))) for i, n in enumerate(QLINKS)]))),
           ("Program Mode Q-Links", knobs(g.index, QLINKS[0])))
    dest = os.path.join(PROJECT, "skins")
    shutil.rmtree(dest, ignore_errors=True)
    shutil.copytree(os.path.join(HERE, "images"), dest)
    open(os.path.join(dest, "TUI.json"), "w").write(dump_pairs(tui) + "\n")
    open(os.path.join(dest, "Q-Links.json"), "w").write(dump_pairs(ql) + "\n")
    print("skins written to", dest)


if __name__ == "__main__":
    main()
