import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

matches = re.findall(r'_FindWord\\\(0,\s*"([^"]+)"\\\)', raw)
# Search all nets in the schematic
net_indices = [i for i, m in enumerate(matches) if m.startswith('NL')]
print(f"Total net markers: {len(net_indices)}")

# Check which net contains PIU108 or PIU109
for target in ['PIU108', 'PIU109', 'PILED10K', 'LED1']:
    for i, m in enumerate(matches):
        if target in m:
            print(f"Match {target} at {i}:")
            for k in range(max(0, i-5), min(len(matches), i+6)):
                print(f"  {k}: {matches[k]}")
