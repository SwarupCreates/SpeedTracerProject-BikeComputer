from PIL import Image

im = Image.open('C:/Users/srpcr/.gemini/antigravity/brain/5e04d812-d7ae-43f8-a536-a030fec05b08/.user_uploaded/media_1793976284377_13e7babf.png')
print("Image size:", im.size)
im.save("tools/user_new_upload.png")
