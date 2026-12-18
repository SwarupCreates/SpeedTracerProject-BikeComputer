import re, zlib

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

streams = re.findall(r'stream[\r\n]+(.*?)[\r\n]+endstream', raw, re.DOTALL)
decomp = zlib.decompress(streams[0].encode('latin1'))
txt = decomp.decode('latin1', errors='ignore')

lines = txt.splitlines()
for j in range(13950, 14100):
    print(lines[j])
