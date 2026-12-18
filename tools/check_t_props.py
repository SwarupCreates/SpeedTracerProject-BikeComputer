import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

comp_order = re.findall(r'_FindWord\\\(0,\s*"(CO[^"]+)"\\\)', raw)
funcs = dict(re.findall(r'function\s+(ShowCompProps_[A-F0-9]+)\\\(\\\)\{var sChoice = app\.popUpMenu\\\((.*?)\\\);', raw))
js_order = re.findall(r'<</S /JavaScript /JS \((ShowCompProps_[A-F0-9]+)\\\(\\\);?\)\s*>>', raw)

for c, j in zip(comp_order, js_order):
    if c in ['COT1', 'COT2', 'COT3', 'COD1', 'COD2', 'COD3', 'COD4', 'COQ1', 'COQ2']:
        print(f"=== {c} ===")
        content = funcs.get(j, '')
        for part in re.findall(r'\"([^\"]+)\"', content):
            print("  ", part.encode('utf-8').decode('unicode_escape', errors='ignore'))
