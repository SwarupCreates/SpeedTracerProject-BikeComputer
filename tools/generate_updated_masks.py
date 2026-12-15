from PIL import Image, ImageDraw

def generate_heart_mask():
    im = Image.open('tools/figma_hr_crop.png')
    # Crop exact heart bounds: (21, 44, 97, 113) -> 76x69
    crop = im.crop((21, 44, 97, 113))
    alpha = Image.new('L', crop.size, 0)
    for y in range(crop.size[1]):
        for x in range(crop.size[0]):
            g = crop.getpixel((x, y))[1]
            v = int(max(0, min(255, (g - 35) * 255.0 / (210 - 35))))
            alpha.putpixel((x, y), v)

    # Resize to 22x20 with Lanczos
    scaled = alpha.resize((22, 20), Image.Resampling.LANCZOS)
    canvas = Image.new('L', (24, 24), 0)
    canvas.paste(scaled, (1, 2))
    canvas.save('tools/heart_24_fixed.png')

    mask = [canvas.getpixel((x, y)) for y in range(24) for x in range(24)]
    return mask

def generate_power_mask():
    im = Image.new('L', (128, 128), 0)
    draw = ImageDraw.Draw(im)

    pts = [
        (76, 10),   # Top point
        (38, 64),   # Left jog
        (66, 64),   # Center inner jog
        (48, 118),  # Bottom sharp tip
        (100, 54),  # Right jog
        (72, 54),   # Center outer jog
    ]
    draw.polygon(pts, fill=255)

    scaled = im.resize((32, 32), Image.Resampling.LANCZOS)
    scaled.save('tools/power_32_fixed.png')

    mask = [scaled.getpixel((x, y)) for y in range(32) for x in range(32)]
    return mask

def format_mask(name, mask, w, h):
    size = w * h
    lines = [f"// {name}: {w}x{h} ({size} bytes)", f"static const uint8_t {name}[{size}] = {{"]
    for y in range(h):
        row = mask[y*w : (y+1)*w]
        row_str = "    " + ", ".join(f"{v:3d}" for v in row) + ","
        lines.append(row_str)
    lines.append("};")
    return "\n".join(lines)

def update_file(filepath, hr_code, pwr_code):
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read()

    import re
    # Replace heartRateIconMask
    hr_pattern = re.compile(r'//.*?heartRateIcon.*?static const uint8_t heartRateIconMask\[\d+\] = \{.*?\};', re.DOTALL)
    if not hr_pattern.search(content):
        # Fallback simpler regex
        hr_pattern = re.compile(r'static const uint8_t heartRateIconMask\[\d+\] = \{.*?\};', re.DOTALL)
    content = hr_pattern.sub(hr_code, content)

    # Replace powerIconMask
    pwr_pattern = re.compile(r'//.*?powerIcon.*?static const uint8_t powerIconMask\[\d+\] = \{.*?\};', re.DOTALL)
    if not pwr_pattern.search(content):
        pwr_pattern = re.compile(r'static const uint8_t powerIconMask\[\d+\] = \{.*?\};', re.DOTALL)
    content = pwr_pattern.sub(pwr_code, content)

    with open(filepath, 'w', encoding='utf-8') as f:
        f.write(content)
    print(f"Updated {filepath} with fixed masks.")

if __name__ == "__main__":
    hr_mask = generate_heart_mask()
    pwr_mask = generate_power_mask()

    hr_code = format_mask("heartRateIconMask", hr_mask, 24, 24)
    pwr_code = format_mask("powerIconMask", pwr_mask, 32, 32)

    for prefix in ["firmware/src", "schematikIO-Export/src"]:
        update_file(f"{prefix}/custom_icon_masks.h", hr_code, pwr_code)
    print("Done generating and updating masks!")
