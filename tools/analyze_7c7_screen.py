from PIL import Image

screen = Image.open("tools/frame_7c7_screen.png")
w, h = screen.size
print(f"Screen size: {w}x{h}")

# Find prominent colorful regions (circles/buttons)
colors = {}
for y in range(0, h, 8):
    for x in range(0, w, 8):
        p = screen.getpixel((x, y))[:3]
        if sum(p) > 60: # not black
            key = (p[0]//32*32, p[1]//32*32, p[2]//32*32)
            colors[key] = colors.get(key, 0) + 1

for c, count in sorted(colors.items(), key=lambda x: x[1], reverse=True)[:10]:
    print(f"Color ~{c}: {count}")

# Let's inspect rows to find the circles/icons
for y in range(50, h - 50, 40):
    row_pixels = [screen.getpixel((x, y))[:3] for x in range(0, w, 10)]
    has_color = any(sum(p) > 100 for p in row_pixels)
    if has_color:
        print(f"y={y}: has colored elements")
