#!/usr/bin/env python3
"""Turns the showroom's synth drawings (SVG, M m L C c Z only) into native/ui/synth_icons_data.cpp.

    python make_synth_icons.py <folder of NNN-name.svg> <out .cpp> [extra .txt files, hand-drawn: see hand_icons.txt]

NNN is the synth's model number. The first path of each SVG is the background and is dropped. Every
other path is flattened to polygons, the picture is fitted to a 256 grid (longest side 255), and all of it
goes into one byte blob, so the table needs no parsing and compiles fast on every compiler:
  blob[kIconAt[id]] = w, h, pathCount, then per path: r, g, b, contourCount, then per contour:
  pointCount (2 bytes, little endian), x, y per point.
"""
import math, re, sys, os, glob

NUM = re.compile(r'-?\d*\.?\d+(?:e-?\d+)?')

def parse_path(d):
    """-> list of contours, each a list of (x, y)."""
    toks = re.findall(r'[A-Za-z]|-?\d*\.?\d+(?:e-?\d+)?', d)
    out, i, cmd, x, y, mx, my = [], 0, '', 0.0, 0.0, 0.0, 0.0
    def num():
        nonlocal i
        v = float(toks[i]); i += 1; return v
    while i < len(toks):
        if toks[i].isalpha():
            cmd = toks[i]; i += 1
            if cmd in 'Zz':
                x, y = mx, my
            continue
        if cmd in 'Mm':
            a, b = num(), num()
            if cmd == 'm': a += x; b += y
            x = mx = a; y = my = b; out.append([(x, y)]); cmd = 'L'
        elif cmd == 'L':
            x, y = num(), num(); out[-1].append((x, y))
        elif cmd in 'Cc':
            k = [num() for _ in range(6)]
            if cmd == 'c': k = [k[j] + (y if j % 2 else x) for j in range(6)]
            out[-1].append(('C', x, y, *k)); x, y = k[4], k[5]
        else:
            raise SystemExit('command %s' % cmd)
    return out

def flatten(contour, scale):
    pts = []
    for p in contour:
        if len(p) == 2:
            pts.append(p); continue
        _, x0, y0, x1, y1, x2, y2, x3, y3 = p
        L = math.hypot(x3 - x0, y3 - y0) * scale
        # distance of the control points from the chord decides how many pieces
        dx, dy = x3 - x0, y3 - y0; n = math.hypot(dx, dy) or 1e-9
        dev = max(abs((x1 - x0) * dy - (y1 - y0) * dx), abs((x2 - x0) * dy - (y2 - y0) * dx)) / n * scale
        if dev < 0.3: steps = 1
        else: steps = max(2, min(6, int(math.ceil(math.sqrt(dev * 4)))))
        for s in range(1, steps + 1):
            h = s / steps; w = 1 - h
            pts.append((w**3 * x0 + 3 * w * w * h * x1 + 3 * w * h * h * x2 + h**3 * x3,
                        w**3 * y0 + 3 * w * w * h * y1 + 3 * w * h * h * y2 + h**3 * y3))
    return pts

def load_svg(path):
    t = open(path, encoding='utf-8').read()
    paths = []
    for m in re.finditer(r'<path\b([^>]*)>', t):
        a = m.group(1)
        f = re.search(r'fill="#([0-9A-Fa-f]{6})"', a); d = re.search(r' d="([^"]*)"', a)
        if f and d: paths.append((int(f.group(1), 16), parse_path(d.group(1))))
    return paths[1:]

def load_hand(path):
    """hand_icons.txt: 'icon <id> <name>' then 'path RRGGBB' then 'M x y L x y ... Z' lines on a 0..100 grid. -> {id: paths}"""
    res, cur = {}, None
    for line in open(path, encoding='utf-8'):
        line = line.split('#')[0].strip()
        if not line: continue
        w = line.split()
        if w[0] == 'icon': cur = res.setdefault(int(w[1]), [])
        elif w[0] == 'path': cur.append([int(w[1], 16), []])
        else:
            for c in re.findall(r'[MLZ][^MLZ]*', line):
                v = [float(q) for q in c[1:].split()]
                if c[0] == 'M': cur[-1][1].append([(v[0], v[1])])
                elif c[0] == 'L': cur[-1][1][-1].append((v[0], v[1]))
    return res

def encode(paths):
    dark = lambda c: max(c >> 16 & 255, c >> 8 & 255, c & 255) < 56   # drawn in the panel's ground: not part of the box
    pts = lambda cs: [q for k in cs for q in (flatten(k, 1.0))]
    allp = [q for c, cs in paths if not dark(c) for q in pts(cs)]
    x0 = min(p[0] for p in allp); y0 = min(p[1] for p in allp); x1 = max(p[0] for p in allp); y1 = max(p[1] for p in allp)
    z = 255.0 / max(x1 - x0, y1 - y0, 1e-6)
    clamp = lambda v: max(0, min(255, int(round(v))))
    out = bytearray([clamp((x1 - x0) * z), clamp((y1 - y0) * z), len(paths)])
    for c, cs in paths:
        cont = []
        for k in cs:
            f = flatten(k, z)
            q = [(clamp((a - x0) * z), clamp((b - y0) * z)) for a, b in f]
            r = [q[0]]
            for p in q[1:]:
                if p != r[-1]: r.append(p)
            if len(r) > 1 and r[0] == r[-1]: r.pop()
            if len(r) >= 3: cont.append(r)
        out += bytes([c >> 16 & 255, c >> 8 & 255, c & 255, len(cont)])
        for r in cont:
            out += bytes([len(r) & 255, len(r) >> 8])
            for a, b in r: out += bytes([a, b])
    return bytes(out)

def main():
    src, dst = sys.argv[1], sys.argv[2]
    blobs = {}
    for f in sorted(glob.glob(os.path.join(src, '*.svg'))):
        blobs[int(os.path.basename(f)[:3])] = encode(load_svg(f))
    for h in sys.argv[3:]:
        for i, ps in load_hand(h).items():
            blobs[i] = encode([(c, [k for k in cs]) for c, cs in ps])
    blob, at = bytearray(), [0xFFFFFFFF] * 256
    for i in sorted(blobs):
        at[i] = len(blob); blob += blobs[i]
    with open(dst, 'w', newline='\n') as o:
        o.write('// Made by tools/icons/make_synth_icons.py; do not edit. Layout: see the tool.\n#include "ui/synth_icons.h"\n\nnamespace pt::ui {\n\n')
        o.write('const unsigned kSynthIconAt[256] = {\n' + ',\n'.join(','.join(('%uu' % v if v != 0xFFFFFFFF else '0xFFFFFFFFu') for v in at[r:r + 16]) for r in range(0, 256, 16)) + '};\n\n')
        o.write('const unsigned char kSynthIconBlob[%d] = {\n' % len(blob))
        for r in range(0, len(blob), 40): o.write(','.join(str(v) for v in blob[r:r + 40]) + ',\n')
        o.write('};\nconst unsigned kSynthIconBlobSize = %d;\n\n}  // namespace pt::ui\n' % len(blob))
    print('%d icons, %d bytes' % (len(blobs), len(blob)))

main()
