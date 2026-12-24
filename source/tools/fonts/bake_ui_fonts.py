#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Bakes native/ui/font_dx.h: the theme fonts as 4-bit letters (same records as font_ui.h).

    python tools/fonts/bake_ui_fonts.py <dir> native/ui/font_dx.h    # run from source/

<dir> holds <folder>/f.ttf from github.com/google/fonts/tree/main/ofl/<folder>; variable fonts give
their default (Regular) instance. fontgen_ui.cpp (CoreText) still makes Liberation's 12 and 18;
this adds its 24, 27 and 36 from the TTF in app/src/main/assets/fonts. Needs Pillow and fontTools.
"""
import io, re, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
from fontTools.ttLib import TTFont

SOURCE = Path(__file__).resolve().parents[2]
CPS = list(range(32, 127)) + list(range(160, 256)) + [0x2026]
FACES = [  # C identifier, name, folder, glyph swaps that keep look-alikes apart
    ("Atkinson", "ATKINSON HYPERLEGIBLE", "atkinsonhyperlegible", {}),
    ("Inter", "INTER", "inter", {"I": "I.1", "l": "l.ss02", "0": "zero.slash"}),   # its ss02
    ("Plex", "IBM PLEX MONO", "ibmplexmono", {}),
    ("JetBrains", "JETBRAINS MONO", "jetbrainsmono", {}),
    ("B612", "B612 MONO", "b612mono", {}),
]
BOX = {12: 14, 18: 21, 24: 28, 27: 32, 36: 42}
BIG = {24: (12, 2.0), 27: (18, 1.5), 36: (18, 2.0)}   # exact multiples, so widths scale with the size


class Face:
    def __init__(self, path, swaps):
        tt = TTFont(path)
        for table in tt["cmap"].tables:
            for ch, glyph in swaps.items():
                if ord(ch) in table.cmap:
                    table.cmap[ord(ch)] = glyph
        buf = io.BytesIO()
        tt.save(buf)
        self.bytes = buf.getvalue()
        self.cmap, self.hmtx, self.upm = tt.getBestCmap(), tt["hmtx"], tt["head"].unitsPerEm

    def raster(self, cp, font):
        """(ink image, left, top relative to the baseline)"""
        box = font.getbbox(chr(cp), anchor="ls")
        w, h = box[2] - box[0], box[3] - box[1]
        if w <= 0 or h <= 0:
            return None
        im = Image.new("L", (w, h))
        ImageDraw.Draw(im).text((-box[0], -box[1]), chr(cp), 255, font=font, anchor="ls")
        im = im.point(lambda a: 0 if a < 8 else a)
        ink = im.getbbox()
        return ink and (im.crop(ink), box[0] + ink[0], box[1] + ink[1])

    def rasters(self, em):
        font = ImageFont.truetype(io.BytesIO(self.bytes), em, layout_engine=ImageFont.Layout.BASIC)
        return [self.raster(cp if cp in self.cmap else 32, font) for cp in CPS]

    def fit(self, height):
        em = float(height)
        while True:
            r = [g for g in self.rasters(em)[:95] if g]   # ASCII: tall accents may be cut
            if max(g[2] + g[0].height for g in r) - min(g[2] for g in r) <= height:
                return em
            em -= 0.05

    def bake(self, size, em):
        height, glyphs = BOX[size], self.rasters(em)
        top = min(g[2] for g in glyphs[:95] if g)
        bottom = max(g[2] + g[0].height for g in glyphs[:95] if g)
        assert bottom - top <= height + 2, (size, bottom - top)
        # A doubled em can round one row over the box: it comes off the top. paste() clips.
        ypad = (height - (bottom - top)) // 2 if bottom - top <= height else height - (bottom - top)
        records, pixels = [], []
        for cp, g in zip(CPS, glyphs):
            advance = max(1, round(self.hmtx[self.cmap.get(cp, self.cmap[32])][0] * em / self.upm))
            width, left = (g[0].width, max(0, g[1])) if g else (0, 0)
            records.append((len(pixels), width, left, max(advance, left + width)))
            cell = Image.new("L", (width or 1, height))
            if g:
                cell.paste(g[0], (0, g[2] - top + ypad))
                pixels += [round((a / 255) ** 0.82 * 15) for a in cell.tobytes()]  # fontgen_ui's gamma
        return records, pixels


def liberation_ems():
    """The em that reproduces the advances of the CoreText-made 12 and 18 in font_ui.h."""
    text = (SOURCE / "native/ui/font_ui.h").read_text()
    face = Face(SOURCE / "app/src/main/assets/fonts/LiberationSans-Regular.ttf", {})
    ems = {}
    for size in (12, 18):
        body = re.search(r"uiFont%dGlyphs\[192\]=\{(.*?)\};" % size, text, re.S).group(1)
        want = sum(int(m) for m in re.findall(r"\{\d+,\d+,\d+,(\d+)\}", body))
        units = sum(face.hmtx[face.cmap.get(cp, face.cmap[32])][0] for cp in CPS)
        ems[size] = want * face.upm / units
    return face, ems


def emit(out, name, records, pixels):
    out.append("inline constexpr UiFontGlyph %sGlyphs[192]={" % name)
    out += ["{%d,%d,%d,%d}," % r for r in records]
    packed = [a | (b << 4) for a, b in zip(pixels[::2], pixels[1::2] + [0])]
    out.append("};\ninline constexpr uint8_t %sBits[%d]={" % (name, len(packed)))
    out += ["".join("%d," % v for v in packed[i:i + 48]) for i in range(0, len(packed), 48)]
    out.append("};")
    return len(packed) + len(records) * 8


def main():
    src, dest = Path(sys.argv[1]), Path(sys.argv[2])
    out, table, total = [], [], 0
    lib, ems = liberation_ems()
    jobs = [("Liberation", "LIBERATION SANS", lib, ems, sorted(BIG))]
    for ident, name, folder, swaps in FACES:
        face = Face(src / folder / "f.ttf", swaps)
        jobs.append((ident, name, face, {s: face.fit(BOX[s]) for s in (12, 18)}, sorted(BOX)))
    for ident, name, face, em, sizes in jobs:
        rows, kb = [], 0
        if ident == "Liberation":   # 12 and 18 stay the 8-bit atlases of font_ui.h
            rows += ["{%d,uiFont%dHeight,uiFont%dGlyphs,uiFont%dPixels,8}" % (s, s, s, s) for s in (12, 18)]
        for size in sizes:
            e = em[size] if size in em else em[BIG[size][0]] * BIG[size][1]
            records, pixels = face.bake(size, e)
            kb += emit(out, "dx%s%d" % (ident, size), records, pixels)
            rows.append("{%d,%d,dx%s%dGlyphs,dx%s%dBits,4}" % (size, BOX[size], ident, size, ident, size))
            print("%s %d: em %.2f" % (name, size, e))
        table.append('    {"%s",{%s}},' % (name, ",".join(rows)))
        total += kb
        print("%s: %.0f KB" % (name, kb / 1024))
    print("total added: %.0f KB" % (total / 1024))
    head = """// Theme fonts, all SIL OFL-1.1 (docs/licenses/THIRD-PARTY-NOTICES.md). Generated by
// tools/fonts/bake_ui_fonts.py: do not edit. Letters of Latin-1 plus the ellipsis, 4 bits a pixel.
#pragma once
#include "font_ui.h"
namespace pt::ui::detail {"""
    tail = """struct DxFontSize {
    int size, height;
    const UiFontGlyph* glyphs;
    const uint8_t* pixels;
    int bits;   // 8 (font_ui.h) or 4
    // Coverage 0..255 of pixel `i`, counted from the atlas start (glyph.offset + y * glyph.width + x).
    uint8_t alpha(uint32_t i) const {
        return bits == 8 ? pixels[i] : static_cast<uint8_t>(((pixels[i >> 1] >> ((i & 1) * 4)) & 15) * 17);
    }
};
struct DxFont { const char* name; DxFontSize sizes[5]; };   // 12, 18, 24, 27, 36
inline constexpr int kDxFontCount=%d;
inline constexpr DxFont kDxFonts[kDxFontCount]={
%s
};
} // namespace pt::ui::detail""" % (len(table), "\n".join(table))
    dest.write_text("\n".join([head] + out + [tail]) + "\n", newline="\n")


main()
