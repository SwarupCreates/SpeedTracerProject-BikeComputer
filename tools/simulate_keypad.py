from PIL import Image, ImageDraw, ImageFont

# Canvas 240x320
im = Image.new('RGB', (240, 320), (0, 0, 0))
draw = ImageDraw.Draw(im)

# Status bar (0..27)
draw.rectangle([0, 0, 239, 27], fill=(0, 0, 0))

# Top card (y=37..92, h=55, r=27)
draw.rounded_rectangle([6, 37, 234, 92], radius=27, fill=(23, 23, 23), outline=(45, 45, 45))
# Text "LAT: 22.5726"
# Blue snap button at (200, 64), radius 15
draw.ellipse([200 - 15, 64 - 15, 200 + 15, 64 + 15], fill=(50, 107, 249), outline=(80, 140, 255))
# Reticle
draw.line([(200, 55), (200, 57)], fill=(255, 255, 255), width=2)
draw.line([(200, 71), (200, 73)], fill=(255, 255, 255), width=2)
draw.line([(191, 64), (193, 64)], fill=(255, 255, 255), width=2)
draw.line([(207, 64), (209, 64)], fill=(255, 255, 255), width=2)
draw.ellipse([200 - 6, 64 - 6, 200 + 6, 64 + 6], outline=(255, 255, 255), width=2)
draw.ellipse([200 - 2, 64 - 2, 200 + 2, 64 + 2], fill=(255, 255, 255))

# Row 1 (y=101..156, h=55, r=27)
draw.rounded_rectangle([6, 101, 234, 156], radius=27, fill=(23, 23, 23), outline=(45, 45, 45))

# Row 2 (y=166..221, h=55, r=27)
draw.rounded_rectangle([6, 166, 234, 221], radius=27, fill=(23, 23, 23), outline=(45, 45, 45))

# Row 3 (y=230..285, h=55, r=27)
draw.rounded_rectangle([6, 230, 234, 285], radius=27, fill=(23, 23, 23), outline=(45, 45, 45))
# Red backspace button at (200, 257), radius 22
draw.ellipse([200 - 22, 257 - 22, 200 + 22, 257 + 22], fill=(139, 0, 0))
# White left arrow
draw.line([(194, 257), (206, 257)], fill=(255, 255, 255), width=2)
draw.line([(194, 257), (198, 253)], fill=(255, 255, 255), width=2)
draw.line([(194, 257), (198, 261)], fill=(255, 255, 255), width=2)

im.save('tools/test_keypad_sim.png')
print("Generated tools/test_keypad_sim.png")
