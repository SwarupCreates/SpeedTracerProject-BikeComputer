import math
from PIL import Image, ImageDraw

# Create 240x320 canvas
im = Image.new('RGB', (240, 320), (20, 20, 20))
draw = ImageDraw.Draw(im)

# Status bar placeholder
draw.rectangle([0, 0, 239, 27], fill=(0, 0, 0))

# 1. Zoom In [+] at (202, 59)
draw.ellipse([202 - 15, 59 - 15, 202 + 15, 59 + 15], fill=(35, 35, 35), outline=(60, 60, 60))
draw.line([(196, 59), (208, 59)], fill=(200, 200, 200), width=2)
draw.line([(202, 53), (202, 65)], fill=(200, 200, 200), width=2)

# 2. Zoom Out [-] at (202, 96)
draw.ellipse([202 - 15, 96 - 15, 202 + 15, 96 + 15], fill=(35, 35, 35), outline=(60, 60, 60))
draw.line([(196, 96), (208, 96)], fill=(200, 200, 200), width=2)

# 3. Compass button at (202, 131)
draw.ellipse([202 - 14, 131 - 14, 202 + 14, 131 + 14], fill=(255, 255, 255), outline=(200, 200, 200))
# Red needle
draw.polygon([(202, 122), (197, 138), (202, 136)], fill=(255, 51, 51))
draw.polygon([(202, 122), (207, 138), (202, 136)], fill=(255, 51, 51))

# 4. Search button at (38, 262)
draw.ellipse([38 - 15, 262 - 15, 38 + 15, 262 + 15], fill=(35, 35, 35), outline=(60, 60, 60))
# Magnifying glass: circle at (36, 260) radius 4.5, handle to (42, 266)
draw.ellipse([32, 256, 40, 264], outline=(178, 178, 178), width=2)
draw.line([(39, 263), (43, 267)], fill=(178, 178, 178), width=2)

# 5. Snap to my loc at (202, 262)
draw.ellipse([202 - 15, 262 - 15, 202 + 15, 262 + 15], fill=(50, 107, 249), outline=(80, 140, 255))
# Reticle
draw.line([(202, 253), (202, 255)], fill=(255, 255, 255), width=2)
draw.line([(202, 269), (202, 271)], fill=(255, 255, 255), width=2)
draw.line([(193, 262), (195, 262)], fill=(255, 255, 255), width=2)
draw.line([(209, 262), (211, 262)], fill=(255, 255, 255), width=2)
draw.ellipse([202 - 6, 262 - 6, 202 + 6, 262 + 6], outline=(255, 255, 255), width=2)
draw.ellipse([202 - 2, 262 - 2, 202 + 2, 262 + 2], fill=(255, 255, 255))

# 6. Self-location puck at (120, 160), heading 280 deg
scale = 0.55
cx, cy = 120, 160
rad = math.radians(280)
fx, fy = math.sin(rad), -math.cos(rad)
rx, ry = math.cos(rad), math.sin(rad)
tip_x = cx + 21.0 * scale * fx
tip_y = cy + 21.0 * scale * fy
left_x = cx + 7.0 * scale * fx - 11.0 * scale * rx
left_y = cy + 7.0 * scale * fy - 11.0 * scale * ry
right_x = cx + 7.0 * scale * fx + 11.0 * scale * rx
right_y = cy + 7.0 * scale * fy + 11.0 * scale * ry
draw.polygon([(tip_x, tip_y), (left_x, left_y), (right_x, right_y)], fill=(50, 107, 249))
draw.ellipse([cx - 13*scale, cy - 13*scale, cx + 13*scale, cy + 13*scale], fill=(255, 255, 255))
draw.ellipse([cx - 9*scale, cy - 9*scale, cx + 9*scale, cy + 9*scale], fill=(50, 107, 249))

# Navbar placeholder
draw.rectangle([0, 290, 239, 319], fill=(0, 0, 0))

im.save('tools/test_screen1_composite.png')
print("Generated tools/test_screen1_composite.png")
