from PIL import Image

for idx in range(4):
    f = Image.open(f'tools/figma_frame_{idx}.png')
    print(f"\n--- FRAME {idx} ---")
    # Header:
    # check bike icon and text
    # scan y=30..60 at x=20..80
    # Let's find vertical segments of cards along x=60 (left col) and x=180 (right col)
    for col_name, x in [("Left col", 60), ("Right col", 180), ("Center", 120)]:
        in_card = False
        card_start = 0
        for y in range(30, 310):
            p = f.getpixel((x, y))[:3]
            is_c = sum(p) > 25 and not (p[0] > 200 and p[1] > 200 and p[2] > 200) # dark card or colored button
            # But wait: Strava button is orange (252, 82, 0), HR graph fill is dark red (70, 20, 25), Speed graph is dark teal
            if is_c and not in_card:
                in_card = True
                card_start = y
            elif not is_c and in_card:
                in_card = False
                if y - card_start > 8:
                    mid_y = (card_start + y) // 2
                    col_sample = f.getpixel((x, mid_y))[:3]
                    print(f"  {col_name} (x={x}): Y [{card_start}, {y}] H={y-card_start} | sample={col_sample}")
        if in_card and 310 - card_start > 8:
            mid_y = (card_start + 310) // 2
            col_sample = f.getpixel((x, mid_y))[:3]
            print(f"  {col_name} (x={x}): Y [{card_start}, 310] H={310-card_start} | sample={col_sample}")
