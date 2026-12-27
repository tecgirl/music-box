#!/usr/bin/env python3
"""Music Box v1.9.0 - builds web/dist/index.html: one file with the core as WebAssembly in it.
   Needs Zig: `pip install ziglang==0.17.0` or ZIG=/path/to/zig."""
import base64, os, re, subprocess, tempfile
from pathlib import Path
R = Path(__file__).resolve().parent.parent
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
scripts = f'<script type="application/octet-stream" id="wasm">{base64.b64encode(wasm).decode()}</script>\n<script>\n{{\n' + "\n".join(js) + "\n}\n</script>"
face = lambda n, w, f: f'@font-face{{font-family:"{n}";font-weight:{w};font-display:swap;src:url(data:font/woff2;base64,{base64.b64encode((R / "web/fonts" / f).read_bytes()).decode()}) format("woff2")}}'
fonts = "\n".join([face("DM Mono", 300, "dm-mono-latin-300-normal.woff2"), face("DM Mono", 400, "dm-mono-latin-400-normal.woff2"), face("DM Mono", 500, "dm-mono-latin-500-normal.woff2"), face("Grenze Gotisch", 600, "grenze-gotisch-latin-600-normal.woff2")])
html = src("index.html").replace("/*FONTS*/", fonts).replace("/*SCRIPTS*/", scripts)
(R / "web/dist").mkdir(exist_ok=True)
(R / "web/dist/index.html").write_text(html)
print(f"web/dist/index.html: {len(html) // 1024} KB, core {len(wasm) // 1024} KB")
