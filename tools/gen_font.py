#!/usr/bin/env python3
"""Music Box v3.1.0 - the screen's fonts: DM Mono (SIL OFL 1.1) as 4-bit coverage.
   tools/gen_font.py web/fonts      (needs pillow, fonttools, brotli)"""
import sys
from pathlib import Path
import io
from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont
src = Path(sys.argv[1])
def ttf(p):
    f = TTFont(p); f.flavor = None; b = io.BytesIO(); f.save(b); b.seek(0); return b
out = ["/* Music Box v3.1.0 - made by tools/gen_font.py from DM Mono and Grenze Gotisch, SIL OFL 1.1 */", "#pragma once",
       "typedef struct { uint16_t at; uint8_t w, h, adv; int8_t x, y; } glyph_t;",
       "typedef struct { const glyph_t *g; const uint8_t *px; uint8_t line; } font_t;"]
for name, file, size in (("S", 400, 11), ("M", 400, 14), ("L", 300, 26)):
    f = ImageFont.truetype(ttf(src / f"dm-mono-latin-{file}-normal.woff2"), size)
    asc, desc = f.getmetrics()
    g, px = [], []
    for c in range(32, 127):
        im = Image.new("L", (size * 2, asc + desc + 4)); ImageDraw.Draw(im).text((4, 0), chr(c), 255, f)
        box = im.getbbox() or (4, 0, 4, 0)
        a = [v >> 4 for v in im.crop(box).tobytes()]
        if len(a) & 1: a.append(0)
        g.append(f"{{{len(px)},{box[2]-box[0]},{box[3]-box[1]},{round(f.getlength(chr(c)))},{box[0]-4},{box[1]}}}")
        px += [a[i] << 4 | a[i + 1] for i in range(0, len(a), 2)]
    out += [f"static const glyph_t G_{name}[95] = {{{','.join(g)}}};", f"static const uint8_t P_{name}[] = {{{','.join(map(str, px))}}};",
            f"static const font_t F_{name} = {{G_{name}, P_{name}, {asc + desc}}};"]
f = ImageFont.truetype(ttf(src / "grenze-gotisch-latin-600-normal.woff2"), 46)      # the name inlaid in the lid
im = Image.new("L", (300, 90)); ImageDraw.Draw(im).text((10, 10), "Music Box", 255, f); im = im.crop(im.getbbox())
a = [v >> 4 for v in im.tobytes()]
if len(a) & 1: a.append(0)
out += [f"#define LOGO_W {im.width}", f"#define LOGO_H {im.height}", f"static const uint8_t LOGO[] = {{{','.join(str(a[i] << 4 | a[i + 1]) for i in range(0, len(a), 2))}}};"]
Path(__file__).resolve().parent.parent.joinpath("firmware/core/mb_font.h").write_text("\n".join(out) + "\n")
