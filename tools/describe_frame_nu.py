from PIL import Image

im = Image.open('tools/frame_nu_0.png')
print("Size:", im.size)
# inspect elements in frame_nu_0
# sample rows
for y in range(0, im.height, 20):
    row_str = ""
    for x in range(0, im.width, 10):
        p = im.getpixel((x, y))[:3]
        if sum(p) > 200: row_str += "#"
        elif sum(p) > 80: row_str += "+"
        elif sum(p) > 20: row_str += "."
        else: row_str += " "
    if '#' in row_str or '+' in row_str:
        print(f"{y:3d}: {row_str}")
