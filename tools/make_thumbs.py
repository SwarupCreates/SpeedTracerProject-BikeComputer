import os
from PIL import Image

upload_dir = "C:/Users/srpcr/.gemini/antigravity/brain/5e04d812-d7ae-43f8-a536-a030fec05b08/.user_uploaded"

for fn in os.listdir(upload_dir):
    if not (fn.endswith(".png") or fn.endswith(".jpg")):
        continue
    # Let's see if any image has frames with title "All Apps"
    im = Image.open(os.path.join(upload_dir, fn))
    # resize thumbnail and save
    thumb = im.copy()
    thumb.thumbnail((200, 200))
    thumb.save(f"tools/thumb_{fn[:20]}.png")

print("Saved thumbnails!")
