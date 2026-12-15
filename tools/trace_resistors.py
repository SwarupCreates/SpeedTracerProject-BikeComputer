import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

# Altium stores pins in objects. Each pin has a pin number and belongs to a component.
# Let's search for PIR5, PIR11, PIR9, PIQ1, PIQ2, PIU1
pins = ['PIR501', 'PIR502', 'PIR1101', 'PIR1102', 'PIR901', 'PIR902', 
        'PIQ101', 'PIQ102', 'PIQ103', 'PIQ201', 'PIQ202', 'PIQ203',
        'PIU101', 'PIU102', 'PIU103', 'PIU104', 'PIU105', 'PIU106', 'PIU107', 'PIU108']

matches = re.findall(r'_FindWord\\\(0,\s*"([^"]+)"\\\)', raw)

for p in pins:
    indices = [i for i, m in enumerate(matches) if m == p]
    for idx in indices:
        context = [matches[k] for k in range(max(0, idx-4), min(len(matches), idx+5))]
        print(f"{p} at {idx}: {' '.join(context)}")
