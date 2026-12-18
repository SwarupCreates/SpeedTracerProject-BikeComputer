import math
from PIL import Image, ImageDraw

img = Image.new("RGB", (240, 100), (24, 24, 24))
d = ImageDraw.Draw(img)

# 1. Sun at cx=30, cy=50, r=12
cx, cy = 30, 50
d.ellipse([cx-10, cy-10, cx+10, cy+10], fill=(255, 215, 0))
for a in range(0, 360, 45):
    rad = math.radians(a)
    x1 = cx + math.cos(rad)*14
    y1 = cy + math.sin(rad)*14
    x2 = cx + math.cos(rad)*19
    y2 = cy + math.sin(rad)*19
    d.line([x1, y1, x2, y2], fill=(255, 215, 0), width=2)

# 2. Partly Cloudy at cx=90, cy=50
cx, cy = 90, 50
d.ellipse([cx-14, cy-16, cx, cy-2], fill=(255, 200, 0))
d.ellipse([cx-14, cy-4, cx+2, cy+12], fill=(200, 210, 220))
d.ellipse([cx-6, cy-12, cx+14, cy+8], fill=(230, 235, 245))
d.ellipse([cx+6, cy-6, cx+18, cy+6], fill=(200, 210, 220))
d.rectangle([cx-8, cy+2, cx+12, cy+11], fill=(200, 210, 220))

# 3. Rain at cx=150, cy=44
cx, cy = 150, 44
d.ellipse([cx-14, cy-4, cx+2, cy+12], fill=(160, 175, 190))
d.ellipse([cx-6, cy-12, cx+14, cy+8], fill=(190, 205, 220))
d.ellipse([cx+6, cy-6, cx+18, cy+6], fill=(160, 175, 190))
d.rectangle([cx-8, cy+2, cx+12, cy+11], fill=(160, 175, 190))
for dx in [-7, 0, 7]:
    d.line([cx+dx-2, cy+15, cx+dx+2, cy+23], fill=(0, 180, 255), width=2)

# 4. Thunderstorm at cx=210, cy=44
cx, cy = 210, 44
d.ellipse([cx-14, cy-4, cx+2, cy+12], fill=(100, 110, 125))
d.ellipse([cx-6, cy-12, cx+14, cy+8], fill=(120, 130, 145))
d.ellipse([cx+6, cy-6, cx+18, cy+6], fill=(100, 110, 125))
d.rectangle([cx-8, cy+2, cx+12, cy+11], fill=(100, 110, 125))
pts = [(cx+2, cy+13), (cx-3, cy+19), (cx+1, cy+19), (cx-4, cy+27)]
d.line(pts, fill=(255, 230, 0), width=2)

img.save("tools/test_weather_icons.png")
print("Saved tools/test_weather_icons.png successfully")
