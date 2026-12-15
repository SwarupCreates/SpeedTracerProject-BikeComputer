import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

matches = re.findall(r'_FindWord\\\(0,\s*"([^"]+)"\\\)', raw)
for i in range(670, 730):
    if i < len(matches):
        print(f"{i}: {matches[i]}")
