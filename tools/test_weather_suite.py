import math
from PIL import Image, ImageDraw

w, h = 480, 160
img = Image.new("RGB", (w, h), (24, 25, 28))
d = ImageDraw.Draw(img)

def draw_icon(d, cx, cy, sz, code, card_bg=(32, 35, 40)):
    # Colors
    c_sun = (255, 215, 0)
    c_cloud = (200, 210, 225)
    c_dark_cloud = (100, 110, 125)
    c_rain = (0, 180, 255)
    c_lightning = (255, 230, 0)
    c_snow = (255, 255, 255)
    c_mist = (150, 175, 195)

    if code == 0: # Clear Sun
        r = sz * 0.30
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=c_sun)
        for a in range(0, 360, 45):
            rad = math.radians(a)
            d.line([cx + math.cos(rad)*(r+2), cy + math.sin(rad)*(r+2),
                    cx + math.cos(rad)*(r+sz*0.16), cy + math.sin(rad)*(r+sz*0.16)], fill=c_sun, width=2)
    elif code in [1, 2]: # Partly Cloudy
        sr = sz * 0.22
        scx, scy = cx - sz * 0.22, cy - sz * 0.20
        d.ellipse([scx - sr, scy - sr, scx + sr, scy + sr], fill=c_sun)
        for a in [225, 270, 315, 0]:
            rad = math.radians(a)
            d.line([scx + math.cos(rad)*(sr+1), scy + math.sin(rad)*(sr+1),
                    scx + math.cos(rad)*(sr+sz*0.12), scy + math.sin(rad)*(sr+sz*0.12)], fill=c_sun, width=2)
        # Cloud
        d.ellipse([cx - sz*0.28, cy - sz*0.06, cx - sz*0.02, cy + sz*0.20], fill=c_cloud)
        d.ellipse([cx - sz*0.12, cy - sz*0.20, cx + sz*0.18, cy + sz*0.12], fill=(230, 238, 248))
        d.ellipse([cx + sz*0.06, cy - sz*0.08, cx + sz*0.30, cy + sz*0.18], fill=c_cloud)
        d.rectangle([cx - sz*0.20, cy + sz*0.04, cx + sz*0.20, cy + sz*0.18], fill=c_cloud)
    elif code == 3: # Overcast
        d.ellipse([cx - sz*0.28, cy - sz*0.06, cx - sz*0.02, cy + sz*0.20], fill=c_cloud)
        d.ellipse([cx - sz*0.12, cy - sz*0.20, cx + sz*0.18, cy + sz*0.12], fill=(225, 230, 240))
        d.ellipse([cx + sz*0.06, cy - sz*0.08, cx + sz*0.30, cy + sz*0.18], fill=c_cloud)
        d.rectangle([cx - sz*0.20, cy + sz*0.04, cx + sz*0.20, cy + sz*0.18], fill=c_cloud)
    elif code in [45, 48]: # Fog
        for dy in [-sz*0.15, 0, sz*0.15]:
            d.rounded_rectangle([cx - sz*0.35, cy + dy - 2, cx + sz*0.35, cy + dy + 2], radius=2, fill=c_mist)
    elif code in [51, 53, 55, 61, 63, 65, 80, 81, 82]: # Rain
        d.ellipse([cx - sz*0.28, cy - sz*0.14, cx - sz*0.02, cy + sz*0.12], fill=c_cloud)
        d.ellipse([cx - sz*0.12, cy - sz*0.28, cx + sz*0.18, cy + sz*0.04], fill=(220, 228, 238))
        d.ellipse([cx + sz*0.06, cy - sz*0.16, cx + sz*0.30, cy + sz*0.10], fill=c_cloud)
        d.rectangle([cx - sz*0.20, cy - sz*0.04, cx + sz*0.20, cy + sz*0.10], fill=c_cloud)
        for dx in [-sz*0.18, 0, sz*0.18]:
            d.line([cx + dx - 2, cy + sz*0.18, cx + dx + 2, cy + sz*0.38], fill=c_rain, width=2)
    elif code in [71, 73, 75, 77, 85, 86]: # Snow
        d.ellipse([cx - sz*0.28, cy - sz*0.14, cx - sz*0.02, cy + sz*0.12], fill=c_cloud)
        d.ellipse([cx - sz*0.12, cy - sz*0.28, cx + sz*0.18, cy + sz*0.04], fill=(220, 228, 238))
        d.ellipse([cx + sz*0.06, cy - sz*0.16, cx + sz*0.30, cy + sz*0.10], fill=c_cloud)
        d.rectangle([cx - sz*0.20, cy - sz*0.04, cx + sz*0.20, cy + sz*0.10], fill=c_cloud)
        for dx in [-sz*0.18, 0, sz*0.18]:
            d.ellipse([cx + dx - 2, cy + sz*0.22, cx + dx + 2, cy + sz*0.26], fill=c_snow)
            d.ellipse([cx + dx, cy + sz*0.32, cx + dx + 4, cy + sz*0.36], fill=c_snow)
    elif code in [95, 96, 99]: # Thunderstorm
        d.ellipse([cx - sz*0.28, cy - sz*0.14, cx - sz*0.02, cy + sz*0.12], fill=c_dark_cloud)
        d.ellipse([cx - sz*0.12, cy - sz*0.28, cx + sz*0.18, cy + sz*0.04], fill=(120, 130, 145))
        d.ellipse([cx + sz*0.06, cy - sz*0.16, cx + sz*0.30, cy + sz*0.10], fill=c_dark_cloud)
        d.rectangle([cx - sz*0.20, cy - sz*0.04, cx + sz*0.20, cy + sz*0.10], fill=c_dark_cloud)
        # Lightning
        pts = [(cx + sz*0.04, cy + sz*0.12), (cx - sz*0.08, cy + sz*0.22), (cx + sz*0.02, cy + sz*0.22), (cx - sz*0.06, cy + sz*0.38)]
        d.line(pts, fill=c_lightning, width=2)

codes = [0, 2, 3, 45, 61, 71, 95]
names = ["Clear", "Partly", "Overcast", "Fog", "Rain", "Snow", "Storm"]
for i, (c, n) in enumerate(zip(codes, names)):
    cx = 40 + i * 65
    cy = 60
    draw_icon(d, cx, cy, 44, c)
    d.text((cx - 16, cy + 30), n, fill=(180, 190, 205))

img.save("tools/weather_icons_all.png")
print("Saved tools/weather_icons_all.png")
