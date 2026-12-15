import subprocess, os
from PIL import Image

edge_path = r'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe'
tools_dir = os.path.abspath('tools')

for name in ['weather_full', 'weather_sun', 'weather_cloud']:
    png_path = os.path.join(tools_dir, f'{name}.png')
    html_url = 'file:///' + os.path.join(tools_dir, f'{name}.html').replace('\\', '/')
    cmd = [
        edge_path,
        '--headless',
        f'--screenshot={png_path}',
        '--window-size=480,480',
        '--default-background-color=00000000',
        html_url
    ]
    subprocess.run(cmd, check=True)
    print(f'Rendered {png_path}')

for name in ['weather_full', 'weather_sun', 'weather_cloud']:
    im = Image.open(f'tools/{name}.png')
    print(f'{name}: size={im.size}, mode={im.mode}, bbox={im.getbbox()}')
