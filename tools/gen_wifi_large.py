import io
import math
import os
import resvg_py
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))


def arc_path(cx, cy, r_out, r_in, a_deg):
    a1 = math.radians(-90 - a_deg)
    a2 = math.radians(-90 + a_deg)
    x1o, y1o = cx + r_out * math.cos(a1), cy + r_out * math.sin(a1)
    x2o, y2o = cx + r_out * math.cos(a2), cy + r_out * math.sin(a2)
    x2i, y2i = cx + r_in * math.cos(a2), cy + r_in * math.sin(a2)
    x1i, y1i = cx + r_in * math.cos(a1), cy + r_in * math.sin(a1)
    # Rounded end-caps on outer and inner Wi-Fi fan bands match the exact 16x16 silhouette
    r_cap = (r_out - r_in) / 2.0
    return (
        f"M {x1o:.2f} {y1o:.2f} "
        f"A {r_out} {r_out} 0 0 1 {x2o:.2f} {y2o:.2f} "
        f"A {r_cap:.2f} {r_cap:.2f} 0 0 1 {x2i:.2f} {y2i:.2f} "
        f"A {r_in} {r_in} 0 0 0 {x1i:.2f} {y1i:.2f} "
        f"A {r_cap:.2f} {r_cap:.2f} 0 0 1 {x1o:.2f} {y1o:.2f} Z"
    )


svg_conn = f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 32 32" width="32" height="32">
  <path fill="#000" d="{arc_path(16, 24.5, 19.2, 14.4, 44)}"/>
  <path fill="#000" d="{arc_path(16, 24.5, 11.4, 6.8, 44)}"/>
  <circle fill="#000" cx="16" cy="22.4" r="2.6"/>
</svg>'''

svg_disc = f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 32 32" width="32" height="32">
  <defs>
    <mask id="slash-cut">
      <rect width="32" height="32" fill="white"/>
      <line x1="2.8" y1="4.0" x2="28.2" y2="27.6" stroke="black" stroke-width="5.2" stroke-linecap="round"/>
    </mask>
  </defs>
  <g mask="url(#slash-cut)">
    <path fill="#000" d="{arc_path(16, 24.5, 19.2, 14.4, 44)}"/>
    <path fill="#000" d="{arc_path(16, 24.5, 11.4, 6.8, 44)}"/>
    <circle fill="#000" cx="16" cy="22.4" r="2.6"/>
  </g>
  <line x1="3.4" y1="4.5" x2="27.6" y2="27.0" stroke="#000" stroke-width="2.6" stroke-linecap="round"/>
</svg>'''

with open(os.path.join(ROOT, "icons", "wifiConnectedIcon.svg"), "w", encoding="utf-8") as f:
    f.write(svg_conn)
with open(os.path.join(ROOT, "icons", "wifiDisconnectedIcon.svg"), "w", encoding="utf-8") as f:
    f.write(svg_disc)

with open(os.path.join(ROOT, "firmware", "src", "custom_icon_masks.h"), "r", encoding="utf-8") as f:
    src = f.read()


def get_mask16(name):
    i = src.index(name + "[256] = {")
    return bytes(int(x) for x in src[i:src.index("};", i)].split("{")[1].split(","))


cmp = Image.new("RGB", (260, 120), (22, 26, 34))
for idx, (m16, svg_txt) in enumerate([
    (get_mask16("wifiConnectedIconMask"), svg_conn),
    (get_mask16("wifiDisconnectedIconMask"), svg_disc),
]):
    orig = Image.new("RGBA", (16, 16), (255, 255, 255, 255))
    orig.putalpha(Image.frombytes("L", (16, 16), m16))
    orig28 = orig.resize((28, 28), Image.Resampling.BILINEAR)

    hi = Image.open(io.BytesIO(resvg_py.svg_to_bytes(svg_string=svg_txt, width=256, height=256))).convert("RGBA")
    crop = hi.crop(hi.getbbox())
    cw, ch = crop.size
    sc = min(24 / cw, 24 / ch)
    rz = crop.resize((round(cw * sc), round(ch * sc)), Image.Resampling.LANCZOS)
    new28 = Image.new("RGBA", (28, 28), (0, 0, 0, 0))
    new28.paste(rz, ((28 - rz.width) // 2, (28 - rz.height) // 2))
    _, _, _, a = new28.split()
    new28_w = Image.merge("RGBA", (
        Image.new("L", (28, 28), 255),
        Image.new("L", (28, 28), 255),
        Image.new("L", (28, 28), 255),
        a,
    ))

    y = 6 + idx * 58
    cmp.paste(orig28.resize((56, 56), Image.Resampling.NEAREST), (12, y), orig28.resize((56, 56), Image.Resampling.NEAREST))
    cmp.paste(new28_w.resize((56, 56), Image.Resampling.NEAREST), (100, y), new28_w.resize((56, 56), Image.Resampling.NEAREST))
    cmp.paste(new28_w, (195, y + 14), new28_w)

cmp.save(os.path.join(ROOT, "tools", "wifi_compare.png"))
print("Saved tools/wifi_compare.png and icons/wifi*Icon.svg")
