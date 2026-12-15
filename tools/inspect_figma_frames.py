from PIL import Image

img = Image.open('C:/Users/srpcr/.gemini/antigravity/brain/5e04d812-d7ae-43f8-a536-a030fec05b08/.user_uploaded/media_1793974680061_c8052729.png')
print("Image size:", img.size)

w, h = img.size
y_mid = h // 2
is_dark = [img.getpixel((x, y_mid))[0] < 30 and img.getpixel((x, y_mid))[1] < 30 for x in range(w)]

runs = []
in_run = False
start = 0
for x in range(w):
    if is_dark[x] and not in_run:
        in_run = True
        start = x
    elif not is_dark[x] and in_run:
        in_run = False
        if x - start > 100:
            runs.append((start, x))
if in_run and w - start > 100:
    runs.append((start, w))

print("Detected frame horizontal spans:", runs)
for i, (x0, x1) in enumerate(runs):
    xc = (x0 + x1) // 2
    y_dark = [img.getpixel((xc, y))[0] < 30 and img.getpixel((xc, y))[1] < 30 for y in range(h)]
    y_starts = [y for y in range(h) if y_dark[y]]
    if y_starts:
        y0 = min(y_starts)
        y1 = max(y_starts)
        print(f"Frame {i}: X [{x0}, {x1}] (W={x1-x0}), Y [{y0}, {y1}] (H={y1-y0})")
        crop = img.crop((x0, y0, x1, y1))
        crop.save(f"tools/frame_{i}.png")
