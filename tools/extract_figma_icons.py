from PIL import Image

screen = Image.open("tools/frame_7c7_screen.png")
w, h = screen.size
print(f"Frame 7c7 screen size: {w}x{h}")

# The screen has 7 apps arranged in 2 columns:
# Row 0: Maps (col 0), Compass (col 1)
# Row 1: My Activities (col 0), Past Routes (col 1)
# Row 2: Settings (col 0), Activity Settings (col 1)
# Row 3: My Files (col 0)

# Let's locate each circle precisely by finding its centroid of colored pixels
for r in range(4):
    for c in range(2):
        if r == 3 and c == 1: continue # only 7 apps
        # search region
        x_min = 40 + c * 300
        x_max = x_min + 280
        y_min = 120 + r * 280
        y_max = y_min + 300
        
        # find centroid of colored pixels (non-black)
        cx_tot, cy_tot, cnt = 0, 0, 0
        for y in range(max(0, y_min), min(h, y_max)):
            for x in range(max(0, x_min), min(w, x_max)):
                p = screen.getpixel((x, y))[:3]
                # circle color (saturation > 20 and brightness > 50)
                if sum(p) > 80 and (max(p) - min(p) > 20):
                    cx_tot += x
                    cy_tot += y
                    cnt += 1
        if cnt > 1000:
            cx = cx_tot // cnt
            cy = cy_tot // cnt
            print(f"App (row={r}, col={c}): Center at ({cx}, {cy}), area={cnt}")
            # crop circle box
            crop_r = 110
            circle_crop = screen.crop((cx - crop_r, cy - crop_r, cx + crop_r, cy + crop_r))
            circle_crop.save(f"tools/app_{r}_{c}.png")
