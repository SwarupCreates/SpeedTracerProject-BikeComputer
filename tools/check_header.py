from PIL import Image

for idx in range(4):
    f = Image.open(f'tools/figma_frame_{idx}.png')
    # check if "Evening Ride" is present at y=36..55
    # sample pixel at (68, 42)
    p = f.getpixel((68, 42))[:3]
    print(f"Frame {idx} at (68, 42): {p}")
