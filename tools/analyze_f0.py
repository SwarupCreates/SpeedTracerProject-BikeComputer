from PIL import Image

f0 = Image.open('tools/figma_frame_0.png')
# Frame 0 is 240x320
# Let's inspect rows and columns of colors
# Card background color:
# Let's sample inside the cards
print("f0 size:", f0.size)

# Sample map tile at (50, 120)
print("Map tile interior:", f0.getpixel((50, 120)))
# Sample distance tile at (180, 100)
print("Distance tile interior:", f0.getpixel((180, 100)))
# Sample duration tile at (180, 150)
print("Duration tile interior:", f0.getpixel((180, 150)))
# Sample speed tile at (50, 210)
print("Speed tile interior:", f0.getpixel((50, 210)))
# Sample HR tile at (180, 210)
print("HR tile interior:", f0.getpixel((180, 210)))

# Let's detect card bounding boxes in f0:
# Pixels with color ~= (26, 26, 26) or similar dark card color
# Let's scan along x=8, x=124, etc.
for y in range(40, 280, 5):
    p_left = f0.getpixel((60, y))[:3]
    p_right = f0.getpixel((180, y))[:3]
    # print if not pure black
    if sum(p_left) > 30 or sum(p_right) > 30:
        print(f"y={y:3d} | left(60): {p_left} | right(180): {p_right}")
