import os
import io
from selenium import webdriver
from selenium.webdriver.edge.options import Options
from PIL import Image

svg_speedometer = '''<svg width="300" height="300" viewBox="0 0 30 30" fill="none" xmlns="http://www.w3.org/2000/svg">
<path d="M15 20.1094C15.7917 20.099 16.375 19.8125 16.75 19.25L23.75 8.75L13.25 15.75C12.6875 16.125 12.3906 16.6979 12.3594 17.4688C12.3281 18.2396 12.5625 18.875 13.0625 19.375C13.5625 19.875 14.2083 20.1198 15 20.1094ZM15 5C16.2292 5 17.4115 5.17187 18.5469 5.51562C19.6823 5.85938 20.75 6.375 21.75 7.0625L19.375 8.5625C18.6875 8.20833 17.974 7.94271 17.2344 7.76562C16.4948 7.58854 15.75 7.5 15 7.5C12.2292 7.5 9.86979 8.47396 7.92188 10.4219C5.97396 12.3698 5 14.7292 5 17.5C5 18.375 5.11979 19.2396 5.35938 20.0938C5.59896 20.9479 5.9375 21.75 6.375 22.5H23.625C24.1042 21.7083 24.4531 20.8854 24.6719 20.0313C24.8906 19.1771 25 18.2917 25 17.375C25 16.625 24.9115 15.8958 24.7344 15.1875C24.5573 14.4792 24.2917 13.7917 23.9375 13.125L25.4375 10.75C26.0625 11.7292 26.5573 12.7708 26.9219 13.875C27.2865 14.9792 27.4792 16.125 27.5 17.3125C27.5208 18.5 27.3854 19.6354 27.0938 20.7188C26.8021 21.8021 26.375 22.8333 25.8125 23.8125C25.5833 24.1875 25.2708 24.4792 24.875 24.6875C24.4792 24.8958 24.0625 25 23.625 25H6.375C5.9375 25 5.52083 24.8958 5.125 24.6875C4.72917 24.4792 4.41667 24.1875 4.1875 23.8125C3.64583 22.875 3.22917 21.8802 2.9375 20.8281C2.64583 19.776 2.5 18.6667 2.5 17.5C2.5 15.7708 2.82812 14.151 3.48438 12.6406C4.14063 11.1302 5.03646 9.80729 6.17188 8.67188C7.30729 7.53646 8.63542 6.64063 10.1562 5.98438C11.6771 5.32812 13.2917 5 15 5Z" fill="white"/>
</svg>'''

svg_strava = '''<svg width="210" height="310" viewBox="0 0 21 31" fill="none" xmlns="http://www.w3.org/2000/svg">
<path d="M8.63492 0L0 19H5.12698L8.63492 11.4603L11.873 19H17L8.63492 0Z" fill="white"/>
<path d="M14.3968 31L21 19L17.0794 19L14.3968 23.7619L11.9206 19L8 19L14.3968 31Z" fill="white"/>
</svg>'''

def rasterize(svg_str, filename, out_w, out_h, render_w=300, render_h=300):
    html_content = f'''<!DOCTYPE html>
<html>
<head>
<style>
* {{ margin: 0; padding: 0; box-sizing: border-box; }}
html, body {{ background: black; width: {render_w}px; height: {render_h}px; overflow: hidden; }}
svg {{ width: {render_w}px; height: {render_h}px; display: block; }}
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
    options.add_argument('--window-size=1000,1000')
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

d_speed, img_speed = rasterize(svg_speedometer, "speedometer_30", 30, 30, 300, 300)
d_strava, img_strava = rasterize(svg_strava, "strava_21_31", 21, 31, 210, 310)

def format_c_array(name, data, w, h):
    s = f"// {name}: {w}x{h} ({len(data)} bytes)\n"
    s += f"static const uint8_t {name}Mask[{len(data)}] = {{\n"
    for r in range(h):
        row = data[r*w : (r+1)*w]
        s += "  " + ", ".join(f"{v:3d}" for v in row) + ",\n"
    s += "};\n"
    return s

with open("tools/generated_icon_masks.txt", "w") as f:
    f.write(format_c_array("speedometerIcon", d_speed, 30, 30))
    f.write("\n")
    f.write(format_c_array("stravaIcon", d_strava, 21, 31))

print("Done! Masks saved to tools/generated_icon_masks.txt")
