from PIL import Image, ImageDraw

def get_heart_mask():
    im = Image.open('tools/figma_hr_crop.png')
    crop = im.crop((21, 44, 97, 113)) # 76x69
    alpha = Image.new('L', crop.size, 0)
    for y in range(crop.size[1]):
        for x in range(crop.size[0]):
            g = crop.getpixel((x, y))[1]
            v = int(max(0, min(255, (g - 35) * 255.0 / (210 - 35))))
            alpha.putpixel((x, y), v)

    scaled = alpha.resize((22, 20), Image.Resampling.LANCZOS)
    canvas = Image.new('L', (24, 24), 0)
    canvas.paste(scaled, (1, 2))
    return [canvas.getpixel((x, y)) for y in range(24) for x in range(24)]

def get_power_mask():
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
    return [scaled.getpixel((x, y)) for y in range(32) for x in range(32)]

def format_body(mask, w, h):
    lines = []
    for y in range(h):
        row = mask[y*w : (y+1)*w]
        lines.append("    " + ", ".join(f"{v:3d}" for v in row) + ",")
    return "\n" + "\n".join(lines) + "\n"

def update_masks(filepath):
    with open(filepath, 'r', encoding='utf-8') as f:
        c = f.read()

    hr_mask = get_heart_mask()
    pwr_mask = get_power_mask()

    hr_body = format_body(hr_mask, 24, 24)
    pwr_body = format_body(pwr_mask, 32, 32)

    import re
    # Replace heartRateIconMask array body
    hr_re = re.compile(r'(static const uint8_t heartRateIconMask\[576\]\s*=\s*\{).*?(\};)', re.DOTALL)
    if not hr_re.search(c):
        print("ERROR: heartRateIconMask not found in", filepath)
        return
    c = hr_re.sub(r'\g<1>' + hr_body + r'\g<2>', c)

    # Replace powerIconMask array body
    pwr_re = re.compile(r'(static const uint8_t powerIconMask\[1024\]\s*=\s*\{).*?(\};)', re.DOTALL)
    if not pwr_re.search(c):
        print("ERROR: powerIconMask not found in", filepath)
        return
    c = pwr_re.sub(r'\g<1>' + pwr_body + r'\g<2>', c)

    with open(filepath, 'w', encoding='utf-8') as f:
        f.write(c)
    print("Successfully updated masks in", filepath)

if __name__ == "__main__":
    update_masks("firmware/src/custom_icon_masks.h")
    update_masks("schematikIO-Export/src/custom_icon_masks.h")
