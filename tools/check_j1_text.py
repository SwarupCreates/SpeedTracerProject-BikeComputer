import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

# Search for J1 in the text
lines = [line for line in raw.split('\n') if 'J1' in line or 'BAT' in line]
for l in lines[:50]:
    print(l)
