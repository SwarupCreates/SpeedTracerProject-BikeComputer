import os
from PIL import Image

upload_dir = "C:/Users/srpcr/.gemini/antigravity/brain/5e04d812-d7ae-43f8-a536-a030fec05b08/.user_uploaded"

for fn in ["media_1793968723308_32e141a8.png", "media_1793968122496_7c756c78.png", "media_1793964346493_10a97270.png"]:
    p = os.path.join(upload_dir, fn)
    if os.path.exists(p):
        im = Image.open(p)
        print(f"{fn}: size={im.size}")
        im.save(f"tools/check_{fn[:15]}.png")
