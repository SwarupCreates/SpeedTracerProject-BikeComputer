from PIL import Image

sun = Image.open('tools/weather_sun.png').convert('RGBA')
cloud = Image.open('tools/weather_cloud.png').convert('RGBA')
full = Image.open('tools/weather_full.png').convert('RGBA')

# 40x40
sun40 = sun.resize((40, 40), Image.Resampling.LANCZOS)
cloud40 = cloud.resize((40, 40), Image.Resampling.LANCZOS)
full40 = full.resize((40, 40), Image.Resampling.LANCZOS)

# 16x16
sun16 = sun.resize((16, 16), Image.Resampling.LANCZOS)
cloud16 = cloud.resize((16, 16), Image.Resampling.LANCZOS)
full16 = full.resize((16, 16), Image.Resampling.LANCZOS)

def get_alpha_bytes(img):
    alphas = []
    w, h = img.size
    for y in range(h):
        for x in range(w):
            r, g, b, a = img.getpixel((x, y))
            alphas.append(a)
    return alphas

def format_c_array(name, arr, w, h):
    lines = [f"// {name} ({w}x{h}, {len(arr)} bytes)", f"static const uint8_t {name}[{len(arr)}] = {{"]
    for i in range(0, len(arr), 16):
        chunk = arr[i:i+16]
        lines.append("  " + ", ".join(f"{b:3d}" for b in chunk) + ("," if i + 16 < len(arr) else ""))
    lines.append("};")
    return "\n".join(lines)

sun40_bytes = get_alpha_bytes(sun40)
cloud40_bytes = get_alpha_bytes(cloud40)
full40_bytes = get_alpha_bytes(full40)

sun16_bytes = get_alpha_bytes(sun16)
cloud16_bytes = get_alpha_bytes(cloud16)
full16_bytes = get_alpha_bytes(full16)

with open('tools/weather_masks_new.h', 'w') as f:
    f.write("#pragma once\n#include <stdint.h>\n\n")
    f.write(format_c_array("weatherSunMask40", sun40_bytes, 40, 40) + "\n\n")
    f.write(format_c_array("weatherCloudMask40", cloud40_bytes, 40, 40) + "\n\n")
    f.write(format_c_array("weatherIconLargeMask", full40_bytes, 40, 40) + "\n\n")
    f.write(format_c_array("weatherSunMask16", sun16_bytes, 16, 16) + "\n\n")
    f.write(format_c_array("weatherCloudMask16", cloud16_bytes, 16, 16) + "\n\n")
    f.write(format_c_array("weatherIconMask", full16_bytes, 16, 16) + "\n")

print("Generated tools/weather_masks_new.h successfully!")
