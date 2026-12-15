import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

events = []
for m in re.finditer(r'(_FindWord\\\(0,\s*"([^"]+)"\\\)|ShowCompProps_([A-F0-9]+)\\\(\\\))', raw):
    events.append(m.groups())

for i, ev in enumerate(events):
    if any(k in str(ev) for k in ['NLBAT0ADC', 'NLBAT0Control', 'NLKey0BAT', 'NLBAT']):
        start = max(0, i-4)
        end = min(len(events), i+5)
        print(f"\n--- Event at {i} ({ev[1]}) ---")
        for j in range(start, end):
            print(f"  {j}: {events[j][1] or events[j][2]}")
