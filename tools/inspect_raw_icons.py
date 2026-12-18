from PIL import Image

for fn in ['icon_needle_raw.png', 'icon_reticle_raw.png', 'icon_search_raw.png', 'icon_pin_raw.png', 'icon_bksp_arrow_raw.png']:
    im = Image.open('tools/' + fn)
    print(f'=== {fn} ({im.size}) ===')
    # Let's inspect center and bounding box of active pixels
    pts = []
    for y in range(im.height):
        for x in range(im.width):
            p = im.getpixel((x, y))[:3]
            # active if not background
            if fn == 'icon_needle_raw.png' and (p[0] > 180 and p[1] < 100):
                pts.append((x, y))
            elif fn == 'icon_reticle_raw.png' and sum(p) > 500:
                pts.append((x, y))
            elif fn == 'icon_search_raw.png' and sum(p) > 350:
                pts.append((x, y))
            elif fn == 'icon_pin_raw.png' and (p[0] > 180 and p[1] < 100):
                pts.append((x, y))
            elif fn == 'icon_bksp_arrow_raw.png' and sum(p) > 500:
                pts.append((x, y))
    if pts:
        xs = [p[0] for p in pts]
        ys = [p[1] for p in pts]
        print(f'  Active: X [{min(xs)}, {max(xs)}] Y [{min(ys)}, {max(ys)}] Size: {max(xs)-min(xs)+1}x{max(ys)-min(ys)+1}')
