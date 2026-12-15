import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

# Altium groups pins by net:
# For each net, all pins attached to it are listed together!
# Let's inspect the entire net block around NLBAT0ADC and NLBAT0Control and NLBAT
lines = raw.split('\n')
for i, line in enumerate(lines):
    if 'NLBAT0ADC' in line or 'NLBAT0Control' in line or 'NLBAT' in line:
        context = '\n'.join(lines[max(0, i-15):min(len(lines), i+16)])
        print(f"=== Net Context at line {i} ===")
        print(context)
