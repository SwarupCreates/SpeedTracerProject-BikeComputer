from PIL import Image

def inspect_graph(crop_name):
    im = Image.open(crop_name)
    w, h = im.size
    print(f"\n--- {crop_name} ({w}x{h}) ---")
    # Header: find icon and text in y=0..30
    for y in range(4, 30, 2):
        row_str = ""
        for x in range(4, w - 4, 3):
            p = im.getpixel((x, y))[:3]
            if p[0] > 180 and p[1] > 180 and p[2] > 180: row_str += "#" # white text
            elif sum(p) > 100: row_str += "+" # icon or border
            elif sum(p) > 40: row_str += "." # bg card
            else: row_str += " "
        print(f"{y:2d}: {row_str}")

inspect_graph("tools/crop_hr_graph.png")
inspect_graph("tools/crop_spd_graph.png")
