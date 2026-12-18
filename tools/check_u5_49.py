import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

matches = re.findall(r'_FindWord\\\(0,\s*"([^"]+)"\\\)', raw)
for i, m in enumerate(matches):
    if m == 'PIU5049':
        ctx = [matches[k] for k in range(max(0, i-4), min(len(matches), i+5))]
        print(f"PIU5049 at {i}: {' '.join(ctx)}")
