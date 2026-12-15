import os

with open("tools/generated_icon_masks.txt", "r") as f:
    masks_code = f.read()

target_files = [
    "firmware/src/custom_icon_masks.h",
    "schematikIO-Export/src/custom_icon_masks.h"
]

for fp in target_files:
    with open(fp, "r") as f:
        content = f.read()
    
    # 1. Update enum class CustomIcon
    old_enum = "compassIcon, mapAppIcon };"
    new_enum = "compassIcon, mapAppIcon, speedometerIcon, stravaIcon };"
    if old_enum in content:
        content = content.replace(old_enum, new_enum)
    elif "speedometerIcon" not in content:
        print(f"Warning: could not find old_enum in {fp}")
    
    # 2. Add mask arrays before customMasks[]
    old_masks_decl = "static const uint8_t *const customMasks[] = {"
    if "speedometerIconMask[" not in content:
        content = content.replace(old_masks_decl, masks_code + "\n" + old_masks_decl)
    
    # 3. Update customMasks[] array
    old_masks_arr = "compassIconMask, mapAppIconMask};"
    new_masks_arr = "compassIconMask, mapAppIconMask, speedometerIconMask, stravaIconMask};"
    if old_masks_arr in content:
        content = content.replace(old_masks_arr, new_masks_arr)
    
    # 4. Update customWidths[] array
    old_w_arr = "24, 16, 16};"
    new_w_arr = "24, 16, 16, 30, 21};"
    # Find the one in customWidths
    idx_w = content.find("customWidths[] = {")
    if idx_w != -1:
        end_idx = content.find("};", idx_w)
        line = content[idx_w:end_idx+2]
        if "30, 21};" not in line:
            new_line = line.replace("};", ", 30, 21};")
            content = content[:idx_w] + new_line + content[end_idx+2:]
            
    # 5. Update customHeights[] array
    idx_h = content.find("customHeights[] = {")
    if idx_h != -1:
        end_idx = content.find("};", idx_h)
        line = content[idx_h:end_idx+2]
        if "30, 31};" not in line:
            new_line = line.replace("};", ", 30, 31};")
            content = content[:idx_h] + new_line + content[end_idx+2:]
            
    with open(fp, "w") as f:
        f.write(content)
    print(f"Updated {fp}")

