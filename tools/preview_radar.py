from PIL import Image, ImageDraw, ImageFont
import math

# Create 240x320 image
img = Image.new("RGB", (240, 320), (0, 0, 0))
draw = ImageDraw.Draw(img)

cx = 120
cy = 120
r_outer = 88
r_mid = 55
r_center = 22

outerFill = (0, 32, 0)
middleFill = (0, 80, 0)
radarLineColor = (52, 194, 0)
centerDiscColor = (52, 194, 0)

# 1. Outer ring
draw.ellipse((cx - r_outer, cy - r_outer, cx + r_outer, cy + r_outer), fill=outerFill, outline=radarLineColor, width=2)

# 2. Middle ring
draw.ellipse((cx - r_mid, cy - r_mid, cx + r_mid, cy + r_mid), fill=middleFill)

# 3. Satellite dots
satPoints = [
    (38, 60),   (66, 25),   (76, 0),    (42, 160),
    (62, 235),  (72, 120),  (46, 310),  (74, 280),
    (36, 85),   (68, 195),  (58, 345),  (44, 215),
    (65, 30),   (48, 140),  (75, 95),   (40, 275),
    (70, 160),  (54, 45),   (74, 220),  (42, 15),
    (65, 180),  (50, 105),  (76, 320),  (68, 240)
]

for r, deg in satPoints:
    rad = math.radians(deg)
    sx = cx + int(r * math.cos(rad))
    sy = cy + int(r * math.sin(rad))
    draw.ellipse((sx - 3, sy - 3, sx + 3, sy + 3), fill=radarLineColor)

# 4. Sweep line
sweep_rad = math.radians(45)
x1 = cx + int(r_center * math.cos(sweep_rad))
y1 = cy + int(r_center * math.sin(sweep_rad))
x2 = cx + int(r_outer * math.cos(sweep_rad))
y2 = cy + int(r_outer * math.sin(sweep_rad))
draw.line((x1, y1, x2, y2), fill=radarLineColor, width=1)

# 5. Center disc
draw.ellipse((cx - r_center, cy - r_center, cx + r_center, cy + r_center), fill=centerDiscColor)

# 6. Status bar area (top 28px)
draw.rectangle((0, 0, 240, 28), fill=(20, 20, 20))
draw.text((10, 8), "7:22 PM", fill=(255, 255, 255))

# 7. Content Below Radar
textY = 217
draw.text((20, textY), "LOCKED", fill=(255, 255, 255))
draw.text((20, textY + 18), "SATELLITES", fill=(255, 255, 255))
draw.text((190, textY), "15", fill=(255, 255, 255))

# 8. Progress bar
barY = 270
draw.rounded_rectangle((20, barY, 220, barY + 7), radius=3, fill=(50, 50, 50))
draw.rounded_rectangle((20, barY, 220, barY + 7), radius=3, fill=radarLineColor)

# Save image
out_path = "tools/test_radar_preview.png"
img.save(out_path)
print(f"Saved preview to {out_path}")
