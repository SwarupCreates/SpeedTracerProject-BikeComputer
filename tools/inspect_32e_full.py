from PIL import Image

im = Image.open('C:/Users/srpcr/.gemini/antigravity/brain/5e04d812-d7ae-43f8-a536-a030fec05b08/.user_uploaded/media_1793968723308_32e141a8.png')
print("32e size:", im.size)
# inspect what's inside
# save scaled down version
small = im.resize((387, 512), Image.Resampling.LANCZOS)
small.save("tools/32e_preview.png")

# let's sample colors across the image
colors = {}
for y in range(0, im.height, 10):
    for x in range(0, im.width, 10):
        p = im.getpixel((x, y))[:3]
        if sum(p) > 60:
            key = (p[0]//32*32, p[1]//32*32, p[2]//32*32)
            colors[key] = colors.get(key, 0) + 1

for c, count in sorted(colors.items(), key=lambda x: x[1], reverse=True)[:10]:
    print(f"Color ~{c}: {count}")
