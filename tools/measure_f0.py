from PIL import Image

f0 = Image.open('tools/figma_frame_0.png')
f1 = Image.open('tools/figma_frame_1.png')
f2 = Image.open('tools/figma_frame_2.png')
f3 = Image.open('tools/figma_frame_3.png')

# Let's inspect Frame 0 layout:
# Look at x=8..116 and x=124..232
# Map tile:
# find y where color changes from black (0,0,0) to card color (23,23,23)
for y in range(45, 80):
    p = f0.getpixel((60, y))[:3]
    if p[0] > 15:
        print(f"Map card top Y: {y}")
        break

for y in range(160, 190):
    p = f0.getpixel((60, y))[:3]
    if p[0] < 15:
        print(f"Map card bottom Y: {y}")
        break

# Let's check card X bounds:
y_test = 100
for x in range(0, 30):
    p = f0.getpixel((x, y_test))[:3]
    if p[0] > 15:
        print(f"Left card left X: {x}")
        break

for x in range(100, 130):
    p = f0.getpixel((x, y_test))[:3]
    if p[0] < 15:
        print(f"Left card right X: {x}")
        break

for x in range(115, 135):
    p = f0.getpixel((x, y_test))[:3]
    if p[0] > 15:
        print(f"Right card left X: {x}")
        break

for x in range(220, 240):
    p = f0.getpixel((x, y_test))[:3]
    if p[0] < 15:
        print(f"Right card right X: {x}")
        break

# Distance and duration cards:
for y in range(50, 80):
    p = f0.getpixel((180, y))[:3]
    if p[0] > 15:
        print(f"Distance card top Y: {y}")
        break

for y in range(105, 125):
    p = f0.getpixel((180, y))[:3]
    if p[0] < 15:
        print(f"Distance card bottom Y: {y}")
        break

for y in range(115, 130):
    p = f0.getpixel((180, y))[:3]
    if p[0] > 15:
        print(f"Duration card top Y: {y}")
        break

for y in range(160, 185):
    p = f0.getpixel((180, y))[:3]
    if p[0] < 15:
        print(f"Duration card bottom Y: {y}")
        break

# Row 2 (Speed & HR cards):
for y in range(170, 190):
    p = f0.getpixel((60, y))[:3]
    if p[0] > 15:
        print(f"Speed card top Y: {y}")
        break

for y in range(225, 250):
    p = f0.getpixel((60, y))[:3]
    if p[0] < 15:
        print(f"Speed card bottom Y: {y}")
        break

