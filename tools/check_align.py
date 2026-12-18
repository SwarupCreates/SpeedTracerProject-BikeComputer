from PIL import Image

f_figma = Image.open('tools/map_main_240.png')
f_sim = Image.open('tools/test_screen1_composite.png')

# Let's check centers of each element in both
# Button 1 (+): (202, 59)
# Button 2 (-): (202, 96)
# Button 3 (Compass): (202, 131)
# Search: (38, 262)
# Snap: (202, 262)
# Puck: (120, 160)

for name, x, y in [('Plus', 202, 59), ('Minus', 202, 96), ('Compass', 202, 131), ('Search', 38, 262), ('Snap', 202, 262)]:
    p_fig = f_figma.getpixel((x, y))[:3]
    p_sim = f_sim.getpixel((x, y))[:3]
    print(f"{name} at ({x}, {y}): Figma={p_fig}, Sim={p_sim}")
