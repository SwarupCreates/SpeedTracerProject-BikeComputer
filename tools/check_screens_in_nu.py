from PIL import Image

im = Image.open('C:/Users/srpcr/.gemini/antigravity/brain/5e04d812-d7ae-43f8-a536-a030fec05b08/.user_uploaded/media_1793976284377_13e7babf.png')
# let's see how many screens are in this image
w, h = im.size
print("Width:", w, "Height:", h)
# sample horizontal lines to find phone frames
for x in range(0, w, 20):
    for y in range(0, h, 20):
        # check if it looks like a phone frame
        pass

# let's save a clear 800-wide image for visual inspection
im.resize((800, int(h * 800 / w))).save("tools/user_new_upload_800.png")
print("Saved tools/user_new_upload_800.png")
