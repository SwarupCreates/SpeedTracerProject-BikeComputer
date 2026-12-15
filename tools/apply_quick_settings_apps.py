import os

targets = [
    'firmware/src/quick_settings.h',
    'schematikIO-Export/src/quick_settings.h'
]

old_draw = '''    struct AppItem {
      const char* name;
      CustomIcon icon;
      uint16_t color;
    };
    static const AppItem kApps[] = {
      {"Maps", CustomIcon::mapAppIcon, 0x33FB},           // Bright Blue (#3578DD)
      {"Compass", CustomIcon::compassIcon, 0xE800},        // Bright Red (#EE0000)
      {"My Activities", CustomIcon::runIcon, 0xFA61},      // Bright Orange (#F4510C)
      {"Past Routes", CustomIcon::routeMapIcon, 0x5444},   // Leaf Green (#558920)
      {"Settings", CustomIcon::systemIcon, 0x79F7},        // Purple (#7C3AED)
      {"Activity Settings", CustomIcon::configureIcon, 0xDBC0}, // Amber (#D97706)
      {"My Files", CustomIcon::folderIcon, 0x0CA1}         // Teal (#0D9488)
    };
    const int kNumApps = 7;
    const int R = 36;
    const int rowPitch = 108;

    for (int i = 0; i < kNumApps; i++) {
      int col = i % 2;
      int row = i / 2;
      int cx = (col == 0) ? 68 : 172;
      int cy = 100 + row * rowPitch - appsScroll;

      // Cull items completely offscreen
      if (cy + R + 22 < 56 || cy - R > 290) continue;

      display.fillCircle(cx, cy, R, kApps[i].color);
      drawCustomIcon(display, cx - 17, cy - 17, 0xFFFF, kApps[i].icon, 34, 34);
      centeredLabel(cx - 58, cy + R + 7, 116, kApps[i].name, 0, uiFg());
    }'''

new_draw = '''    struct AppItem {
      const char* name;
      CustomIcon icon;
      uint16_t color;
    };
    static const AppItem kApps[] = {
      {"Maps", CustomIcon::mapAppIconLarge, 0x33FB},           // Bright Blue (#3578DD)
      {"Compass", CustomIcon::compassIconLarge, 0xE800},        // Bright Red (#EE0000)
      {"My Activities", CustomIcon::activitiesIconLarge, 0xFA61}, // Bright Orange (#F4510C)
      {"Past Routes", CustomIcon::routeMapIconLarge, 0x5444},   // Leaf Green (#558920)
      {"Settings", CustomIcon::systemIconLarge, 0x79F7},        // Purple (#7C3AED)
      {"Activity Settings", CustomIcon::configureIconLarge, 0xDBC0}, // Amber (#D97706)
      {"My Files", CustomIcon::folderIconLarge, 0x0CA1}         // Teal (#0D9488)
    };
    const int kNumApps = 7;
    const int R = 38;
    const int rowPitch = 114;

    for (int i = 0; i < kNumApps; i++) {
      int col = i % 2;
      int row = i / 2;
      int cx = (col == 0) ? 68 : 172;
      int cy = 102 + row * rowPitch - appsScroll;

      // Cull items completely offscreen
      if (cy + R + 24 < 56 || cy - R > 290) continue;

      display.fillCircle(cx, cy, R, kApps[i].color);
      drawCustomIcon(display, cx - 20, cy - 20, 0xFFFF, kApps[i].icon);
      centeredLabel(cx - 58, cy + R + 7, 116, kApps[i].name, 0, uiFg());
    }'''

old_tap = '''    if(homePage==HOME_APPS){
      if(y < 56 || y >= 290) return;
      for(int i = 0; i < 7; i++){
        int col = i % 2;
        int row = i / 2;
        int cx = (col == 0) ? 68 : 172;
        int cy = 100 + row * 108 - appsScroll;
        int dx = x - cx;
        int dy = y - cy;
        bool inCircle = (dx * dx + dy * dy <= 42 * 42);
        bool inLabel = (abs(dx) <= 56 && (y >= cy + 32 && y <= cy + 62));
        if (inCircle || inLabel) {'''

new_tap = '''    if(homePage==HOME_APPS){
      if(y < 56 || y >= 290) return;
      for(int i = 0; i < 7; i++){
        int col = i % 2;
        int row = i / 2;
        int cx = (col == 0) ? 68 : 172;
        int cy = 102 + row * 114 - appsScroll;
        int dx = x - cx;
        int dy = y - cy;
        bool inCircle = (dx * dx + dy * dy <= 44 * 44);
        bool inLabel = (abs(dx) <= 58 && (y >= cy + 34 && y <= cy + 64));
        if (inCircle || inLabel) {'''

for p in targets:
    with open(p, 'r', encoding='utf-8') as f:
        content = f.read()
    
    assert 'const int MAX_APPS_SCROLL = 200;' in content, f'MAX_APPS_SCROLL not found in {p}'
    content = content.replace('const int MAX_APPS_SCROLL = 200;', 'const int MAX_APPS_SCROLL = 220;')

    assert old_draw in content, f'old_draw not found in {p}'
    content = content.replace(old_draw, new_draw)

    assert old_tap in content, f'old_tap not found in {p}'
    content = content.replace(old_tap, new_tap)

    with open(p, 'w', encoding='utf-8') as f:
        f.write(content)
    print(f'Successfully updated {p}')
