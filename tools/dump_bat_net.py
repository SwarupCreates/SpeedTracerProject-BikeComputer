import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

# Altium bookmarks/FitR/actions link pins and nets.
# Let's search for occurrences of NLBAT0ADC and NLBAT0Control in the PDF
for target in ['NLBAT0ADC', 'NLBAT0Control', 'NLBAT', 'NLKey0BAT']:
    print(f"\n=================== Matches for {target} ===================")
    # Find positions where target occurs
    for m in re.finditer(re.escape(target), raw):
        start = max(0, m.start() - 300)
        end = min(len(raw), m.end() + 300)
        print("--- CONTEXT ---")
        print(raw[start:end])
