with open('tools/weather_masks_new.h', 'r') as f:
    masks_code = f.read()

# Strip #pragma once and #include
clean_masks = masks_code.replace('#pragma once\n#include <stdint.h>\n\n', '')

for filepath in ['firmware/src/custom_icon_masks.h', 'schematikIO-Export/src/custom_icon_masks.h']:
    with open(filepath, 'r') as f:
        content = f.read()

    idx1 = content.find('static const uint8_t weatherIconMask[256] = {')
    idx2 = content.find('static const uint8_t *const customMasks[] = {')

    if idx1 != -1 and idx2 != -1:
        new_content = content[:idx1] + clean_masks + "\n" + content[idx2:]
        with open(filepath, 'w') as f:
            f.write(new_content)
        print(f'Updated {filepath} successfully!')
    else:
        print(f'Markers not found in {filepath} (idx1={idx1}, idx2={idx2})')
