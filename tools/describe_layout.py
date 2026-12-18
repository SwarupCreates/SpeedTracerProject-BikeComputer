from PIL import Image

def describe_layout(crop_name):
    im = Image.open(crop_name)
    w, h = im.size
    print(f"\nLayout of {crop_name}:")
    # For each row of 5 pixels, print average brightness
    for y in range(0, h, 4):
        line = ""
        for x in range(0, w, 3):
            p = im.getpixel((x, y))[:3]
            # determine type: bg (dark ~23), text (white > 180), or colored
            if p[0] > 180 and p[1] > 180 and p[2] > 180:
                line += "#"
            elif sum(p) > 100:
                line += "+"
            elif sum(p) > 40:
                line += "."
            else:
                line += " "
        print(f"{y:2d}: {line}")

describe_layout("tools/crop_speed_card.png")
describe_layout("tools/crop_hr_card.png")
describe_layout("tools/crop_elev_card.png")
describe_layout("tools/crop_cal_card.png")
describe_layout("tools/crop_dist_card.png")
describe_layout("tools/crop_dur_card.png")
describe_layout("tools/crop_strava_btn.png")
