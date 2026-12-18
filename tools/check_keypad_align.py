from PIL import Image

f_figma = Image.open('tools/map_lat_240.png')
f_sim = Image.open('tools/test_keypad_sim.png')

# Top card snap button:
print("Figma snap button at (200, 64):", f_figma.getpixel((200, 64))[:3])
print("Sim snap button at (200, 64):", f_sim.getpixel((200, 64))[:3])

# Red backspace button:
print("Figma bksp button at (200, 257):", f_figma.getpixel((200, 257))[:3])
print("Sim bksp button at (200, 257):", f_sim.getpixel((200, 257))[:3])

# Check card backgrounds at (100, 64), (100, 128), (100, 193), (100, 257)
for y in [64, 128, 193, 257]:
    print(f"Y={y}: Figma={f_figma.getpixel((100, y))[:3]} | Sim={f_sim.getpixel((100, y))[:3]}")
