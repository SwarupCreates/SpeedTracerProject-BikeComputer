from PIL import Image

for fn in ['btn_compass_crop.png', 'btn_minus_crop.png', 'btn_plus_crop.png', 'btn_search_crop.png', 'btn_snap_crop.png', 'icon_reticle_exact.png']:
    try:
        im = Image.open('tools/' + fn)
        print(f'{fn}: {im.size}, mode={im.mode}')
    except Exception as e:
        print(f'{fn}: error {e}')
