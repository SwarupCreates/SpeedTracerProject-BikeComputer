from PIL import Image

im = Image.open('tools/saved_7c7.png')
w, h = im.size
# find bounding box of the phone frame in 7c7
# check non-background
bg = im.getpixel((5, 5))[:3]
print("7c7 bg:", bg)
# find dark frame
for y in range(0, h, 20):
    for x in range(0, w, 20):
        p = im.getpixel((x, y))[:3]
        if sum(abs(p[i]-bg[i]) for i in range(3)) > 30:
            # found frame
            pass

im.save("tools/7c7_full.png")
# Let's inspect what text is inside 7c7
# Let's crop the center 240x320
im_crop = im.crop((w//2 - 120, h//2 - 160, w//2 + 120, h//2 + 160))
im_crop.save("tools/7c7_crop_center.png")
print("Saved 7c7_crop_center.png")
