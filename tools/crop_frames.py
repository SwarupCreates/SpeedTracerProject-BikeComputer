from PIL import Image

img = Image.open('C:/Users/srpcr/.gemini/antigravity/brain/5e04d812-d7ae-43f8-a536-a030fec05b08/.user_uploaded/media_1793974680061_c8052729.png')
# There are 4 frames. Let's find exact coordinates of all 4 frames.
# Check background color at y=200 for all x
pixels = [img.getpixel((x, 200)) for x in range(img.width)]
# The frame background inside is pure black (0,0,0) or dark card (e.g. rgb ~ (26, 26, 26))
# The outer canvas background is dark gray ~ (50, 50, 50)
print("Canvas background around (5, 5):", img.getpixel((5, 5)))

# Let's inspect each frame box
frame_boxes = [
    (14, 25, 14 + 240, 25 + 320),
    (264, 25, 264 + 240, 25 + 320),
    (514, 25, 514 + 240, 25 + 320),
    (764, 25, 764 + 240, 25 + 320)
]

for idx, box in enumerate(frame_boxes):
    c = img.crop(box)
    c.save(f"tools/figma_frame_{idx}.png")
    print(f"Saved figma_frame_{idx}.png")
