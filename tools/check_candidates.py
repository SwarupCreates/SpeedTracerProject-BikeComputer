import os
from PIL import Image

candidates = [
    "media_1793861617308_48087695.png",
    "media_1793863467994_5c7a49e7.png",
    "media_1793866807240_50f9db6e.png",
    "media_1793603756976_ca5b8189.png",
    "media_1793914722046_c8fdc242.png",
    "media_1793968723308_32e141a8.png"
]

upload_dir = "C:/Users/srpcr/.gemini/antigravity/brain/5e04d812-d7ae-43f8-a536-a030fec05b08/.user_uploaded"

for c in candidates:
    p = os.path.join(upload_dir, c)
    im = Image.open(p)
    print(f"{c}: size={im.size}")
