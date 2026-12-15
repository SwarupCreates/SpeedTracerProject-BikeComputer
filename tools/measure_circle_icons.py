from PIL import Image

for name in ['compass', 'minus', 'plus', 'search', 'snap']:
    im = Image.open(f'tools/btn_{name}_crop.png')
    w, h = im.size
    print(f"=== {name} ({w}x{h}) ===")
    # Find circle center
    # In 120x120, let's find pixels belonging to the circle
    circle_pts = []
    icon_pts = []
    for y in range(h):
        for x in range(w):
            p = im.getpixel((x, y))[:3]
            if name == 'snap':
                if p[2] > 180 and p[0] < 100: # blue circle
                    circle_pts.append((x, y))
                elif sum(p) > 600: # white reticle
                    icon_pts.append((x, y))
            elif name == 'compass':
                if sum(p) > 650: # white circle
                    circle_pts.append((x, y))
                elif p[0] > 180 and p[1] < 100: # red needle
                    icon_pts.append((x, y))
            elif name in ['plus', 'minus', 'search']:
                if sum(p) > 150 and sum(p) < 400: # grey circle
                    circle_pts.append((x, y))
                elif sum(p) >= 400: # light grey icon
                    icon_pts.append((x, y))
    
    if circle_pts:
        c_xs = [p[0] for p in circle_pts]
        c_ys = [p[1] for p in circle_pts]
        print(f"  Circle: X [{min(c_xs)}, {max(c_xs)}] Y [{min(c_ys)}, {max(c_ys)}] Center: ({(min(c_xs)+max(c_xs))/2}, {(min(c_ys)+max(c_ys))/2}) Diameter: {max(c_xs)-min(c_xs)+1}")
    if icon_pts:
        i_xs = [p[0] for p in icon_pts]
        i_ys = [p[1] for p in icon_pts]
        print(f"  Icon:   X [{min(i_xs)}, {max(i_xs)}] Y [{min(i_ys)}, {max(i_ys)}] Center: ({(min(i_xs)+max(i_xs))/2}, {(min(i_ys)+max(i_ys))/2}) Size: {max(i_xs)-min(i_xs)+1}x{max(i_ys)-min(i_ys)+1}")
