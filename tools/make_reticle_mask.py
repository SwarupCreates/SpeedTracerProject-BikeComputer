from PIL import Image

snap = Image.open('tools/btn_snap_crop.png')
# Find the white reticle icon inside the blue circle
pts = []
for y in range(snap.height):
    for x in range(snap.width):
        p = snap.getpixel((x, y))[:3]
        if sum(p) > 600: # pure white
            pts.append((x, y))

if pts:
    xs = [p[0] for p in pts]
    ys = [p[1] for p in pts]
    print(f"Reticle bounds: X [{min(xs)}, {max(xs)}] Y [{min(ys)}, {max(ys)}] Size: {max(xs)-min(xs)+1}x{max(ys)-min(ys)+1}")
    icon = snap.crop((min(xs), min(ys), max(xs)+1, max(ys)+1))
    icon.save('tools/exact_reticle.png')
    
    # Target size: in 240x320, button radius is 15 (diam 30).
    # In 720x960, diameter was 92. Size was 62x62.
    # 62 / 3 = ~20x20.
    icon20 = icon.resize((20, 20), Image.Resampling.LANCZOS)
    icon20.save('tools/reticle_20x20.png')
    for y in range(20):
        row_str = ''
        for x in range(20):
            p = icon20.getpixel((x, y))[:3]
            row_str += '#' if sum(p) > 400 else '.'
        print(f"{y:2d}: {row_str}")
