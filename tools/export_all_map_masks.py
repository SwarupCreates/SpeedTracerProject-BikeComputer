from PIL import Image

# 1. Reticle (18x18)
reticle = Image.open('tools/test_reticle_18.png')
w, h = reticle.size
bytes_per_row = (w + 7) // 8
r_bytes = []
for y in range(h):
    for b_idx in range(bytes_per_row):
        val = 0
        for bit_idx in range(8):
            x = b_idx * 8 + bit_idx
            if x < w and reticle.getpixel((x, y)) > 128:
                val |= (1 << (7 - bit_idx))
        r_bytes.append(val)

print("const uint8_t snapReticleMask18x18[] PROGMEM = {")
for i in range(0, len(r_bytes), 12):
    row = ", ".join(f"0x{b:02X}" for b in r_bytes[i:i+12])
    print(f"  {row},")
print("};\n")

# 2. Search (16x16)
search = Image.open('tools/test_search_16.png')
w, h = search.size
bytes_per_row = (w + 7) // 8
s_bytes = []
for y in range(h):
    for b_idx in range(bytes_per_row):
        val = 0
        for bit_idx in range(8):
            x = b_idx * 8 + bit_idx
            if x < w and search.getpixel((x, y)) > 128:
                val |= (1 << (7 - bit_idx))
        s_bytes.append(val)

print("const uint8_t searchIconMask16x16[] PROGMEM = {")
for i in range(0, len(s_bytes), 12):
    row = ", ".join(f"0x{b:02X}" for b in s_bytes[i:i+12])
    print(f"  {row},")
print("};\n")

# 3. Backspace Arrow (16x12)
# Draw a clean backspace arrow 16x12
from PIL import ImageDraw
bksp = Image.new('L', (16, 12), 0)
bdraw = ImageDraw.Draw(bksp)
# Horizontal bar
bdraw.line([(3, 6), (13, 6)], fill=255, width=2)
# Upper wing
bdraw.line([(3, 6), (8, 1)], fill=255, width=2)
# Lower wing
bdraw.line([(3, 6), (8, 11)], fill=255, width=2)
bksp.save('tools/test_bksp_16x12.png')

w, h = bksp.size
bytes_per_row = (w + 7) // 8
bk_bytes = []
for y in range(h):
    for b_idx in range(bytes_per_row):
        val = 0
        for bit_idx in range(8):
            x = b_idx * 8 + bit_idx
            if x < w and bksp.getpixel((x, y)) > 128:
                val |= (1 << (7 - bit_idx))
        bk_bytes.append(val)

print("const uint8_t bkspArrowMask16x12[] PROGMEM = {")
for i in range(0, len(bk_bytes), 12):
    row = ", ".join(f"0x{b:02X}" for b in bk_bytes[i:i+12])
    print(f"  {row},")
print("};")
