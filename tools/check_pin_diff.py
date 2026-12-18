from PIL import Image

f_exact = Image.open('tools/exact_dest_pin.png').resize((28, 35), Image.Resampling.LANCZOS)
f_geom = Image.open('tools/test_dest_pin_geom.png').crop((50-14, 75-35, 50+14, 75))

diff = 0
for y in range(35):
    for x in range(28):
        p1 = f_exact.getpixel((x, y))[:3]
        p2 = f_geom.getpixel((x, y))[:3]
        diff += sum(abs(a - b) for a, b in zip(p1, p2))

print("Total diff:", diff, "Avg diff per pixel:", diff / (28 * 35 * 3))
