import os
from PIL import Image

upload_dir = "C:/Users/srpcr/.gemini/antigravity/brain/5e04d812-d7ae-43f8-a536-a030fec05b08/.user_uploaded"
files = [f for f in os.listdir(upload_dir) if f.endswith('.png') or f.endswith('.jpg')]

print(f"Total uploaded files: {len(files)}")
# Let's inspect some of the larger/key figma overview images
for f in files:
    fp = os.path.join(upload_dir, f)
    im = Image.open(fp)
    if im.width > 300: # wide overview image
        print(f"{f}: size={im.size}")
