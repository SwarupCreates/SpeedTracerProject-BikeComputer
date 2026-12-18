import os, sys
from PIL import Image

# We have svg_{name}_48.png which is 48x48 with black background.
# In 48x48:
# The SVG is 12x12 viewBox.
# So each unit in SVG is 4.0 pixels in the 48x48 image!
# y in SVG is from 3.0 to 9.0 -> in 48x48 image, y is from 3.0 * 4 = 12.0 to 9.0 * 4 = 36.0! (Height = 24 pixels)
# x in SVG is from 0.5 to 11.5 -> in 48x48 image, x is from 0.5 * 4 = 2.0 to 11.5 * 4 = 46.0! (Width = 44 pixels)

names = ['android_4', 'android_3', 'android_2', 'android_1', 'charge', 'alert']

for name in names:
    im = Image.open(f'tools/svg_{name}_48.png').convert('L')
    # Crop the active region: y from 12 to 36 (24 px high), x from 0 to 48 (or x from 2 to 46)
    # If we crop y from 12 to 36: height is 24.
    # If we resize 24 high down to 12 high (factor of 2), and width 48 down to 24 (factor of 2),
    # then x is 24 wide, y is 12 high!
    # Let's crop y from 12 to 36 and x from 0 to 48:
    crop = im.crop((0, 12, 48, 36))
    # Downsample with high quality Lanczos to 24x12:
    small = crop.resize((24, 12), Image.Resampling.LANCZOS)
    small.save(f'tools/mask_{name}_24x12.png')

print("Generated 24x12 masks!")
