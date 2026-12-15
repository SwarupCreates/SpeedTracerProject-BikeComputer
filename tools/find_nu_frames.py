from PIL import Image

im = Image.open('tools/user_new_upload_800.png')
# let's find dark rectangles
# scan along y = 150
# print spans
y_test = 200
dark = [im.getpixel((x, y_test))[0] < 30 and im.getpixel((x, y_test))[1] < 30 for x in range(im.width)]
spans = []
in_s = False
s0 = 0
for x in range(im.width):
    if dark[x] and not in_s:
        in_s = True
        s0 = x
    elif not dark[x] and in_s:
        in_s = False
        if x - s0 > 50:
            spans.append((s0, x))
if in_s and im.width - s0 > 50:
    spans.append((s0, im.width))

print("Horizontal spans at y=200:", spans)
for idx, (x0, x1) in enumerate(spans):
    c = im.crop((x0, 50, x1, 450))
    c.save(f"tools/frame_nu_{idx}.png")
    print(f"Saved frame_nu_{idx}.png")
