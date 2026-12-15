import os
from selenium import webdriver
from selenium.webdriver.chrome.options import Options
from PIL import Image

html_content = """<!DOCTYPE html>
<html>
<body style="margin:0; background:black; display:flex; align-items:center; justify-content:center; height:100vh;">
<div id="svg-container" style="width:144px; height:144px;">
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" width="144" height="144" fill="white">
<path d="M7,23L9.8,8.9L8,9.6V13H6V8.3l5.05-2.15Q11.4,6 11.79,5.97t0.74,0.1t0.66,0.35T13.7,7l1,1.6q0.65,1.05 1.76,1.72T19,11v2q-1.75,0-3.13-0.73t-2.35-1.85L12.9,13.5l2.1,2V23H13V16.5l-2.1-1.6L9.1,23H7ZM12.09,4.91Q11.5,4.32 11.5,3.5q0-0.83 0.59-1.41T13.5,1.5t1.41,0.59T15.5,3.5q0,0.82-0.59,1.41T13.5,5.5T12.09,4.91Z"/>
</svg>
</div>
</body>
</html>
"""

html_path = os.path.abspath("tools/test_walk.html")
with open(html_path, "w") as f:
    f.write(html_content)

opt = Options()
opt.add_argument("--headless")
opt.add_argument("--window-size=400,400")
driver = webdriver.Chrome(options=opt)
driver.get(f"file:///{html_path}")
el = driver.find_element("id", "svg-container")
el.screenshot("tools/user_walk_selenium.png")
driver.quit()
print("Rendered tools/user_walk_selenium.png successfully!")
