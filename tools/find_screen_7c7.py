from PIL import Image

im = Image.open('C:/Users/srpcr/.gemini/antigravity/brain/5e04d812-d7ae-43f8-a536-a030fec05b08/.user_uploaded/media_1793968122496_7c756c78.png')
w, h = im.size
print("Width:", w, "Height:", h)
# Find bounding box of the phone screen
# scan from top
min_x, min_y, max_x, max_y = w, h, 0, 0
for y in range(h):
    for x in range(w):
        p = im.getpixel((x, y))[:3]
        if sum(p) < 20: # black phone screen
            min_x = min(min_x, x)
            min_y = min(min_y, y)
            max_x = max(max_x, x)
            max_y = max(max_y, y)

print(f"Screen bounds: X [{min_x}, {max_x}] W={max_x-min_x}, Y [{min_y}, {max_y}] H={max_y-min_y}")
if max_x > min_x and max_y > min_y:
    screen = im.crop((min_x, min_y, max_x, max_y))
    screen.save("tools/frame_7c7_screen.png")
