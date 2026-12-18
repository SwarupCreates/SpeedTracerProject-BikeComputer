from PIL import Image

def ascii_icon(path, size=36):
    im = Image.open(path).convert('L')
    res = im.resize((size, size), Image.Resampling.LANCZOS)
    res.save(f"{path}_thumb_{size}.png")
    print(f"\nASCII preview of {path} at {size}x{size}:")
    for y in range(size):
        row = ""
        for x in range(size):
            p = res.getpixel((x, y))
            if p > 160: row += "#"
            elif p > 60: row += "+"
            elif p > 20: row += "."
            else: row += " "
        print(f"{y:2d}: {row}")

ascii_icon("tools/extracted_icon_maps.png", 36)
ascii_icon("tools/extracted_icon_compass.png", 36)
ascii_icon("tools/extracted_icon_activities.png", 36)
ascii_icon("tools/extracted_icon_routes.png", 36)
