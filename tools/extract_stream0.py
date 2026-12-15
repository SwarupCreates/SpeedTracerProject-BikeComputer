import re, zlib

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

streams = re.findall(r'stream[\r\n]+(.*?)[\r\n]+endstream', raw, re.DOTALL)
decomp = zlib.decompress(streams[0].encode('latin1'))
txt = decomp.decode('latin1', errors='ignore')

# print text blocks with positioning
lines = txt.splitlines()
for line in lines:
    if any(k in line for k in ['Tj', 'TJ']):
        print(line)
