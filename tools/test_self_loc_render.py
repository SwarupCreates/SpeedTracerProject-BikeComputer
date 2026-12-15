import math
from PIL import Image, ImageDraw

def render_self_loc_puck(heading_deg, scale=0.55):
    size = 40
    im = Image.new('RGBA', (size, size), (0, 0, 0, 0))
    draw = ImageDraw.Draw(im)
    cx, cy = size / 2, size / 2

    rad = math.radians(heading_deg)
    fx, fy = math.sin(rad), -math.cos(rad)
    rx, ry = math.cos(rad), math.sin(rad)

    # 1. Blue arrowhead triangle
    tip_dist = 21.0 * scale
    base_dist = 7.0 * scale
    base_w = 11.0 * scale

    tip_x = cx + tip_dist * fx
    tip_y = cy + tip_dist * fy
    left_x = cx + base_dist * fx - base_w * rx
    left_y = cy + base_dist * fy - base_w * ry
    right_x = cx + base_dist * fx + base_w * rx
    right_y = cy + base_dist * fy + base_w * ry

    # Blue color: #326BF9 -> (50, 107, 249)
    draw.polygon([(tip_x, tip_y), (left_x, left_y), (right_x, right_y)], fill=(50, 107, 249, 255))

    # 2. White outer ring (radius 13 * scale)
    r_outer = 13.0 * scale
    draw.ellipse([cx - r_outer, cy - r_outer, cx + r_outer, cy + r_outer], fill=(255, 255, 255, 255))

    # 3. Blue inner disc (radius 9 * scale)
    r_inner = 9.0 * scale
    draw.ellipse([cx - r_inner, cy - r_inner, cx + r_inner, cy + r_inner], fill=(50, 107, 249, 255))

    return im

# Render at multiple angles: 0, 45, 90, 270
strip = Image.new('RGBA', (160, 40), (20, 20, 20, 255))
for i, h in enumerate([0, 45, 90, 280]):
    puck = render_self_loc_puck(h)
    strip.paste(puck, (i * 40, 0), puck)

strip.save('tools/test_self_loc_strip.png')
print('Rendered tools/test_self_loc_strip.png')
