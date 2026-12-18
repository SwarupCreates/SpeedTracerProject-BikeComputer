import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

matches = re.findall(r'_FindWord\\\((\d+),\s*"([^"]+)"\\\)', raw)
print(f"Total _FindWord matches: {len(matches)}")

nets = sorted(list(set([m[1] for m in matches if m[1].startswith('NL')])))
print(f"\nTotal Net Labels ({len(nets)}):")
for n in nets:
    print("  ", n)

comps = sorted(list(set([m[1] for m in matches if m[1].startswith('CO')])))
print(f"\nTotal Components ({len(comps)}):")
for c in comps:
    print("  ", c)
