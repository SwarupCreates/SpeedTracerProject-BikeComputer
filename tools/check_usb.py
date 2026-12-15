import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

matches = re.findall(r'_FindWord\\\(0,\s*"([^"]+)"\\\)', raw)
for i, m in enumerate(matches):
    if 'USB' in m:
        ctx = [matches[k] for k in range(max(0, i-6), min(len(matches), i+7))]
        print(f"{m} at {i}: {' '.join(ctx)}")
