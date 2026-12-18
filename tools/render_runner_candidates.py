import os
from selenium import webdriver
from selenium.webdriver.edge.options import Options
from PIL import Image

svgs = {
    'material_run': '<svg width="240" height="240" viewBox="0 0 24 24" fill="white"><path d="M13.49 5.48c1.1 0 2-.9 2-2s-.9-2-2-2-2 .9-2 2 .9 2 2 2zm-3.6 13.9l1-4.4 2.1 2v6h2v-7.5l-2.1-2 .6-3c1.3 1.5 3.3 2.5 5.5 2.5v-2c-1.9 0-3.5-1-4.3-2.4l-1-1.6c-.4-.6-1-1-1.7-1-.3 0-.5.1-.8.1l-5.2 2.2v4.7h2v-3.4l1.8-.8-1.6 8.1-4.9-1-.4 2 6.5 1.4z"/></svg>',
    'google_material_symbol': '<svg width="240" height="240" viewBox="0 0 24 24" fill="white"><path d="M13.5 5.5q-.825 0-1.412-.587Q11.5 4.325 11.5 3.5t.588-1.413Q12.675 1.5 13.5 1.5t1.413.587Q15.5 2.675 15.5 3.5t-.587 1.413Q14.325 5.5 13.5 5.5ZM6.575 22.3l.85-3.8 2.375 2.275V22.5h2v-3.25l-2.175-2.075.725-3.325q1.35 1.5 3.163 2.325Q15.325 17 17.5 17v-2q-1.7 0-3.15-.875T12.05 11.8l-.95-1.5q-.425-.675-1.125-1.037Q9.275 8.9 8.5 8.9q-.3 0-.587.05t-.588.175L2.5 11.25v4.5h2v-3.35l2.025-.85-1.7 8.35Z"/></svg>',
    'running_athletic': '<svg width="240" height="240" viewBox="0 0 24 24" fill="white"><path d="M13.5 1.5c-1.1 0-2 .9-2 2s.9 2 2 2 2-.9 2-2-.9-2-2-2zM9.8 8.9l-1.8.7V13H6V8.3l5.05-2.15c.35-.15.74-.18 1.1-.08.36.1.68.32.9.63l1.2 1.9c.7 1.1 1.8 1.8 3.1 1.9v2.2c-1.7 0-3.1-.7-4.1-1.9L12.4 13l1.8 1.8V22h-2.1v-5.8l-2.2-2-1.3 6.8L6.5 21l1.5-7.8 1.8-.7V8.9z"/></svg>'
}

options = Options()
options.add_argument('--headless')
driver = webdriver.Edge(options=options)

for name, s in svgs.items():
    html = f'<!DOCTYPE html><html><body style="background:#000;margin:0;padding:0"><div id="icon" style="width:240px;height:240px">{s}</div></body></html>'
    fpath = f'tools/test_{name}.html'
    open(fpath, 'w').write(html)
    driver.get('file:///' + os.path.abspath(fpath).replace('\\', '/'))
    elem = driver.find_element('id', 'icon')
    elem.screenshot(f'tools/test_{name}.png')

driver.quit()
print('Candidate screenshots generated!')
