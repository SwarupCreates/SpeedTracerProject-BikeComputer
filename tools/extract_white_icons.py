from PIL import Image

for name in ["maps", "compass", "activities", "routes"]:
    im = Image.open(f"tools/hi_res_{name}.png")
    w, h = im.size
    # find bounding box of white icon
    min_x, max_x, min_y, max_y = w, 0, h, 0
    for y in range(h):
        for x in range(w):
            p = im.getpixel((x, y))[:3]
            if p[0] > 180 and p[1] > 180 and p[2] > 180:
                min_x = min(min_x, x); max_x = max(max_x, x)
                min_y = min(min_y, y); max_y = max(max_y, y)
    
    pad = 4
    x0 = max(0, min_x - pad)
    y0 = max(0, min_y - pad)
    x1 = min(w, max_x + pad)
    y1 = min(h, max_y + pad)
    icon_crop = im.crop((x0, y0, x1, y1))
    icon_crop.save(f"tools/extracted_icon_{name}.png")
    print(f"Icon {name}: size={x1-x0}x{y1-y0}")
