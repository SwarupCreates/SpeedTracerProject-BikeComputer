import math
from PIL import Image, ImageDraw

def make_weather_mask(size):
    # Render at 4x for high quality supersampling
    scale = 4
    dim = size * scale
    im = Image.new("L", (dim, dim), 0)
    d = ImageDraw.Draw(im)

    # Sun at top-left
    sun_cx = int(dim * 0.38)
    sun_cy = int(dim * 0.35)
    sun_r = int(dim * 0.22)
    d.ellipse([sun_cx - sun_r, sun_cy - sun_r, sun_cx + sun_r, sun_cy + sun_r], fill=255)
    # Sun rays
    num_rays = 8
    for i in range(num_rays):
        a = i * (2 * math.pi / num_rays)
        r1 = sun_r + int(scale * 2)
        r2 = r1 + int(scale * 3)
        x1 = sun_cx + int(math.cos(a) * r1)
        y1 = sun_cy + int(math.sin(a) * r1)
        x2 = sun_cx + int(math.cos(a) * r2)
        y2 = sun_cy + int(math.sin(a) * r2)
        d.line([x1, y1, x2, y2], fill=255, width=int(scale * 1.5))

    # Cloud in foreground
    # Left puff
    c1_cx = int(dim * 0.35)
    c1_cy = int(dim * 0.65)
    c1_r = int(dim * 0.20)
    # Center/top puff
    c2_cx = int(dim * 0.55)
    c2_cy = int(dim * 0.52)
    c2_r = int(dim * 0.26)
    # Right puff
    c3_cx = int(dim * 0.75)
    c3_cy = int(dim * 0.67)
    c3_r = int(dim * 0.18)

    d.ellipse([c1_cx - c1_r, c1_cy - c1_r, c1_cx + c1_r, c1_cy + c1_r], fill=255)
    d.ellipse([c2_cx - c2_r, c2_cy - c2_r, c2_cx + c2_r, c2_cy + c2_r], fill=255)
    d.ellipse([c3_cx - c3_r, c3_cy - c3_r, c3_cx + c3_r, c3_cy + c3_r], fill=255)
    # Bottom flat connection
    d.rectangle([c1_cx, int(dim * 0.60), c3_cx, int(dim * 0.82)], fill=255)

    im_resized = im.resize((size, size), Image.Resampling.LANCZOS)
    return list(im_resized.getdata())

m16 = make_weather_mask(16)
m40 = make_weather_mask(40)

def format_c_array(name, data):
    s = f"static const uint8_t {name}[{len(data)}] = {{\n  "
    for i, v in enumerate(data):
        s += f"{v:>3},"
        if (i + 1) % 16 == 0:
            s += "\n  "
    s = s.rstrip(" \n,") + "\n};\n"
    return s

with open("tools/weather_masks.h", "w") as f:
    f.write(format_c_array("weatherIconMask", m16))
    f.write(format_c_array("weatherIconLargeMask", m40))

print("Generated tools/weather_masks.h")
