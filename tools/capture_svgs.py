import os, sys
sys.path.append(os.path.abspath('.'))
from selenium import webdriver
from selenium.webdriver.edge.options import Options
from PIL import Image

# Read the svgs from tools/render_battery_svgs.py
from tools.render_battery_svgs import svgs

# Render an HTML page with each SVG at scale 4x (48x48)
html = """<!DOCTYPE html>
<html>
<head>
<style>
body { background: #000; margin: 0; padding: 0; }
.box { width: 48px; height: 48px; display: inline-block; margin: 10px; background: #000; }
svg { width: 48px; height: 48px; }
</style>
</head>
<body>
"""

for name in ['android_4', 'android_1', 'android_2', 'android_3', 'charge', 'alert']:
    # Replace fill with pure white #FFFFFF
    s = svgs[name].replace('#F0F0F0', '#FFFFFF').replace('<rect width="12" height="12" fill="#222"/>', '')
    html += f'<div class="box" id="{name}">{s}</div>'

html += "</body></html>"

with open("tools/battery_scale4x.html", "w") as f:
    f.write(html)

options = Options()
options.add_argument('--headless')
driver = webdriver.Edge(options=options)
driver.get('file:///' + os.path.abspath('tools/battery_scale4x.html').replace('\\', '/'))

for name in ['android_4', 'android_1', 'android_2', 'android_3', 'charge', 'alert']:
    elem = driver.find_element("id", name)
    elem.screenshot(f'tools/svg_{name}_48.png')

driver.quit()
print("Saved 48x48 rendered SVG screenshots!")
