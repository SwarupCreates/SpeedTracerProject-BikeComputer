import math
from PIL import Image, ImageDraw, ImageFont

w, h = 240, 320
img = Image.new("RGB", (w, h), (18, 19, 21))
d = ImageDraw.Draw(img)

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

# Status bar
d.rectangle([0, 0, 240, 27], fill=(24, 25, 28))
d.text((12, 6), "02:30 AM", fill=(255, 255, 255), font=font_small)
d.text((195, 6), "76% [=]", fill=(255, 255, 255), font=font_small)

card_bg = (32, 35, 40)
card_border = (48, 52, 60)
accent_cyan = (0, 180, 255)
accent_gold = (255, 210, 0)
text_white = (255, 255, 255)
text_muted = (140, 150, 165)

# Simulate scroll = 200
scroll = 200
topY = 34 - scroll

# 5-Day Forecast Card at y = 34 + 102 + 8 + 120 + 8 = 272 - scroll = 72
fcY = 272 - scroll
d.rounded_rectangle([8, fcY, 232, fcY + 190], radius=14, fill=card_bg, outline=card_border)
d.text((18, fcY + 10), "5-DAY FORECAST", fill=text_muted, font=font_tiny)

days = [
    ("TODAY", "Clear", 7, 23, 28, accent_gold),
    ("FRI", "Clear", 0, 22, 29, accent_gold),
    ("SAT", "Overcast", 0, 21, 29, (180, 190, 205)),
    ("SUN", "Partly", 0, 22, 30, (220, 210, 120)),
    ("MON", "Overcast", 0, 21, 30, (180, 190, 205)),
]

for i, (day, cond, rain, tmin, tmax, col) in enumerate(days):
    rowY = fcY + 30 + i * 31
    d.line([16, rowY, 224, rowY], fill=(42, 46, 54), width=1)
    
    # Day
    d.text((18, rowY + 7), day, fill=text_white, font=font_small)
    
    # Icon circle / condition
    d.ellipse([70, rowY + 9, 84, rowY + 23], fill=col)
    
    # Rain chance
    if rain > 0:
        d.text((92, rowY + 8), f"{rain}%", fill=accent_cyan, font=font_tiny)
    else:
        d.text((94, rowY + 8), "--", fill=text_muted, font=font_tiny)
        
    # Min Temp
    d.text((124, rowY + 7), f"{tmin}°", fill=text_muted, font=font_small)
    
    # Range bar: x=148..198 (50px wide)
    barX = 150
    d.rounded_rectangle([barX, rowY + 12, barX + 44, rowY + 16], radius=2, fill=(48, 54, 64))
    # Fill range relative to min 15..max 35
    f1 = (tmin - 15) / 20.0
    f2 = (tmax - 15) / 20.0
    d.rounded_rectangle([barX + int(f1*44), rowY + 12, barX + int(f2*44), rowY + 16], radius=2, fill=accent_cyan)
    
    # Max Temp
    d.text((202, rowY + 7), f"{tmax}°", fill=text_white, font=font_small)

# Bottom Nav Bar (290..319)
d.rectangle([0, 290, 240, 320], fill=(24, 25, 28))
d.text((36, 298), "<", fill=text_white, font=font_med)
d.ellipse([113, 298, 127, 312], outline=text_white, width=2)
d.text((196, 298), ">", fill=text_white, font=font_med)

img.save("tools/sim_weather_screen2.png")
print("Saved tools/sim_weather_screen2.png")
