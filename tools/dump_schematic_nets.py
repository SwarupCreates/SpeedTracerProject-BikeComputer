import re

with open("tools/waveshare_schematic.pdf", "rb") as f:
    data = f.read()

# Altium schematic embeds properties in records
strings = re.findall(rb'\|TEXT=([^|]+)', data)
for s in strings:
    t = s.decode('utf-8', errors='ignore')
    if any(k in t.lower() for k in ['bat', 'gpio', 'adc', 'eta', 'chg', 'charge', 'vbus', 'ctrl', 'io']):
        print('TEXT:', t)

nets = re.findall(rb'\|NAME=([^|]+)', data)
for n in nets:
    t = n.decode('utf-8', errors='ignore')
    if any(k in t.lower() for k in ['bat', 'gpio', 'adc', 'eta', 'chg', 'charge', 'vbus', 'ctrl', 'io']):
        print('NET:', t)
