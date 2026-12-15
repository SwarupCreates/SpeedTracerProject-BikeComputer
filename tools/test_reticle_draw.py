import math
from PIL import Image, ImageDraw

def render_reticle_icon(size=18):
    im = Image.new('L', (size, size), 0)
    draw = ImageDraw.Draw(im)
    cx, cy = (size - 1) / 2.0, (size - 1) / 2.0

    # Crosshair ticks extending outward
    # Top tick:
    draw.line([(cx, 0), (cx, 3)], fill=255, width=2)
    # Bottom tick:
    draw.line([(cx, size - 4), (cx, size - 1)], fill=255, width=2)
    # Left tick:
    draw.line([(0, cy), (3, cy)], fill=255, width=2)
    # Right tick:
    draw.line([(size - 4, cy), (size - 1, cy)], fill=255, width=2)

    # Outer circle ring:
    r_outer = size * 0.38
    r_inner = size * 0.26
    # Draw outer filled circle then hollow it out
    draw.ellipse([cx - r_outer, cy - r_outer, cx + r_outer, cy + r_outer], outline=255, width=2)

    # Center dot / ring:
    r_dot = size * 0.12
    draw.ellipse([cx - r_dot, cy - r_dot, cx + r_dot, cy + r_dot], fill=255)

    return im

reticle18 = render_reticle_icon(18)
reticle18.save('tools/test_reticle_18.png')

print("Reticle 18x18:")
for y in range(18):
    row_str = ''
    for x in range(18):
        row_str += '#' if reticle18.getpixel((x, y)) > 128 else '.'
    print(f"{y:2d}: {row_str}")
