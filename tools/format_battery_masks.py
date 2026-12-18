from PIL import Image

names = [
    ('batteryFullIcon', 'android_4'),
    ('battery75Icon', 'android_3'),
    ('battery50Icon', 'android_2'),
    ('battery25Icon', 'android_1'),
    ('batteryChargeIcon', 'charge'),
    ('batteryAlertIcon', 'alert'),
]

for var_name, file_name in names:
    im = Image.open(f'tools/mask_{file_name}_24x12.png')
    w, h = im.size
    print(f'// {var_name}Mask: {w}x{h} ({w*h} bytes)')
    print(f'static const uint8_t {var_name}Mask[{w*h}] = {{')
    for y in range(h):
        line = '    '
        for x in range(w):
            v = im.getpixel((x, y))
            # clamp very low values to 0
            if v < 15: v = 0
            line += f'{v:3d},'
        print(line)
    print('};\n')
