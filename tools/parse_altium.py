import re

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

# Search for ShowCompProps
blocks = re.findall(r'function\s+ShowCompProps_[a-zA-Z0-9]+\\\(\\\)\{.*?\}', raw, re.DOTALL)
print(f'Found {len(blocks)} ShowCompProps blocks.')

for b in blocks:
    if any(k in b for k in ['ETA', 'BAT', 'ADC', '0201', 'Key', 'Charge', 'CHG', 'GPIO4', 'ESP32']):
        # extract strings inside \("..."\)
        print('----------------')
        items = re.findall(r'\\\"(.*?)\\\"', b)
        for it in items:
            it = it.encode('utf-8').decode('unicode_escape', errors='ignore')
            if any(k in it for k in ['Comment:', 'Description:', 'VALUE:', 'Library Reference:']):
                print(' ', it)

find_words = re.findall(r'_FindWord\\\((\d+),\s*\\\"(.*?)\\\"\\\)', raw)
print(f'\nFound {len(find_words)} _FindWord calls:')
for page, word in set(find_words):
    if any(k in word.upper() for k in ['BAT', 'ADC', 'ETA', 'CHG', 'POWER', 'SYS', 'GPIO', 'IO', 'VBAT', 'KEY']):
        print(f'  P{page}: {word}')
