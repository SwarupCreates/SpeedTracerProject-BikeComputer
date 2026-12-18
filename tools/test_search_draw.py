import math
from PIL import Image, ImageDraw

def render_search_icon(size=16):
    im = Image.new('L', (size, size), 0)
    draw = ImageDraw.Draw(im)
    
    # Magnifying glass circle in top-left
    # Glass center (6, 6), radius 4.5
    draw.ellipse([1, 1, 10, 10], outline=255, width=2)
    # Handle from (9, 9) to (14, 14) with width 2
    draw.line([(9, 9), (14, 14)], fill=255, width=2)
    return im

search16 = render_search_icon(16)
search16.save('tools/test_search_16.png')

print("Search 16x16:")
for y in range(16):
    row_str = ''
    for x in range(16):
        row_str += '#' if search16.getpixel((x, y)) > 128 else '.'
    print(f"{y:2d}: {row_str}")
