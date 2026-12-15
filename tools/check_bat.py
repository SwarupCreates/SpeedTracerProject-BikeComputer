import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

matches = re.findall(r'_FindWord\((\d+),\s*"([^"]+)"\)', raw)
print(f"Total: {len(matches)}")
for idx, text in matches:
    if any(k in text.upper() for k in ['BAT', 'JST', 'ETA', 'RTC', 'SPEAKER', 'PH', 'PIN', 'CON']):
        print(f"{idx}: {text}")
