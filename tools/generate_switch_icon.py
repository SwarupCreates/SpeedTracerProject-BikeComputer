import os
import io
from selenium import webdriver
from selenium.webdriver.edge.options import Options
from PIL import Image

svg = '''<svg width="240" height="240" viewBox="0 0 30 30" fill="none" xmlns="http://www.w3.org/2000/svg">
<path d="M8.75 25L2.5 18.75L8.75 12.5L10.5 14.2812L7.28125 17.5H16.25V20H7.28125L10.5 23.2188L8.75 25ZM21.25 17.5L19.5 15.7188L22.7188 12.5H13.75V10H22.7188L19.5 6.78125L21.25 5L27.5 11.25L21.25 17.5Z" fill="white"/>
</svg>'''

html = f'''<!DOCTYPE html><html><head><style>
* {{ margin:0; padding:0; box-sizing:border-box; }}
body {{ background:black; width:240px; height:240px; overflow:hidden; }}
svg {{ width:240px; height:240px; display:block; }}
</style></head><body>{svg}</body></html>'''

with open('tools/switch_icon.html', 'w', encoding='utf-8') as f:
    f.write(html)

options = Options()
options.add_argument('--headless')
options.add_argument('--window-size=400,400')
driver = webdriver.Edge(options=options)
driver.get(f'file:///{os.path.abspath("tools/switch_icon.html").replace(os.sep, "/")}')
el = driver.find_element('tag name', 'svg')
png_bytes = el.screenshot_as_png
driver.quit()

im = Image.open(io.BytesIO(png_bytes)).convert('L')
res30 = im.resize((30, 30), Image.Resampling.LANCZOS)
res30.save('tools/mask_switch_30.png')

print('Switch icon 30x30 ASCII:')
for y in range(0, 30, 2):
    row = ''.join('#' if res30.getpixel((x, y)) > 80 else '.' for x in range(0, 30, 2))
    print(row)
print('Done!')
