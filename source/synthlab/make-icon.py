# Regenerates synthlab/SynthLab.ico and synthlab/synthlab-icon.png: the Synth Lab's own mark, drawn here
# from plain shapes (no SVG renderer needed). Run by hand when the mark changes; no build runs it.
#
#     python synthlab/make-icon.py
#
# The TrackWerk DX family: its dark tile, gold and amber (branding/trackwerk-icon.svg) and its underline,
# with a synth's wave and a knob in place of the TW letters, so the Lab never passes for the app.
import math
import os
from PIL import Image, ImageDraw

TILE, GOLD, AMBER = (0x16, 0x0e, 0x08, 255), (0xee, 0xcc, 0x88, 255), (0xff, 0xbb, 0x00, 255)
here = os.path.dirname(os.path.abspath(__file__))


def mark(size):
    s = 4 * size / 512.0   # drawn 4x, then scaled down: smooth edges
    im = Image.new('RGBA', (4 * size, 4 * size), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([0, 0, 4 * size - 1, 4 * size - 1], radius=96 * s, fill=TILE)
    # the wave: a sine cycle, then a square one: the oscillator symbol, drawn as round-ended strokes
    pts = []
    for i in range(80):   # sine, x 92..252
        u = i / 79.0
        pts.append((92 + 160 * u, 262 - 78 * math.sin(2 * math.pi * u)))
    pts += [(252, 262), (252, 184), (332, 184), (332, 340), (412, 340), (412, 262)]   # square, x 252..412
    w = 30 * s
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        d.line([(x0 * s, y0 * s), (x1 * s, y1 * s)], fill=AMBER, width=int(w))
    for x, y in pts:
        d.ellipse([x * s - w / 2, y * s - w / 2, x * s + w / 2, y * s + w / 2], fill=AMBER)
    # the knob, top right, its pointer at two o'clock
    cx, cy, r = 400 * s, 112 * s, 40 * s
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=GOLD)
    a = math.radians(-50)
    d.line([(cx, cy), (cx + 0.75 * r * math.cos(a), cy + 0.75 * r * math.sin(a))], fill=TILE, width=int(14 * s))
    d.line([(110 * s, 382 * s), (402 * s, 382 * s)], fill=AMBER, width=max(1, int(7 * s)))   # the family's underline
    return im.resize((size, size), Image.LANCZOS)


big = mark(256)
big.save(os.path.join(here, 'synthlab-icon.png'))
big.save(os.path.join(here, 'SynthLab.ico'), sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
print('wrote SynthLab.ico and synthlab-icon.png')
