from PIL import Image

f3 = Image.open('tools/figma_frame_3.png')

# In Frame 3: Strava button
def find_box_f3(start_x, start_y):
    x0 = start_x
    while x0 > 0 and f3.getpixel((x0, start_y))[0] > 15:
        x0 -= 1
    x1 = start_x
    while x1 < 239 and f3.getpixel((x1, start_y))[0] > 15:
        x1 += 1
    y0 = start_y
    while y0 > 0 and f3.getpixel((start_x, y0))[0] > 15:
        y0 -= 1
    y1 = start_y
    while y1 < 319 and f3.getpixel((start_x, y1))[0] > 15:
        y1 += 1
    return (x0 + 1, y0 + 1, x1 - x0, y1 - y0)

print("Frame 3 Strava button:", find_box_f3(120, 240))
