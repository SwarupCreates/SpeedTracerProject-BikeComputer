import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

# Extract text streams in PDF
streams = re.findall(r'stream[\r\n]+(.*?)[\r\n]+endstream', raw, re.DOTALL)
print(f"Total streams: {len(streams)}")

# Let's search inside decompressed streams or uncompressed text
import zlib
for i, s in enumerate(streams):
    try:
        decomp = zlib.decompress(s.encode('latin1'))
        txt = decomp.decode('latin1', errors='ignore')
        if 'BAT' in txt or 'J1' in txt or 'ETA6098' in txt:
            print(f"Found in stream {i}:")
            # extract string literals in PDF like (text) Tj
            strs = re.findall(r'\((.*?)\)\s*Tj', txt)
            if strs:
                print("  Tj strings:", strs[:40])
    except Exception:
        pass
