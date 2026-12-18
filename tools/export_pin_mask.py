from PIL import Image

pin = Image.open('tools/exact_dest_pin.png').resize((28, 35), Image.Resampling.LANCZOS)

bytes_data = []
for y in range(35):
    for byte_idx in range(4): # 28 bits fits in 4 bytes (32 bits, padded 4 bits)
        b = 0
        for bit_idx in range(8):
            x = byte_idx * 8 + bit_idx
            if x < 28:
                p = pin.getpixel((x, y))[:3]
                is_pin = (p[0] > 140 and p[1] < 100 and p[2] < 100)
                if is_pin:
                    b |= (1 << (7 - bit_idx))
        bytes_data.append(b)

print(f"Total bytes: {len(bytes_data)}")
print("const uint8_t destPinMask28x35[] PROGMEM = {")
for i in range(0, len(bytes_data), 12):
    row = ", ".join(f"0x{b:02X}" for b in bytes_data[i:i+12])
    print(f"  {row},")
print("};")
