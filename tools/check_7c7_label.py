from PIL import Image

im = Image.open('C:/Users/srpcr/.gemini/antigravity/brain/5e04d812-d7ae-43f8-a536-a030fec05b08/.user_uploaded/media_1793968122496_7c756c78.png')
# inspect top 40 rows
top = im.crop((0, 0, im.width, 40))
top.save("tools/7c7_label.png")
print("Top saved!")
