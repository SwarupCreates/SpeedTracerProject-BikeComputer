from PIL import Image

f0 = Image.open('tools/figma_frame_0.png')

# Let's inspect the bounding box of:
# 1. Map card (top-left)
# 2. Distance card (top-right)
# 3. Duration card (middle-right)
# 4. Speed card (bottom-left)
# 5. Heart rate card (bottom-right)

# For each card, let's find the bounding box of the card rectangle
# Card color is around (23, 23, 23)
def find_box(start_x, start_y):
    # flood or probe
    # probe horizontal bounds
    x0 = start_x
    while x0 > 0 and f0.getpixel((x0, start_y))[0] > 15:
        x0 -= 1
    x1 = start_x
    while x1 < 239 and f0.getpixel((x1, start_y))[0] > 15:
        x1 += 1
    # probe vertical bounds
    y0 = start_y
    while y0 > 0 and f0.getpixel((start_x, y0))[0] > 15:
        y0 -= 1
    y1 = start_y
    while y1 < 319 and f0.getpixel((start_x, y1))[0] > 15:
        y1 += 1
    return (x0 + 1, y0 + 1, x1 - x0, y1 - y0)

print("Map card:", find_box(60, 100))
print("Distance card:", find_box(180, 95))
print("Duration card:", find_box(180, 150))
print("Speed card:", find_box(60, 210))
print("HR card:", find_box(180, 210))
