import re

with open("tools/go_next_masks.txt", "r") as f:
    masks_text = f.read()

m_small = re.search(r'(static const uint8_t goNextIconMask\[256\] = \{.*?\};)', masks_text, re.DOTALL)
m_large = re.search(r'(static const uint8_t goNextIconLargeMask\[1296\] = \{.*?\};)', masks_text, re.DOTALL)

if not m_small or not m_large:
    print("Error: Could not parse masks from tools/go_next_masks.txt")
    exit(1)

new_small = m_small.group(1)
new_large = m_large.group(1)

for path in ["firmware/src/custom_icon_masks.h", "schematikIO-Export/src/custom_icon_masks.h"]:
    with open(path, "r", encoding="utf-8") as f:
        content = f.read()

    content = re.sub(r'static const uint8_t goNextIconMask\[256\] = \{.*?\};', new_small, content, flags=re.DOTALL)
    content = re.sub(r'static const uint8_t goNextIconLargeMask\[1296\] = \{.*?\};', new_large, content, flags=re.DOTALL)

    with open(path, "w", encoding="utf-8") as f:
        f.write(content)
    print(f"Updated {path}")
