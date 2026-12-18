from PIL import Image

sun = Image.open('tools/weather_sun.png').convert('RGBA')
cloud = Image.open('tools/weather_cloud.png').convert('RGBA')

# Create a 40x40 composite on sky blue circle (app icon)
# Sky blue: #009FFF -> RGB(0, 159, 255)
# Sun: #FFC014 -> RGB(255, 192, 20)
# Cloud: #FFFFFF -> RGB(255, 255, 255)

sun40 = sun.resize((40, 40), Image.Resampling.LANCZOS)
cloud40 = cloud.resize((40, 40), Image.Resampling.LANCZOS)

# Create preview image
preview = Image.new('RGBA', (120, 120), (0, 0, 0, 0))

# Draw 48px circle (diameter 48, radius 24)
from PIL import ImageDraw
draw = ImageDraw.Draw(preview)
draw.ellipse((10, 10, 110, 110), fill=(0, 159, 255))

# Draw sun in #FFC014
sun_layer = Image.new('RGBA', (40, 40), (255, 192, 20, 0))
for y in range(40):
    for x in range(40):
        a = sun40.getpixel((x, y))[3]
        sun_layer.putpixel((x, y), (255, 192, 20, a))

# Draw cloud in #FFFFFF
cloud_layer = Image.new('RGBA', (40, 40), (255, 255, 255, 0))
for y in range(40):
    for x in range(40):
        a = cloud40.getpixel((x, y))[3]
        cloud_layer.putpixel((x, y), (255, 255, 255, a))

# Composite icon
icon_comp = Image.new('RGBA', (40, 40), (0, 0, 0, 0))
icon_comp = Image.alpha_composite(icon_comp, sun_layer)
icon_comp = Image.alpha_composite(icon_comp, cloud_layer)

# Scale up icon to 64x64 inside 100px circle for preview
icon_large = icon_comp.resize((64, 64), Image.Resampling.NEAREST)
preview.paste(icon_large, (28, 28), icon_large)

preview.save('tools/test_weather_app_icon_preview.png')
print("Saved tools/test_weather_app_icon_preview.png successfully!")
