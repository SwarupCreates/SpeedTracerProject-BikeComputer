import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

# Find all pairs of PIU5xxx and NLIOxxx or Net Labels
# In Altium, pins and nets that connect to each other appear near each other
matches = re.findall(r'_FindWord\\\(0,\s*"([^"]+)"\\\)', raw)

for i, m in enumerate(matches):
    if m.startswith('PIU5'):
        # look around i-5 to i+5 for NL...
        context = [matches[k] for k in range(max(0, i-5), min(len(matches), i+6))]
        print(f"{m}: {' '.join(context)}")
