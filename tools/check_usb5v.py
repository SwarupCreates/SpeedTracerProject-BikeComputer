import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

matches = re.findall(r'_FindWord\\\((\d+),\s*"([^"]+)"\\\)', raw)
for i, m in enumerate(matches):
    if 'NLUSB05V' in m[1]:
        start = max(0, i-5)
        end = min(len(matches), i+6)
        print('NLUSB05V at', i, [x[1] for x in matches[start:end]])
