from PIL import Image, ImageDraw

im = Image.new('RGB', (100, 100), (20, 20, 20))
draw = ImageDraw.Draw(im)

tipX, tipY = 50, 75
headX, headY = tipX, tipY - 24
# Triangle
draw.polygon([(headX - 13, headY + 4), (headX + 13, headY + 4), (tipX, tipY)], fill=(255, 51, 51))
# Head circle
draw.ellipse([headX - 14, headY - 14, headX + 14, headY + 14], fill=(255, 51, 51))
# Inner cutout
draw.ellipse([headX - 5, headY - 5, headX + 5, headY + 5], fill=(20, 20, 20))

im.save('tools/test_dest_pin_geom.png')
print("Saved tools/test_dest_pin_geom.png")
