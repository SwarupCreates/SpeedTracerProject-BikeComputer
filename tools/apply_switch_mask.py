import re

def update_masks(filepath):
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read()

    # 1. Update enum CustomIcon
    if 'switchIcon' not in content:
        content = content.replace(
            'folderIconLarge };',
            'folderIconLarge, switchIcon };'
        )

    # 2. Read tools/switch_icon_mask.h
    with open('tools/switch_icon_mask.h', 'r', encoding='utf-8') as mf:
        mask_data = mf.read()

    # 3. Insert switchIconMask before customMasks
    if 'switchIconMask[' not in content:
        insert_marker = 'static const uint8_t *const customMasks[] = {'
        content = content.replace(
            insert_marker,
            mask_data + '\n\n' + insert_marker
        )

    # 4. Update customMasks[], customWidths[], customHeights[]
    if 'switchIconMask};' not in content:
        content = content.replace(
            'folderIconLargeMask};',
            'folderIconLargeMask, switchIconMask};'
        )
        content = content.replace(
            '40, 40, 40, 40, 40, 40, 40};',
            '40, 40, 40, 40, 40, 40, 40, 30};'
        )

    with open(filepath, 'w', encoding='utf-8') as f:
        f.write(content)
    print(f"Updated {filepath}")

update_masks('firmware/src/custom_icon_masks.h')
update_masks('schematikIO-Export/src/custom_icon_masks.h')
