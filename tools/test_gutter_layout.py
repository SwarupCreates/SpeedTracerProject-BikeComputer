from PIL import Image, ImageDraw, ImageFont
import math

# Let's simulate the new gutter positions and elements
W, H = 240, 320
im = Image.new('RGB', (W, H), (20, 20, 20))
draw = ImageDraw.Draw(im)

# Status bar
draw.rectangle([0, 0, 239, 27], fill=(0, 0, 0))

# Gutter G = 8 px
# Top-Right Column (x = 216)
# 1. Plus at (216, 51)
draw.ellipse([216-15, 51-15, 216+15, 51+15], fill=(35, 35, 35), outline=(60, 60, 60))
draw.line([(211, 51), (221, 51)], fill=(220, 220, 220), width=2)
draw.line([(216, 46), (216, 56)], fill=(220, 220, 220), width=2)

# 2. Minus at (216, 87)
draw.ellipse([216-15, 87-15, 216+15, 87+15], fill=(35, 35, 35), outline=(60, 60, 60))
draw.line([(211, 87), (221, 87)], fill=(220, 220, 220), width=2)

# 3. Compass at (216, 123)
draw.ellipse([216-14, 123-14, 216+14, 123+14], fill=(255, 255, 255), outline=(200, 200, 200))
draw.polygon([(216, 114), (211, 130), (216, 128)], fill=(255, 51, 51))
draw.polygon([(216, 114), (221, 130), (216, 128)], fill=(255, 51, 51))

# Bottom-Left Search at (24, 267)
draw.ellipse([24-15, 267-15, 24+15, 267+15], fill=(35, 35, 35), outline=(60, 60, 60))
draw.ellipse([19, 262, 26, 269], outline=(178, 178, 178), width=2)
draw.line([(25, 268), (29, 272)], fill=(178, 178, 178), width=2)

# Bottom-Right Snap to my location at (216, 267)
draw.ellipse([216-15, 267-15, 216+15, 267+15], fill=(50, 107, 249), outline=(80, 140, 255))
# Vector Reticle cleanly centered at (216, 267)
cx, cy = 216, 267
draw.ellipse([cx-7, cy-7, cx+7, cy+7], outline=(255, 255, 255), width=2)
draw.ellipse([cx-2, cy-2, cx+2, cy+2], fill=(255, 255, 255))
draw.line([(cx, cy-11), (cx, cy-8)], fill=(255, 255, 255), width=2)
draw.line([(cx, cy+8), (cx, cy+11)], fill=(255, 255, 255), width=2)
draw.line([(cx-11, cy), (cx-8, cy)], fill=(255, 255, 255), width=2)
draw.line([(cx+8, cy), (cx+11, cy)], fill=(255, 255, 255), width=2)

# Top-Left "Drop Pin" pill at (8, 37, w=96, h=32)
draw.rounded_rectangle([8, 37, 8+96, 37+32], radius=16, fill=(255, 51, 51))
# Center text "Drop Pin"

# Navbar
draw.rectangle([0, 290, 239, 319], fill=(0, 0, 0))

im.save('tools/test_gutter_layout.png')
print("Generated tools/test_gutter_layout.png")
