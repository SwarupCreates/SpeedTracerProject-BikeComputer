from PIL import Image

f_crop = Image.open('tools/puck_crop.png')
f_gen = Image.open('tools/test_self_loc_strip.png').crop((120, 0, 160, 40))

# compare sizes and visual appearance
print("Crop size:", f_crop.size, "Gen size:", f_gen.size)
# save side-by-side
comp = Image.new('RGB', (80, 40), (20, 20, 20))
comp.paste(f_crop, (0, 0))
comp.paste(f_gen, (40, 0))
comp.save('tools/puck_side_by_side.png')
print("Saved tools/puck_side_by_side.png")
