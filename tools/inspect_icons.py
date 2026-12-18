import os
from PIL import Image, ImageDraw

# Let's inspect the crops from the user Figma frames or rasterize the SVGs
# In tools/, we already have cropped images of the buttons:
# tools/dest_pin_crop.png, tools/dest_self_crop.png, tools/search_btn_test.png, etc.

crops = [f for f in os.listdir('tools') if 'crop' in f or 'btn' in f or 'icon' in f]
print("Matching files in tools:", crops[:30])
