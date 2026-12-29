#!/usr/bin/env python3
"""Music Box v3.1.1 - the update screen's lettering: only the letters it uses, out of firmware/core/mb_font.h.
   tools/gen_update_art.py   (the update program has to stay small: see build.sh)"""
import re
from pathlib import Path
R = Path(__file__).resolve().parent.parent
src, scr = (R / "firmware/core/mb_font.h").read_text(), (R / "firmware/loader/ldr_screen.c").read_text()
nums = lambda name: [int(v) for v in re.findall(r"-?\d+", re.search(rf"\b{name}(?:\[\d*\])? = (\{{.*\}});", src).group(1))]
used = {"M": set("0123456789%"), "S": set()}
for f, s in re.findall(r'#define ([MS])_\w+ "([^"]*)"', scr):
    used[f] |= set(s)
out = ["/* Music Box v3.1.1 - made by tools/gen_update_art.py from DM Mono and Grenze Gotisch, SIL OFL 1.1 */", "#pragma once",
       "typedef struct { char c; uint8_t w, h, adv; int8_t x, y; uint16_t at; } art_t;"]
for f in "MS":
    g, p = nums("G_" + f), nums("P_" + f)
    rows, px = [], []
    for c in sorted(used[f]):
        at, w, h, adv, x, y = g[(ord(c) - 32) * 6:][:6]
        rows.append(f"{{{ord(c)},{w},{h},{adv},{x},{y},{len(px)}}}")
        px += p[at:at + (w * h + 1) // 2]
    out += [f"#define ART_{f}_N {len(rows)}u", f"static const art_t ART_{f}[] = {{{','.join(rows)}}};", f"static const uint8_t ART_{f}_PX[] = {{{','.join(map(str, px))}}};"]
out += [re.search(rf"#define LOGO_{d} \d+", src).group(0) for d in "WH"] + [re.search(r"static const uint8_t LOGO\[\].*", src).group(0)]
(R / "firmware/loader/ldr_art.h").write_text("\n".join(out) + "\n")
