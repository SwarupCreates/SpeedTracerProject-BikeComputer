from PIL import Image

f0 = Image.open('tools/figma_frame_0.png')
# Header bike icon
# Let's find x and y bounds of bike icon in top-left
for y in range(25, 70):
    for x in range(10, 45):
        p = f0.getpixel((x, y))[:3]
        if sum(p) > 200:
            print(f"White pixel at ({x}, {y})")
            break
