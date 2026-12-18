import os
from PIL import Image

upload_dir = "C:/Users/srpcr/.gemini/antigravity/brain/5e04d812-d7ae-43f8-a536-a030fec05b08/.user_uploaded"

# Look for images from today Nov 6 (17939...)
recent = [f for f in os.listdir(upload_dir) if f.startswith("media_179396") or f.startswith("media_179397")]
print(f"Recent uploaded files ({len(recent)}):")
for f in recent:
    im = Image.open(os.path.join(upload_dir, f))
    print(f"  {f}: {im.size}")
