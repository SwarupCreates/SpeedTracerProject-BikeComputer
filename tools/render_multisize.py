import os
from selenium import webdriver
from selenium.webdriver.edge.options import Options
from PIL import Image

svg_content = open('tools/gradient_icon.svg', 'r').read()
svg_white = svg_content.replace('fill="#e3e3e3"', 'fill="#FFFFFF"')

html = f"""<!DOCTYPE html>
<html>
<head>
<style>
body {{ background: #000; margin: 0; padding: 0; }}
#icon {{ width: 240px; height: 240px; display: inline-block; background: #000; }}
svg {{ width: 240px; height: 240px; }}
</style>
</head>
<body>
<div id="icon">{svg_white}</div>
</body></html>"""

with open('tools/gradient_icon_large.html', 'w') as f:
    f.write(html)

options = Options()
options.add_argument('--headless')
driver = webdriver.Edge(options=options)
driver.get('file:///' + os.path.abspath('tools/gradient_icon_large.html').replace('\\', '/'))
elem = driver.find_element('id', 'icon')
elem.screenshot('tools/gradient_icon_240.png')
driver.quit()

im240 = Image.open('tools/gradient_icon_240.png').convert('L')
im24 = im240.resize((24, 24), Image.Resampling.LANCZOS)
im24.save('tools/gradient_icon_24.png')

im16 = im240.resize((16, 16), Image.Resampling.LANCZOS)
im16.save('tools/gradient_icon_16.png')

print('Generated 24x24 and 16x16 icon bitmaps!')
