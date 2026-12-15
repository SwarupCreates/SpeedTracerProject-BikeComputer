from PIL import Image

im = Image.open('C:/Users/srpcr/.gemini/antigravity/brain/5e04d812-d7ae-43f8-a536-a030fec05b08/.user_uploaded/media_1793968122496_7c756c78.png')
print("Image size:", im.size)
# The image itself is 715 x 978!
# Let's save a view with brightness boosted so we can see everything on canvas
im.save("tools/7c7_raw.png")
