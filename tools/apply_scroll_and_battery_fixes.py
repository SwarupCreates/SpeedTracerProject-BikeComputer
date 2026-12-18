import os

def update_firmware(path):
    with open(path, 'r', encoding='utf-8') as f:
        content = f.read()

    # 1. Add panel.setSPISpeed(80000000); in CycleDisplay::init
    target_init = 'panel.init(w,h);\n    // Rotate the physical panel only'
    replacement_init = 'panel.init(w,h);\n    panel.setSPISpeed(80000000);\n    // Rotate the physical panel only'
    if target_init in content:
        content = content.replace(target_init, replacement_init)
        print(f'{path}: added panel.setSPISpeed')
    else:
        # Check without leading indentation
        target_init2 = 'panel.init(w,h);\n  // Rotate the physical panel only'
        replacement_init2 = 'panel.init(w,h);\n  panel.setSPISpeed(80000000);\n  // Rotate the physical panel only'
        if target_init2 in content:
            content = content.replace(target_init2, replacement_init2)
            print(f'{path}: added panel.setSPISpeed (2)')
        else:
            print(f'{path}: target_init not found')

    # 2. Add fast blit path in CycleDisplay::refresh
    target_refresh = 'void refresh(){\n    if(!buffer && !compact)return;\n    // Compare tiles with 32-bit unrolled word reads'
    replacement_refresh = 'void refresh(){\n    if(!buffer && !compact)return;\n    if(buffer && isScrollingActive()){\n      panel.drawRGBBitmap(0, 0, buffer, DISP_W, DISP_H);\n      first = true;\n      return;\n    }\n    // Compare tiles with 32-bit unrolled word reads'

    if target_refresh in content:
        content = content.replace(target_refresh, replacement_refresh)
        print(f'{path}: added fast blit in refresh')
    else:
        # check 2-space indentation
        target_refresh2 = 'void refresh(){\n  if(!buffer && !compact)return;\n  // Compare tiles with 32-bit unrolled word reads'
        replacement_refresh2 = 'void refresh(){\n  if(!buffer && !compact)return;\n  if(buffer && isScrollingActive()){\n    panel.drawRGBBitmap(0, 0, buffer, DISP_W, DISP_H);\n    first = true;\n    return;\n  }\n  // Compare tiles with 32-bit unrolled word reads'
        if target_refresh2 in content:
            content = content.replace(target_refresh2, replacement_refresh2)
            print(f'{path}: added fast blit in refresh (2)')
        else:
            print(f'{path}: target_refresh not found')

    # 3. Update statusBar battery logic
    old_bat_check = 'if (!batteryConnected) {\n    batteryText = "N/A";\n    batCol = uiMuted();\n  }'
    new_bat_check = 'if (!batteryConnected) {\n    batteryText = "";\n    batCol = uiMuted();\n  }'
    if old_bat_check in content:
        content = content.replace(old_bat_check, new_bat_check)
        print(f'{path}: updated batteryText = ""')
    else:
        print(f'{path}: old_bat_check not found')

    old_label_call = 'label(batX - 4 - textWidth(batteryText, 0), 10, batteryText, 0, batCol);\n  drawBatteryIcon(display, batX, batY, batteryPercent, batteryCharging, batteryAlert, batCol, batteryConnected);'
    new_label_call = 'if (batteryText.length() > 0) {\n    label(batX - 4 - textWidth(batteryText, 0), 10, batteryText, 0, batCol);\n  }\n  drawBatteryIcon(display, batX, batY, batteryPercent, batteryCharging, batteryAlert, batCol, batteryConnected);'
    if old_label_call in content:
        content = content.replace(old_label_call, new_label_call)
        print(f'{path}: updated label condition in statusBar')
    else:
        print(f'{path}: old_label_call not found')

    with open(path, 'w', encoding='utf-8') as f:
        f.write(content)

def update_quick_settings(path):
    with open(path, 'r', encoding='utf-8') as f:
        content = f.read()

    # Increase app menu max scroll so My Files is completely clear of bottom nav
    old_max = 'static inline int getAppsMaxScroll() {\n  return appsListView ? 268 : 200;\n}'
    new_max = 'static inline int getAppsMaxScroll() {\n  return appsListView ? 320 : 250;\n}'
    if old_max in content:
        content = content.replace(old_max, new_max)
        print(f'{path}: updated getAppsMaxScroll')
    else:
        print(f'{path}: old_max not found')

    with open(path, 'w', encoding='utf-8') as f:
        f.write(content)

update_firmware('firmware/src/firmware.cpp')
update_firmware('schematikIO-Export/src/firmware.cpp')
update_quick_settings('firmware/src/quick_settings.h')
update_quick_settings('schematikIO-Export/src/quick_settings.h')
print('Done!')
