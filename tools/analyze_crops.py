from PIL import Image

def analyze_crop(filename):
    im = Image.open(filename)
    w, h = im.size
    print(f"\nAnalyzing {filename} ({w}x{h}):")
    # find non-background pixels
    # background is dark around (23, 23, 23)
    bg = im.getpixel((w//2, h-5))[:3]
    colors = {}
    for y in range(h):
        for x in range(w):
            p = im.getpixel((x, y))[:3]
            dist = sum(abs(p[i] - bg[i]) for i in range(3))
            if dist > 60:
                # bucket colors
                key = (p[0]//32*32, p[1]//32*32, p[2]//32*32)
                colors[key] = colors.get(key, 0) + 1
    # print prominent non-bg colors
    sorted_cols = sorted(colors.items(), key=lambda x: x[1], reverse=True)[:5]
    for c, cnt in sorted_cols:
        print(f"  Color ~{c}: {cnt} px")

analyze_crop("tools/crop_speed_card.png")
analyze_crop("tools/crop_hr_card.png")
analyze_crop("tools/crop_elev_card.png")
analyze_crop("tools/crop_cal_card.png")
analyze_crop("tools/crop_dist_card.png")
analyze_crop("tools/crop_dur_card.png")
analyze_crop("tools/crop_hr_graph.png")
analyze_crop("tools/crop_spd_graph.png")
analyze_crop("tools/crop_strava_btn.png")
