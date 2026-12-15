from PIL import Image

im = Image.open('tools/dest_pin_crop.png')
print("dest_pin_crop:", im.size)
# inspect red pixels
reds = []
for y in range(im.height):
    for x in range(im.width):
        p = im.getpixel((x, y))[:3]
        if p[0] > 180 and p[1] < 100:
            reds.append((x, y))
if reds:
    xs = [p[0] for p in reds]
    ys = [p[1] for p in reds]
    print(f"Pin bounds in crop: X [{min(xs)}, {max(xs)}] Y [{min(ys)}, {max(ys)}] Size: {max(xs)-min(xs)+1}x{max(ys)-min(ys)+1}")
    # let's crop just the pin and save
    pin = im.crop((min(xs), min(ys), max(xs)+1, max(ys)+1))
    pin.save('tools/exact_dest_pin.png')
    print("Saved tools/exact_dest_pin.png")
