#!/usr/bin/env python3
"""Music Box v2.1.0 - builds web/dist/index.html: one file with the core as WebAssembly in it.
   --firmware musicbox.fwsc puts the FM-1 package in the page too, so that it installs with one button.
   Needs Zig: `pip install ziglang==0.17.0` or ZIG=/path/to/zig."""
import argparse, base64, os, re, subprocess, tempfile
from pathlib import Path
R = Path(__file__).resolve().parent.parent
ap = argparse.ArgumentParser()
ap.add_argument("--firmware", type=Path, help="the FM-1 package to carry")
ap.add_argument("--out", type=Path, default=R / "web/dist/index.html")
a = ap.parse_args()
firmware = a.firmware.read_bytes() if a.firmware else b""
def zig():
    if os.environ.get("ZIG"): return os.environ["ZIG"]
    try:
        import ziglang; return str(Path(ziglang.__file__).parent / "zig")
    except ImportError: return "zig"
with tempfile.TemporaryDirectory() as d:
    out = Path(d) / "core.wasm"
    subprocess.run([zig(), "cc", "-target", "wasm32-freestanding", "-O2", "-std=c99", "-fno-builtin", "-nostdlib", "-I", str(R / "web/libc"), "-Wl,--no-entry",
                    "-Wl,--export-dynamic", "-Wl,--strip-all", "-o", str(out), str(R / "web/glue.c"), str(R / "web/libc/mem.c"), *map(str, sorted((R / "firmware/core").glob("*.c")))], check=True)
    wasm = out.read_bytes()
names, body = [], ""
for f in ("fm1ports.js", "fm1pkg.js", "fm1ota.js"):        # fm1-base's installer protocol, MPL-2.0, as it is but for the module lines
    t = (R / "web/vendor" / f).read_text()
    names += re.findall(r"^export (?:async )?(?:const|function|class|let) (\w+)", t, re.M)
    t = re.sub(r"^import [^;]*;\s*$", "", t, flags=re.M)
    body += re.sub(r"^export ", "", t, flags=re.M)
fm1 = "const FM1 = (() => {\n" + body + "\nreturn { " + ", ".join(dict.fromkeys(names + ["IS_STOCK"])) + " };\n})();"
src = lambda f: (R / "web/src" / f).read_text()
js = [fm1, "const PRESETS = " + (R / "web/presets.json").read_text() + ";", src("engine.js"), src("song.js"), src("app.js")]
assert not any("</script" in j for j in js)
carried = f'<script type="application/octet-stream" id="firmware">{base64.b64encode(firmware).decode()}</script>\n' if firmware else ""
scripts = carried + f'<script type="application/octet-stream" id="wasm">{base64.b64encode(wasm).decode()}</script>\n<script>\n{{\n' + "\n".join(js) + "\n}\n</script>"
face = lambda n, w, f: f'@font-face{{font-family:"{n}";font-weight:{w};font-display:swap;src:url(data:font/woff2;base64,{base64.b64encode((R / "web/fonts" / f).read_bytes()).decode()}) format("woff2")}}'
fonts = "\n".join([face("DM Mono", 300, "dm-mono-latin-300-normal.woff2"), face("DM Mono", 400, "dm-mono-latin-400-normal.woff2"), face("DM Mono", 500, "dm-mono-latin-500-normal.woff2"), face("Grenze Gotisch", 600, "grenze-gotisch-latin-600-normal.woff2")])
version = re.search(r'#define MB_VERSION "([^"]+)"', (R / "firmware/core/mb.h").read_text())[1]      # one number for the page and the firmware
html = src("index.html").replace("/*VERSION*/", version).replace("/*FONTS*/", fonts).replace("/*SCRIPTS*/", scripts)
a.out.parent.mkdir(exist_ok=True)
a.out.write_text(html)
for f in sorted((R / "firmware/web/words").glob("*.json")):      # the screen reader's words, beside the page: an FM-1 gives the link to its own, so none is ever removed
    (a.out.parent / "words").mkdir(exist_ok=True)
    (a.out.parent / "words" / f.name).write_bytes(f.read_bytes())
print(f"{a.out.name}: v{version}, {len(html) // 1024} KB, core {len(wasm) // 1024} KB, " + (f"with the firmware, {len(firmware) // 1024} KB" if firmware else "no firmware in it"))
