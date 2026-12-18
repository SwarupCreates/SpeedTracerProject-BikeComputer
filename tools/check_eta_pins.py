import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

matches = re.findall(r'_FindWord\\\(0,\s*"([^"]+)"\\\)', raw)
# Find all occurrences of PIU10
for i, m in enumerate(matches):
    if m.startswith('PIU10'):
        ctx = [matches[k] for k in range(max(0, i-4), min(len(matches), i+5))]
        print(f"{m} at {i}: {' '.join(ctx)}")
