import math
from PIL import Image, ImageDraw, ImageFont

# 240x320 Display Simulator for Weather App
w, h = 240, 320
img = Image.new("RGB", (w, h), (18, 19, 21)) # darkTheme uiBg 0x18E3
d = ImageDraw.Draw(img)

# Try loading system font or fallback
try:
    font_large = ImageFont.truetype("arial.ttf", 36)
    font_med = ImageFont.truetype("arial.ttf", 16)
    font_small = ImageFont.truetype("arial.ttf", 12)
    font_tiny = ImageFont.truetype("arial.ttf", 10)
except:
    font_large = ImageFont.load_default()
    font_med = font_large
    font_small = font_large
    font_tiny = font_large

# Status bar (0..27)
d.rectangle([0, 0, 240, 27], fill=(24, 25, 28))
d.text((12, 6), "02:30 AM", fill=(255, 255, 255), font=font_small)
d.text((195, 6), "76% [=]", fill=(255, 255, 255), font=font_small)

# Colors
card_bg = (32, 35, 40)
card_border = (48, 52, 60)
accent_cyan = (0, 180, 255)
accent_gold = (255, 210, 0)
text_white = (255, 255, 255)
text_muted = (140, 150, 165)

# Scroll = 0
topY = 34

# 1. Hero Card: x=8, y=34, w=224, h=102, r=14
d.rounded_rectangle([8, topY, 232, topY + 102], radius=14, fill=card_bg, outline=card_border)

# Weather Icon inside Hero: Sun / Clear (cx=44, cy=topY+46)
cx, cy = 44, topY + 46
d.ellipse([cx-14, cy-14, cx+14, cy+14], fill=accent_gold)
for a in range(0, 360, 45):
    rad = math.radians(a)
    x1 = cx + math.cos(rad)*18
    y1 = cy + math.sin(rad)*18
    x2 = cx + math.cos(rad)*24
    y2 = cy + math.sin(rad)*24
    d.line([x1, y1, x2, y2], fill=accent_gold, width=2)

# Temp: 23° (Large)
d.text((86, topY + 14), "23°", fill=text_white, font=font_large)
d.text((146, topY + 18), "C", fill=text_muted, font=font_med)
d.text((86, topY + 54), "Clear Sky", fill=accent_cyan, font=font_med)
d.text((86, topY + 74), "Feels like 27°C • Kolkata", fill=text_muted, font=font_tiny)

# Today's High/Low badge at top right
d.rounded_rectangle([165, topY + 12, 222, topY + 34], radius=6, fill=(40, 45, 52))
d.text((171, topY + 16), "H:28° L:23°", fill=text_white, font=font_tiny)

# 2. 4-Tile Metric Grid: 2x2 cards (108x56 each)
r2Y = topY + 110
# 2A. Rain Chance (Left)
d.rounded_rectangle([8, r2Y, 116, r2Y + 56], radius=10, fill=card_bg, outline=card_border)
d.text((16, r2Y + 8), "RAIN CHANCE", fill=text_muted, font=font_tiny)
d.text((16, r2Y + 24), "7%", fill=accent_cyan, font=font_med)
d.text((54, r2Y + 28), "0.0 mm", fill=text_muted, font=font_tiny)

# 2B. Humidity & Pressure (Right)
d.rounded_rectangle([124, r2Y, 232, r2Y + 56], radius=10, fill=card_bg, outline=card_border)
d.text((132, r2Y + 8), "HUMIDITY", fill=text_muted, font=font_tiny)
d.text((132, r2Y + 24), "89%", fill=text_white, font=font_med)
d.text((172, r2Y + 28), "1013 hPa", fill=text_muted, font=font_tiny)

r3Y = r2Y + 62
# 2C. Wind (Left)
d.rounded_rectangle([8, r3Y, 116, r3Y + 56], radius=10, fill=card_bg, outline=card_border)
d.text((16, r3Y + 8), "WIND", fill=text_muted, font=font_tiny)
d.text((16, r3Y + 24), "4 km/h", fill=text_white, font=font_med)
d.text((70, r3Y + 28), "NNE", fill=accent_cyan, font=font_tiny)

# 2D. UV Index (Right)
d.rounded_rectangle([124, r3Y, 232, r3Y + 56], radius=10, fill=card_bg, outline=card_border)
d.text((132, r3Y + 8), "UV INDEX", fill=text_muted, font=font_tiny)
d.text((132, r3Y + 24), "6.2", fill=text_white, font=font_med)
d.text((165, r3Y + 28), "Moderate", fill=accent_gold, font=font_tiny)

# Bottom Nav Bar (290..319)
d.rectangle([0, 290, 240, 320], fill=(24, 25, 28))
d.text((36, 298), "<", fill=text_white, font=font_med)
d.ellipse([113, 298, 127, 312], outline=text_white, width=2)
d.text((196, 298), ">", fill=text_white, font=font_med)

img.save("tools/sim_weather_screen1.png")
print("Saved tools/sim_weather_screen1.png")
