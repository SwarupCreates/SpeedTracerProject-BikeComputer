import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

matches = re.findall(r'_FindWord\\\(0,\s*"([^"]+)"\\\)', raw)
# Find all occurrences of PIT2 and PIT3
for t in ['PIT201', 'PIT202', 'PIT203', 'PIT301', 'PIT302', 'PIT303']:
    for idx in [i for i, m in enumerate(matches) if m == t]:
        ctx = [matches[k] for k in range(max(0, idx-4), min(len(matches), idx+5))]
        print(f"{t} at {idx}: {' '.join(ctx)}")
