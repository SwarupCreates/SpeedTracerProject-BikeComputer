from PIL import Image

for name in ["32e", "7c7"]:
    im = Image.open(f'tools/saved_{name}.png')
    w, h = im.size
    print(f"\nAnalyzing {name} ({w}x{h}):")
    # find dark phone rectangles
    # sample along center horizontal line
    mid_y = h // 2
    for y in [100, 200, 300, 400, 500, 600]:
        print(f"  y={y}: center pixel={im.getpixel((w//2, y))[:3]}")
    # save 4 quadrant crops
    im.crop((0, 0, w//2, h//2)).save(f"tools/{name}_q1.png")
    im.crop((w//2, 0, w, h//2)).save(f"tools/{name}_q2.png")
    im.crop((0, h//2, w//2, h)).save(f"tools/{name}_q3.png")
    im.crop((w//2, h//2, w, h)).save(f"tools/{name}_q4.png")
