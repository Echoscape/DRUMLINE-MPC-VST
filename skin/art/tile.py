#!/usr/bin/env python3
"""Draws browser_images/ (the Sounds mode tile and the Track Edit icon) from the mascot: python3 skin/art/tile.py"""
import math, os
from PIL import Image, ImageChops, ImageDraw
HERE = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(HERE, "..", "..", "browser_images")
logo = Image.open(os.path.join(HERE, "mascot.jpg")).convert("RGB")
PAPER = "#f1e8d6"
clean = ImageDraw.Draw(logo)          # the tile shows the drummer without the badge's frame
k = 572 / 428
for poly in ([(-2, -12), (112, -12), (88, 58), (62, 92), (-2, 132)], [(166, -12), (330, -12), (300, 40), (262, 46), (205, 32), (178, 26)], [(338, 84), (372, 80), (398, 100), (398, 128), (374, 112)], [(366, 184), (398, 176), (398, 428), (366, 428)]):
    clean.polygon([(92 + (x - 14) * k, 18 + (y - 6) * k) for x, y in poly], fill="#ffffff")
def rays(w, h, x, y):
    im = Image.new("RGB", (w, h), "#f1e8d6"); d = ImageDraw.Draw(im)
    for i in range(20):
        a, b = i * math.pi / 10, (i + .5) * math.pi / 10
        d.polygon([(x, y)] + [(x + 3000 * math.cos(t), y + 3000 * math.sin(t)) for t in (a, b)], fill="#ecd3a2")
    d.ellipse((x - 178, y - 178, x + 178, y + 178), fill=PAPER)
    return im
def put(im, box, x, y, h):
    p = logo.crop(box); p = p.resize((round(p.width * h / p.height), h), Image.LANCZOS)
    im.paste(ImageChops.darker(im.crop((x, y, x + p.width, y + h)), p), (x, y))
tile = rays(1080, 440, 210, 210)
put(tile, (92, 18, 598, 590), 14, 6, 428)
put(tile, (62, 598, 606, 716), 400, 170, 143)
tile.resize((270, 110), Image.LANCZOS).save(os.path.join(OUT, "soundsmode.png"))
icon = rays(512, 512, 256, 256); put(icon, (120, 8, 600, 480), -0 + 6, 20, 480)
mask = Image.new("L", (512, 512), 0); ImageDraw.Draw(mask).ellipse((4, 4, 508, 508), fill=255); icon.putalpha(mask)
d = ImageDraw.Draw(icon)          # the MPC's arrow, 8 times its size, with an ink edge
for grow, col in ((26, "#1d1a18"), (0, "#ffffff")):
    d.rounded_rectangle((152 - grow / 2, 236 - grow / 2, 328, 276 + grow / 2), radius=20, fill=col)
    d.line([(264, 172), (348, 256), (264, 340)], fill=col, width=44 + grow, joint="curve")
icon.resize((64, 64), Image.LANCZOS).save(os.path.join(OUT, "trackedit.png"))
