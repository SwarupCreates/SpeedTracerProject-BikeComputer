import re, zlib

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

streams = re.findall(r'stream[\r\n]+(.*?)[\r\n]+endstream', raw, re.DOTALL)
decomp = zlib.decompress(streams[0].encode('latin1'))
txt = decomp.decode('latin1', errors='ignore')

lines = txt.splitlines()
for idx, line in enumerate(lines):
    if '533.4771' in line or '533.4' in line:
        start = max(0, idx - 10)
        end = min(len(lines), idx + 20)
        print(f"=== MATCH at {idx} ===")
        for j in range(start, end):
            print(lines[j])
