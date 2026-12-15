from PIL import Image

im = Image.open('tools/binary_traces.png')
w, h = im.size
pixels = im.load()

pads = {
    'BMP_Vi': (529, 217),
    'BMP_V': (529, 251),
    'BMP_G': (527, 285),
    'BMP_SCK': (529, 319),
    'BMP_SDO': (527, 352),
    'BMP_SDI': (529, 386),
    'BMP_CS': (527, 421),
    'BMP_INT': (528, 456),
    'GPS_G': (178, 532),
    'GPS_V': (217, 532),
    'GPS_T': (256, 531),
    'GPS_R': (295, 531),
    'GPS_L': (334, 532),
    'GPS_A': (371, 535),
    'BOT_G': (413, 701),
    'BOT_V': (452, 701),
    'BOT_T': (491, 701),
    'BOT_R': (530, 701),
    'BOT_L': (569, 701),
    'BOT_A': (608, 701)
}

comp_id = {}
visited_global = set()

for name, (px, py) in pads.items():
    if (px, py) in visited_global:
        continue
    queue = [(px, py)]
    current_visited = set([(px, py)])
    visited_global.add((px, py))
    while queue:
        cx, cy = queue.pop(0)
        for dx, dy in [(-1,0), (1,0), (0,-1), (0,1)]:
            nx, ny = cx + dx, cy + dy
            if 0 <= nx < w and 0 <= ny < h and (nx, ny) not in visited_global:
                if pixels[nx, ny] == 255:
                    visited_global.add((nx, ny))
                    current_visited.add((nx, ny))
                    queue.append((nx, ny))
    for p_name, (ox, oy) in pads.items():
        found = False
        for ddx in range(-5, 6):
            for ddy in range(-5, 6):
                if (ox+ddx, oy+ddy) in current_visited:
                    found = True
                    break
            if found: break
        if found:
            comp_id[p_name] = name

groups = {}
for p_name, cid in comp_id.items():
    groups.setdefault(cid, []).append(p_name)

for cid, members in groups.items():
    print(cid + ' connected to: ' + ', '.join(members))
