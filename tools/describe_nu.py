from PIL import Image

for name in ["nu_q1", "nu_q2", "nu_q3", "nu_q4"]:
    im = Image.open(f"tools/{name}.png")
    w, h = im.size
    print(f"\n{name} ({w}x{h}):")
    # find prominent colors
    colors = {}
    for y in range(0, h, 10):
        for x in range(0, w, 10):
            p = im.getpixel((x, y))[:3]
            if sum(p) > 60:
                key = (p[0]//32*32, p[1]//32*32, p[2]//32*32)
                colors[key] = colors.get(key, 0) + 1
    for c, cnt in sorted(colors.items(), key=lambda x: x[1], reverse=True)[:5]:
        print(f"  Color ~{c}: {cnt}")
