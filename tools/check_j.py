import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

matches = re.findall(r'_FindWord\\\((\d+),\s*"([^"]+)"\\\)', raw)
print("Context around 774:")
for j in range(760, 790):
    print(matches[j][1], end=" ")
print()
