from PIL import Image

im = Image.open('C:/Users/srpcr/.gemini/antigravity/brain/5e04d812-d7ae-43f8-a536-a030fec05b08/.user_uploaded/media_1793976284377_13e7babf.png')
w, h = im.size
print(f"Size: {w}x{h}")

# Save half-scale preview
im_small = im.resize((w//2, h//2), Image.Resampling.LANCZOS)
im_small.save("tools/new_upload_preview.png")

# Let's inspect what text or headers are in this image
# sample 4 quadrants
im.crop((0, 0, w//2, h//2)).save("tools/nu_q1.png")
im.crop((w//2, 0, w, h//2)).save("tools/nu_q2.png")
im.crop((0, h//2, w//2, h)).save("tools/nu_q3.png")
im.crop((w//2, h//2, w, h)).save("tools/nu_q4.png")

print("Saved quadrants!")
