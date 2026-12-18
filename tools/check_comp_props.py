import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

# Match each component designator to its properties
# Altium PDF structure:
# Component names CO... appear in order or in specific blocks
# Let's see the order of CO... in the PDF
comp_order = re.findall(r'_FindWord\\\(0,\s*"(CO[^"]+)"\\\)', raw)
# And the JS functions in order:
js_order = re.findall(r'<</S /JavaScript /JS \((ShowCompProps_[A-F0-9]+)\\\(\\\);?\)\s*>>', raw)

print(f"Comps found: {len(comp_order)}, JS funcs: {len(js_order)}")

# Let's inspect the popup menu contents
funcs = dict(re.findall(r'function\s+(ShowCompProps_[A-F0-9]+)\\\(\\\)\{var sChoice = app\.popUpMenu\\\((.*?)\\\);', raw))

if len(comp_order) == len(js_order):
    for c, j in zip(comp_order, js_order):
        if c in ['COR5', 'COR11', 'COR9', 'COR2', 'COR6', 'COR1', 'COQ1', 'COQ2', 'COU1', 'COU5', 'COJ1', 'COKey1', 'COKey2', 'COKey3']:
            print(f"=== {c} ===")
            content = funcs.get(j, '')
            for part in re.findall(r'\"([^\"]+)\"', content):
                print("  ", part.encode('utf-8').decode('unicode_escape', errors='ignore'))
else:
    print("Lengths differ, let's correlate by searching raw.")
    # Search around each component name
    for c in ['COR5', 'COR11', 'COR9', 'COR2', 'COR6', 'COR1', 'COQ1', 'COQ2', 'COU1', 'COU5']:
        idx = raw.find(f'"{c}"')
        snippet = raw[idx:idx+800]
        js_m = re.findall(r'ShowCompProps_[A-F0-9]+', snippet)
        print(f"=== {c} ===")
        if js_m:
            content = funcs.get(js_m[0], '')
            for part in re.findall(r'\"([^\"]+)\"', content):
                print("  ", part.encode('utf-8').decode('unicode_escape', errors='ignore'))
