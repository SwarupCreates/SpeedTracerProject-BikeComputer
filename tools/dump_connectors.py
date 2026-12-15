import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

# Extract all _FindWord
matches = re.findall(r'_FindWord\\\((\d+),\s*"([^"]+)"\\\)', raw)
# Find J1, J2, J3, J4, J5...
for m in matches:
    name = m[1]
    if any(name.startswith(x) for x in ['COJ', 'PIJ']):
        print(name)
