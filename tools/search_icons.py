import os
from PIL import Image

upload_dir = "C:/Users/srpcr/.gemini/antigravity/brain/5e04d812-d7ae-43f8-a536-a030fec05b08/.user_uploaded"

for fn in sorted(os.listdir(upload_dir)):
    if not (fn.endswith(".png") or fn.endswith(".jpg")): continue
    fp = os.path.join(upload_dir, fn)
    im = Image.open(fp)
    w, h = im.size
    # let's look for purple (settings #7C3AED) or amber (activity settings #D97706) or teal (my files #0D9488)
    has_purple = False
    has_amber = False
    has_teal = False
    for y in range(0, h, 20):
        for x in range(0, w, 20):
            p = im.getpixel((x, y))[:3]
            # purple: r ~ 124, g ~ 58, b ~ 237 (high b, medium r, low g)
            if p[2] > 180 and p[0] > 90 and p[1] < 100: has_purple = True
            # amber: r ~ 217, g ~ 119, b ~ 6 (high r, medium g, low b)
            if p[0] > 180 and p[1] > 80 and p[1] < 150 and p[2] < 40: has_amber = True
            # teal: r ~ 13, g ~ 148, b ~ 136 (low r, high g, high b)
            if p[0] < 50 and p[1] > 120 and p[2] > 100: has_teal = True
    if has_purple or has_amber or has_teal:
        print(f"Match found in {fn} ({w}x{h}): purple={has_purple}, amber={has_amber}, teal={has_teal}")
