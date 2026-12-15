import os

def update_custom_icon_masks(file_path):
    with open(file_path, 'r', encoding='utf-8') as f:
        content = f.read()

    # Read the battery masks definitions
    with open('tools/battery_masks.h', 'r', encoding='utf-8') as f:
        battery_masks_code = f.read()

    # 1. Update enum class CustomIcon
    old_enum = "switchIcon };"
    new_enum = "switchIcon, batteryFullIcon, battery75Icon, battery50Icon, battery25Icon, batteryChargeIcon, batteryAlertIcon };"
    if "batteryFullIcon" not in content:
        content = content.replace(old_enum, new_enum)

    # 2. Add the mask arrays before customMasks[]
    if "batteryFullIconMask" not in content:
        insert_marker = "static const uint8_t *const customMasks[] = {"
        content = content.replace(insert_marker, battery_masks_code + "\n" + insert_marker)

    # 3. Update customMasks[]
    old_masks_end = "switchIconMask};"
    new_masks_end = "switchIconMask, batteryFullIconMask, battery75IconMask, battery50IconMask, battery25IconMask, batteryChargeIconMask, batteryAlertIconMask};"
    if "batteryFullIconMask};" not in content:
        content = content.replace(old_masks_end, new_masks_end)

    # 4. Update customWidths[]
    old_widths_end = "40, 30};"
    new_widths_end = "40, 30, 24, 24, 24, 24, 24, 24};"
    if "30, 24, 24, 24, 24, 24, 24};" not in content:
        content = content.replace(old_widths_end, new_widths_end, 1)

    # 5. Update customHeights[]
    old_heights_end = "40, 30};"
    new_heights_end = "40, 30, 12, 12, 12, 12, 12, 12};"
    if "30, 12, 12, 12, 12, 12, 12};" not in content:
        content = content.replace(old_heights_end, new_heights_end, 1)

    with open(file_path, 'w', encoding='utf-8') as f:
        f.write(content)
    print(f"Updated {file_path}")

update_custom_icon_masks('firmware/src/custom_icon_masks.h')
update_custom_icon_masks('schematikIO-Export/src/custom_icon_masks.h')
