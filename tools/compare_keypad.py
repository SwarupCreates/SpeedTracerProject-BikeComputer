from PIL import Image

f_figma = Image.open('tools/map_lat_240.png')
f_sim = Image.open('tools/test_keypad_sim.png')

comp = Image.new('RGB', (480, 320))
comp.paste(f_figma, (0, 0))
comp.paste(f_sim, (240, 0))
comp.save('tools/keypad_comparison.png')
print("Saved tools/keypad_comparison.png")
