from PIL import Image

f1 = Image.open('tools/figma_frame_1.png')

# In Frame 1:
# Check Elevation card and Calories card
# Probe around y=120
def find_box_f1(start_x, start_y):
    x0 = start_x
    while x0 > 0 and f1.getpixel((x0, start_y))[0] > 15:
        x0 -= 1
    x1 = start_x
    while x1 < 239 and f1.getpixel((x1, start_y))[0] > 15:
        x1 += 1
    y0 = start_y
    while y0 > 0 and f1.getpixel((start_x, y0))[0] > 15:
        y0 -= 1
    y1 = start_y
    while y1 < 319 and f1.getpixel((start_x, y1))[0] > 15:
        y1 += 1
    return (x0 + 1, y0 + 1, x1 - x0, y1 - y0)

print("Frame 1 Elevation card:", find_box_f1(60, 120))
print("Frame 1 Calories card:", find_box_f1(180, 120))
print("Frame 1 HR Graph card:", find_box_f1(120, 220))
