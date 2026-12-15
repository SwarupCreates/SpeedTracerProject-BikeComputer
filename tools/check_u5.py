import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

# Let's find what U1, U2, U3, U4, U5 are
js_funcs = re.findall(r'function\s+(ShowCompProps_[a-zA-Z0-9]+)\\\(\\\)\{var sChoice = app\.popUpMenu\\\((.*?)\\\);', raw)
print(f"Total ShowCompProps functions: {len(js_funcs)}")

# Map function names to their popups
comp_map = {}
for fname, content in js_funcs:
    comp_map[fname] = content

# Search where ShowCompProps is assigned to components
# In PDF, /Names [ (ShowCompProps_...) objRef ] or annotations
# Let's inspect component properties that mention ESP32, ETA, resistor values
for fname, content in comp_map.items():
    if any(k in content for k in ['ETA', 'ESP32', 'BAT', 'ADC', '0201']):
        print(f"\n{fname}:")
        for part in re.findall(r'\"([^\"]+)\"', content):
            print("  ", part.encode('utf-8').decode('unicode_escape', errors='ignore'))
