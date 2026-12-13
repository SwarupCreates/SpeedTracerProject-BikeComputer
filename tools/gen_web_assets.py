import io
import os
import xml.etree.ElementTree as ET
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
BANNER_SRC = os.path.join(ROOT, "artwork", "banner.png")
MAT_DIR = os.path.join(ROOT, "icons", "material")
OUT_HDR = os.path.join(ROOT, "firmware", "src", "web_assets.h")

# 1. Banner JPEG
im = Image.open(BANNER_SRC).convert("RGB")
w, h = im.size
target_w = 880
target_h = round(h * (target_w / w))
im = im.resize((target_w, target_h), Image.Resampling.LANCZOS)
buf = io.BytesIO()
im.save(buf, format="JPEG", quality=86, optimize=True, progressive=True)
data = buf.getvalue()

# 2. Extract exact Material Symbols SVG path data
SVG_ICONS = [
    ("SVG_BIKE", "directions_bike"),
    ("SVG_RUN", "directions_run"),
    ("SVG_WALK", "directions_walk"),
    ("SVG_STEPS", "steps"),
    ("SVG_DOWNLOAD", "cloud_download"),
    ("SVG_ROUTE", "route"),
    ("SVG_BT", "bluetooth"),
    ("SVG_CLOCK", "schedule"),
    ("SVG_TUNE", "tune"),
    ("SVG_MAP", "map"),
    ("SVG_BACK", "arrow_back"),
    ("SVG_SAT", "satellite_alt"),
    ("SVG_PIN", "location_on"),
    ("SVG_BOLT", "bolt"),
    ("SVG_CHECK", "check"),
]

svg_consts = []
for cname, sym in SVG_ICONS:
    tree = ET.parse(os.path.join(MAT_DIR, f"{sym}.svg"))
    paths = [el.attrib["d"] for el in tree.getroot().iter() if el.tag.endswith("path") and "d" in el.attrib]
    d_joined = " ".join(paths)
    svg_tag = (
        f'<svg class="ico" viewBox="0 -960 960 960" fill="currentColor" aria-hidden="true">'
        f'<path d="{d_joined}"/></svg>'
    )
    svg_consts.append(f'static const char {cname}[] PROGMEM = R"SVG({svg_tag})SVG";')

COMMON_CSS = r"""
:root{--bg:#000;--card:#141a22;--bdr:#242e3b;--fg:#f2f6fa;--mut:#8b9bb0;--acc:#fc5200;--teal:#00d2d3;--grn:#2ec850;--blu:#2f81f7}
*{box-sizing:border-box}
body{margin:0;padding:14px 14px 36px;font:15px/1.45 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--fg)}
.wrap{max-width:480px;margin:0 auto}
.banner-card{border-radius:24px;overflow:hidden;border:1px solid var(--bdr);background:#0c0907;margin-bottom:14px;box-shadow:0 8px 28px rgba(0,0,0,.45)}
.banner-card img{display:block;width:100%;height:auto}
.top-bar{display:flex;align-items:center;justify-content:space-between;gap:10px;margin:4px 0 12px}
.top-title{font-size:20px;font-weight:700;letter-spacing:-.2px;margin:0;display:flex;align-items:center;gap:8px}
.pill-row{display:flex;gap:8px;flex-wrap:wrap;margin-bottom:12px}
.stat-grid{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;margin-bottom:12px}
.stat{background:var(--card);border:1px solid var(--bdr);border-radius:20px;padding:11px 10px;text-align:center}
.stat .k{font-size:11px;color:var(--mut);text-transform:uppercase;letter-spacing:.5px}
.stat .v{font-size:18px;font-weight:700;margin-top:2px}
.card{background:var(--card);border:1px solid var(--bdr);border-radius:26px;padding:16px;margin-bottom:12px}
.card-h{display:flex;align-items:center;gap:10px;margin:0 0 10px;font-size:16px;font-weight:700}
.act-head{display:flex;align-items:center;gap:12px;margin-bottom:12px}
.badge{width:40px;height:40px;border-radius:50%;display:flex;align-items:center;justify-content:center;flex-shrink:0;color:#fff}
.bg-walk{background:#12381c;color:#39e266;border:1px solid #2ec85055}
.bg-run{background:#3a1807;color:#ff7828;border:1px solid #ff6b1a55}
.bg-ride{background:#092f34;color:#22e5e6;border:1px solid #00d2d355}
.bg-route{background:#12243b;color:#58a6ff;border:1px solid #2f81f755}
.act-title{font-size:16px;font-weight:700;line-height:1.25;word-break:break-word}
.act-meta{display:flex;flex-wrap:wrap;gap:10px;color:var(--mut);font-size:13px;margin-top:4px}
.act-meta span{display:inline-flex;align-items:center;gap:4px}
.ico{width:18px;height:18px;display:inline-block;vertical-align:middle;flex-shrink:0}
.badge .ico{width:22px;height:22px}
.btn{display:inline-flex;align-items:center;justify-content:center;gap:7px;padding:11px 16px;border-radius:999px;border:1px solid transparent;font:600 14px/1 inherit;text-decoration:none;cursor:pointer;transition:opacity .15s}
.btn:active{opacity:.8}
.btn-full{width:100%}
.btn-orange{background:var(--acc);color:#fff}
.btn-blue{background:#1c5fd4;color:#fff}
.btn-ghost{background:#1d2530;color:#d6e1ec;border-color:var(--bdr)}
.actions{display:flex;gap:8px;flex-wrap:wrap}
.actions .btn{flex:1;min-width:110px}
input,textarea{width:100%;padding:12px 14px;border-radius:16px;border:1px solid var(--bdr);background:#0c1117;color:var(--fg);font:14px inherit;margin:6px 0 10px}
pre{background:#0b1016;border:1px solid var(--bdr);border-radius:18px;padding:12px;font-size:12px;color:#9bb0c7;overflow:auto;max-height:220px}
.mut{color:var(--mut);font-size:13px;margin:4px 0 10px}
""".strip()

lines = [
    "#pragma once",
    "#include <Arduino.h>",
    f"// Optimized SpeedTracer banner ({target_w}x{target_h} JPEG, {len(data)} bytes)",
    f"static const size_t WEB_BANNER_JPG_LEN = {len(data)};",
    f"static const uint8_t WEB_BANNER_JPG[{len(data)}] PROGMEM = {{",
]
for i in range(0, len(data), 16):
    chunk = data[i:i + 16]
    lines.append("  " + ",".join(f"0x{b:02X}" for b in chunk) + ("," if i + 16 < len(data) else ""))
lines.append("};")
lines.append("")
lines.extend(svg_consts)
lines.append("")
lines.append(f'static const char WEB_COMMON_CSS[] PROGMEM = R"CSS({COMMON_CSS})CSS";')

with open(OUT_HDR, "w", encoding="utf-8", newline="\n") as f:
    f.write("\n".join(lines) + "\n")

print(f"Generated {OUT_HDR}: banner={len(data)}B, {len(svg_consts)} SVGs")
