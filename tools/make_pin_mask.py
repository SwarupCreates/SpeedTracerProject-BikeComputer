from PIL import Image

pin = Image.open('tools/exact_dest_pin.png')
pin28x35 = pin.resize((28, 35), Image.Resampling.LANCZOS)
pin28x35.save('tools/pin_28x35.png')

# Create a 1-bit mask and alpha mask
mask = []
for y in range(35):
    row = 0
    row_str = ''
    for x in range(28):
        p = pin28x35.getpixel((x, y))[:3]
        # check if red or transparent
        # In exact_dest_pin, the pin is red (255, 51, 51) on a dark map background
        is_pin = (p[0] > 140 and p[1] < 100 and p[2] < 100)
        if is_pin:
            row_str += '#'
        else:
            row_str += '.'
    print(f"{y:2d}: {row_str}")
