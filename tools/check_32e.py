from PIL import Image

im = Image.open('C:/Users/srpcr/.gemini/antigravity/brain/5e04d812-d7ae-43f8-a536-a030fec05b08/.user_uploaded/media_1793968723308_32e141a8.png')
print("32e size:", im.size)
# inspect top 200
im.crop((0, 0, min(im.width, 400), 200)).save("tools/32e_top.png")
# inspect center
im.crop((im.width//4, im.height//4, 3*im.width//4, 3*im.height//4)).save("tools/32e_mid.png")
print("Saved 32e crops!")
