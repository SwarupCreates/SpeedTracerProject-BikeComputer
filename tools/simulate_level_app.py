import os
import math
from PIL import Image, ImageDraw, ImageFont

def render_level_screen(pitch_deg, roll_deg, grade_pct, filename):
    im = Image.new('RGB', (240, 320), (0, 0, 0))
    draw = ImageDraw.Draw(im)

    # Status bar (y = 0..28)
    draw.rectangle([0, 0, 240, 28], fill=(0, 0, 0))
    # Time
    draw.text((12, 6), "05:15 AM", fill=(255, 255, 255))
    draw.text((188, 6), "76%", fill=(255, 255, 255))

    cx = 120
    cy = 133
    rOuter = 89

    # Dial circle
    draw.ellipse([cx - rOuter, cy - rOuter, cx + rOuter, cy + rOuter], outline=(255, 255, 255), width=2)

    # Subtle concentric guide rings
    draw.ellipse([cx - 60, cy - 60, cx + 60, cy + 60], outline=(60, 60, 60), width=1)
    draw.ellipse([cx - 32, cy - 32, cx + 32, cy + 32], outline=(60, 60, 60), width=1)

    # Check if level
    total_tilt = math.sqrt(pitch_deg**2 + roll_deg**2)
    is_level = total_tilt <= 0.75

    reticle_color = (255, 0, 0) if is_level else (120, 120, 120)
    disc_color = (60, 0, 0) if is_level else (30, 30, 30)

    # Center target circle (r = 14)
    draw.ellipse([cx - 14, cy - 14, cx + 14, cy + 14], fill=disc_color, outline=reticle_color, width=1)

    # Crosshairs (+), 40px length
    draw.line([cx - 20, cy, cx + 20, cy], fill=reticle_color, width=1)
    draw.line([cx, cy - 20, cx, cy + 20], fill=reticle_color, width=1)

    # Bubble physics
    rBubble = 10
    maxDisp = rOuter - rBubble - 3
    pxPerDeg = maxDisp / 14.0

    if is_level:
        bx = cx
        by = cy
    else:
        dx = -roll_deg * pxPerDeg
        dy = -pitch_deg * pxPerDeg
        dist = math.hypot(dx, dy)
        if dist > maxDisp:
            dx = (dx / dist) * maxDisp
            dy = (dy / dist) * maxDisp
        bx = cx + dx
        by = cy + dy

    # Draw bubble
    if is_level:
        draw.ellipse([bx - rBubble, by - rBubble, bx + rBubble, by + rBubble], fill=(255, 0, 0), outline=(255, 255, 255), width=1)
        # Specular reflection
        draw.ellipse([bx - 4, by - 4, bx - 1, by - 1], fill=(255, 255, 255))
    else:
        draw.ellipse([bx - rBubble, by - rBubble, bx + rBubble, by + rBubble], fill=(255, 255, 255), outline=(180, 180, 180), width=1)
        draw.ellipse([bx - 4, by - 4, bx - 1, by - 1], fill=(120, 120, 120))

    # Big Numerics at y = 241
    try:
        font_large = ImageFont.truetype("arial.ttf", 26)
        font_sub = ImageFont.truetype("arial.ttf", 10)
    except:
        font_large = ImageFont.load_default()
        font_sub = ImageFont.load_default()

    if is_level:
        deg_str = "0.0"
        pct_str = "0%"
        num_color = (255, 0, 0)
    else:
        sign = "+" if pitch_deg > 0.05 else ("-" if pitch_deg < -0.05 else "")
        deg_str = f"{sign}{abs(pitch_deg):.1f}"
        pct_sign = "+" if grade_pct > 0.5 else ("-" if grade_pct < -0.5 else "")
        pct_str = f"{pct_sign}{int(round(abs(grade_pct)))}%"
        num_color = (255, 255, 255)

    # Sub labels
    draw.text((60, 226), "PITCH", fill=(120, 120, 120), font=font_sub)
    draw.text((150, 226), "GRADE", fill=(120, 120, 120), font=font_sub)

    # Numerics
    draw.text((45, 241), deg_str, fill=num_color, font=font_large)
    # Degree symbol
    deg_sym_x = 45 + 50
    deg_sym_y = 246
    draw.ellipse([deg_sym_x, deg_sym_y, deg_sym_x + 6, deg_sym_y + 6], outline=num_color, width=1)

    draw.text((140, 241), pct_str, fill=num_color, font=font_large)

    # Bottom navbar (y = 290..320)
    draw.rectangle([0, 290, 240, 320], fill=(0, 0, 0))
    # Icons: <, O, >
    draw.text((42, 296), "<", fill=(255, 255, 255), font=font_large)
    draw.ellipse([115, 298, 125, 308], outline=(255, 255, 255), width=2)
    draw.text((182, 296), ">", fill=(255, 255, 255), font=font_large)

    im.save(filename)
    print(f"Saved {filename}")

render_level_screen(0.0, 0.0, 0.0, "tools/sim_level_mode_0deg.png")
render_level_screen(3.2, -4.5, 6.0, "tools/sim_level_mode_tilted.png")
