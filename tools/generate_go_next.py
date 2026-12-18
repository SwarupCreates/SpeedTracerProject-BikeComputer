import os
import io
from selenium import webdriver
from selenium.webdriver.edge.options import Options
from PIL import Image

svg_gonext = '''<svg width="240" height="240" viewBox="0 0 12 12" style="width: 240px; height: 240px; display: block;" fill="none" xmlns="http://www.w3.org/2000/svg">
<path id="arrow_forward_ios" d="M4.0125 11L3.125 10.1125L7.2375 6L3.125 1.8875L4.0125 1L9.0125 6L4.0125 11Z" fill="white"/>
</svg>'''

def rasterize(svg_str, filename, out_w, out_h):
    html_content = f'''<!DOCTYPE html>
<html>
<head>
<style>
* {{ margin: 0; padding: 0; box-sizing: border-box; }}
html, body {{ background: black; width: 240px; height: 240px; overflow: hidden; }}
svg {{ width: 240px; height: 240px; display: block; }}
</style>
</head>
<body>
{svg_str}
</body>
</html>'''
    html_file = os.path.abspath(f"tools/{filename}.html")
    with open(html_file, "w", encoding="utf-8") as f:
        f.write(html_content)
    
    options = Options()
    options.add_argument('--headless')
    options.add_argument('--window-size=800,800')
    options.add_argument('--force-device-scale-factor=1')
    driver = webdriver.Edge(options=options)
    driver.get(f"file:///{html_file.replace(os.sep, '/')}")
    el = driver.find_element('tag name', 'svg')
    png_bytes = el.screenshot_as_png
    driver.quit()
    
    img = Image.open(io.BytesIO(png_bytes)).convert('L')
    res = img.resize((out_w, out_h), Image.Resampling.LANCZOS)
    res.save(f"tools/{filename}.png")
    
    data = [int(res.getpixel((x, y))) for y in range(out_h) for x in range(out_w)]
    return data, res

d16, img16 = rasterize(svg_gonext, "go_next_16", 16, 16)
d36, img36 = rasterize(svg_gonext, "go_next_36", 36, 36)

print("// 16x16 ASCII preview:")
for y in range(16):
    print("".join("#" if img16.getpixel((x, y)) > 80 else "." for x in range(16)))

print("\n// 36x36 ASCII preview:")
for y in range(0, 36, 2):
    print("".join("#" if img36.getpixel((x, y)) > 80 else "." for x in range(0, 36, 2)))

with open("tools/go_next_masks.txt", "w") as out:
    out.write(f"static const uint8_t goNextIconMask[{len(d16)}] = {{\n")
    for i in range(0, len(d16), 16):
        out.write("  " + ", ".join(f"{x:3d}" for x in d16[i:i+16]) + ",\n")
    out.write("};\n\n")

    out.write(f"static const uint8_t goNextIconLargeMask[{len(d36)}] = {{\n")
    for i in range(0, len(d36), 18):
        out.write("  " + ", ".join(f"{x:3d}" for x in d36[i:i+18]) + ",\n")
    out.write("};\n")

print("\nSaved masks to tools/go_next_masks.txt")
