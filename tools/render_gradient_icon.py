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
#icon {{ width: 96px; height: 96px; display: inline-block; background: #000; }}
svg {{ width: 96px; height: 96px; }}
</style>
</head>
<body>
<div id="icon">{svg_white}</div>
</body></html>"""

with open('tools/gradient_icon.html', 'w') as f:
    f.write(html)

options = Options()
options.add_argument('--headless')
driver = webdriver.Edge(options=options)
driver.get('file:///' + os.path.abspath('tools/gradient_icon.html').replace('\\', '/'))
elem = driver.find_element('id', 'icon')
elem.screenshot('tools/gradient_icon_96.png')
driver.quit()
print('Screenshot saved!')
