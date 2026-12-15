from PIL import Image

f_exact = Image.open('tools/exact_dest_pin.png').resize((28, 35), Image.Resampling.LANCZOS)
f_geom = Image.open('tools/test_dest_pin_geom.png').crop((50-14, 75-35, 50+14, 75))

comp = Image.new('RGB', (60, 40), (20, 20, 20))
comp.paste(f_exact, (2, 2))
comp.paste(f_geom, (32, 2))
comp.save('tools/dest_pin_comparison.png')
print("Saved tools/dest_pin_comparison.png")
