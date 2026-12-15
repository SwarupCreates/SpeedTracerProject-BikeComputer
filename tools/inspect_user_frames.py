from PIL import Image

for name, fn in [("32e", "media_1793968723308_32e141a8.png"), ("7c7", "media_1793968122496_7c756c78.png")]:
    im = Image.open(f'C:/Users/srpcr/.gemini/antigravity/brain/5e04d812-d7ae-43f8-a536-a030fec05b08/.user_uploaded/{fn}')
    w, h = im.size
    print(f"{name}: size={w}x{h}")
    # find where "Frame" text is or check layout
    # sample at several y
    im.save(f"tools/saved_{name}.png")
