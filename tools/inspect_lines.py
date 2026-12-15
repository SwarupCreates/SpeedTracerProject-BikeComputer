with open('firmware/src/quick_settings.h', 'r', encoding='utf-8') as f:
    lines = f.readlines()

for i in range(205, 275):
    print(f'{i+1}: {repr(lines[i].encode("ascii", "replace").decode())}')
