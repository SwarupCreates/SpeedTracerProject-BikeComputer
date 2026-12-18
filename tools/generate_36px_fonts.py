import subprocess
import os

fonts = [
    ('metro', 'font/Metropolis-Medium.ttf'),
    ('googlesans', 'font/GoogleSans-Medium.ttf'),
    ('galano', 'font/Galano Grotesque Semi Bold.otf'),
    ('galanoitalic', 'font/Galano Grotesque Semi Bold Italic.otf'),
    ('spacegrotesk', 'font/SpaceGrotesk-SemiBold.ttf'),
    ('tektur', 'font/Tektur-Medium.ttf')
]

out_dir = 'scratch/fonts_uncompressed'
os.makedirs(out_dir, exist_ok=True)
for prefix, font_file in fonts:
    out_c = os.path.join(out_dir, f'{prefix}_36.c')
    cmd = f'npx lv_font_conv --font "{font_file}" --range 0x20-0x7E --size 36 --bpp 4 --format lvgl --no-compress -o "{out_c}"'
    print('Generating', out_c)
    subprocess.run(cmd, shell=True, check=True)
print('Done!')
