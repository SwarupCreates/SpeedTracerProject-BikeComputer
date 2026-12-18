from PIL import Image

for fn in ['dest_pin_crop.png', 'dest_self_crop.png', 'search_btn_test.png', 'keypad_top_card.png', 'keypad_bksp.png', 'icon_reticle_exact.png', 'icon_bksp_arrow_raw.png', 'icon_pin_raw.png', 'icon_needle_raw.png', 'icon_reticle_raw.png', 'icon_search_raw.png']:
    try:
        im = Image.open('tools/' + fn)
        print(f'{fn}: {im.size}, mode={im.mode}')
    except Exception as e:
        print(f'{fn}: error {e}')
