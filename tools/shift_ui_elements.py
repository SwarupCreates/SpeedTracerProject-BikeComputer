with open('firmware/src/quick_settings.h', 'r', encoding='utf-8') as f:
    text = f.read()

# 1. Update Quick Settings tiles content in firmware/src/quick_settings.h
old_tiles = '''  // 2x4 Grid of Tiles with consistent 6px horizontal & vertical gutters
  // Tile 0: Wi-Fi
  {
    int x = 6, y = 161-offset;
    card(x, y, 111, 62, uiCard());
    drawCustomIcon(display, x + 45, y + 10, uiFg(), CustomIcon::hotSpotIcon, 20, 20);
    bool wifiOn = (WiFi.getMode() != WIFI_OFF);
    centeredLabel(x, y + 38, 111, wifiOn ? "HOTSPOT ACTIVE" : "NOT CONNECTED", 1, wifiOn ? 0x2564 : 0xFA08);
  }

  // Tile 1: Bluetooth
  {
    int x = 123, y = 161-offset;
    int bCount = bleCount() + (blePhoneConnected() ? 1 : 0);
    bool active = (bCount > 0);
    card(x, y, 111, 62, active ? (darkTheme ? 0x0940 : 0xD753) : uiCard());
    uint16_t fg = active ? (darkTheme ? 0x7FE0 : 0x2400) : uiFg();
    drawBluetoothStateIcon(display, x + 36, y + 10, fg, active, 20, 20);
    label(x + 62, y + 12, String(bCount), 2, fg);
    centeredLabel(x, y + 38, 111, String(bCount) + " CONNECTED", 1, fg);
  }

  // Tile 2: GPS
  {
    int x = 6, y = 229-offset;
    bool locked = ride.gpsFixed;
    card(x, y, 111, 62, locked ? (darkTheme ? 0x0940 : 0xD753) : uiCard());
    uint16_t fg = locked ? (darkTheme ? 0x7FE0 : 0x2400) : uiFg();
    drawSatelliteIcon(display, x + 36, y + 10, fg, 20, 20);
    label(x + 62, y + 12, String(startSatellites()), 2, fg);
    centeredLabel(x, y + 38, 111, locked ? "SAT LOCKED" : "SEARCHING", 1, fg);
  }

  // Tile 3: Theme Toggle
  {
    int x = 123, y = 229-offset;
    card(x, y, 111, 62, uiCard());
    drawCustomIcon(display, x + 45, y + 10, uiFg(), CustomIcon::themeSwitcherIcon, 20, 20);
    centeredLabel(x, y + 38, 111, darkTheme ? "DARK MODE" : "LIGHT MODE", 1, uiFg());
  }

  // Tile 4: System Diagnostics
  {
    int x = 6, y = 297-offset;
    card(x, y, 111, 62, uiCard());
    drawCustomIcon(display, x + 45, y + 10, uiFg(), CustomIcon::systemIcon, 20, 20);
    centeredLabel(x, y + 38, 111, "SYSTEM", 1, uiFg());
  }

  // Tile 5: Configuration
  {
    int x = 123, y = 297-offset;
    card(x, y, 111, 62, uiCard());
    drawCustomIcon(display, x + 45, y + 10, uiFg(), CustomIcon::configureIcon, 20, 20);
    centeredLabel(x, y + 38, 111, "CONFIGURE", 1, uiFg());
  }

  // Tile 6: Lock Screen
  {
    int x = 6, y = 365-offset;
    card(x, y, 111, 62, uiCard());
    drawCustomIcon(display, x + 45, y + 10, uiFg(), CustomIcon::lockIcon, 20, 20);
    centeredLabel(x, y + 38, 111, "LOCK SCREEN", 1, uiFg());
  }

  // Tile 7: Power Off
  {
    int x = 123, y = 365-offset;
    card(x, y, 111, 62, uiCard());
    drawCustomIcon(display, x + 45, y + 10, 0xF800, CustomIcon::powerIcon, 20, 20);
    centeredLabel(x, y + 38, 111, "POWER OFF", 1, 0xF800);
  }'''

new_tiles = '''  // 2x4 Grid of Tiles with consistent 6px horizontal & vertical gutters
  // Tile 0: Wi-Fi
  {
    int x = 6, y = 161-offset;
    card(x, y, 111, 62, uiCard());
    drawCustomIcon(display, x + 45, y + 14, uiFg(), CustomIcon::hotSpotIcon, 20, 20);
    bool wifiOn = (WiFi.getMode() != WIFI_OFF);
    centeredLabel(x, y + 42, 111, wifiOn ? "HOTSPOT ACTIVE" : "NOT CONNECTED", 1, wifiOn ? 0x2564 : 0xFA08);
  }

  // Tile 1: Bluetooth
  {
    int x = 123, y = 161-offset;
    int bCount = bleCount() + (blePhoneConnected() ? 1 : 0);
    bool active = (bCount > 0);
    card(x, y, 111, 62, active ? (darkTheme ? 0x0940 : 0xD753) : uiCard());
    uint16_t fg = active ? (darkTheme ? 0x7FE0 : 0x2400) : uiFg();
    drawBluetoothStateIcon(display, x + 36, y + 14, fg, active, 20, 20);
    label(x + 62, y + 16, String(bCount), 2, fg);
    centeredLabel(x, y + 42, 111, String(bCount) + " CONNECTED", 1, fg);
  }

  // Tile 2: GPS
  {
    int x = 6, y = 229-offset;
    bool locked = ride.gpsFixed;
    card(x, y, 111, 62, locked ? (darkTheme ? 0x0940 : 0xD753) : uiCard());
    uint16_t fg = locked ? (darkTheme ? 0x7FE0 : 0x2400) : uiFg();
    drawSatelliteIcon(display, x + 36, y + 14, fg, 20, 20);
    label(x + 62, y + 16, String(startSatellites()), 2, fg);
    centeredLabel(x, y + 42, 111, locked ? "SAT LOCKED" : "SEARCHING", 1, fg);
  }

  // Tile 3: Theme Toggle
  {
    int x = 123, y = 229-offset;
    card(x, y, 111, 62, uiCard());
    drawCustomIcon(display, x + 45, y + 14, uiFg(), CustomIcon::themeSwitcherIcon, 20, 20);
    centeredLabel(x, y + 42, 111, darkTheme ? "DARK MODE" : "LIGHT MODE", 1, uiFg());
  }

  // Tile 4: System Diagnostics
  {
    int x = 6, y = 297-offset;
    card(x, y, 111, 62, uiCard());
    drawCustomIcon(display, x + 45, y + 14, uiFg(), CustomIcon::systemIcon, 20, 20);
    centeredLabel(x, y + 42, 111, "SYSTEM", 1, uiFg());
  }

  // Tile 5: Configuration
  {
    int x = 123, y = 297-offset;
    card(x, y, 111, 62, uiCard());
    drawCustomIcon(display, x + 45, y + 14, uiFg(), CustomIcon::configureIcon, 20, 20);
    centeredLabel(x, y + 42, 111, "CONFIGURE", 1, uiFg());
  }

  // Tile 6: Lock Screen
  {
    int x = 6, y = 365-offset;
    card(x, y, 111, 62, uiCard());
    drawCustomIcon(display, x + 45, y + 14, uiFg(), CustomIcon::lockIcon, 20, 20);
    centeredLabel(x, y + 42, 111, "LOCK SCREEN", 1, uiFg());
  }

  // Tile 7: Power Off
  {
    int x = 123, y = 365-offset;
    card(x, y, 111, 62, uiCard());
    drawCustomIcon(display, x + 45, y + 14, 0xF800, CustomIcon::powerIcon, 20, 20);
    centeredLabel(x, y + 42, 111, "POWER OFF", 1, 0xF800);
  }'''

old_tiles_c = old_tiles.replace('\r\n', '\n')
new_tiles_c = new_tiles.replace('\r\n', '\n')
text_c = text.replace('\r\n', '\n')

assert old_tiles_c in text_c, 'old_tiles not found'
text_c = text_c.replace(old_tiles_c, new_tiles_c, 1)

# 2. Update circular lock button tap hitbox in quick_settings.h
old_lock_tap = '''        // Tap on circular lock button (cx = 120, cy = 224, radius = 36)
        else {
          int dx = endX - 120, dy = endY - 224;'''

new_lock_tap = '''        // Tap on circular lock button (cx = 120, cy = 246, radius = 36)
        else {
          int dx = endX - 120, dy = endY - 246;'''

assert old_lock_tap in text_c, 'old_lock_tap not found in quick_settings.h'
text_c = text_c.replace(old_lock_tap, new_lock_tap, 1)

if '\r\n' in text:
    text_c = text_c.replace('\n', '\r\n')

with open('firmware/src/quick_settings.h', 'w', encoding='utf-8') as f:
    f.write(text_c)

print('Updated quick_settings.h tiles and lock tap!')

# 3. Update Lock Screen Hero elements in firmware/src/settings_app.h
with open('firmware/src/settings_app.h', 'r', encoding='utf-8') as f:
    stext = f.read()

old_hero = '''  // Inverted downArrow chevron (up-arrow ^) above lock button centered at X = 108 (w = 24), Y = 178
  drawCustomIconFlippedV(display, 108, 178, muted, CustomIcon::downArrowIcon);

  // Circular lock button at X = 120, Y = 224, Radius = 26
  display.fillCircle(120, 224, 26, cardBg);
  display.drawCircle(120, 224, 26, darkTheme ? 0x2945 : 0xD6BA);
  // High-resolution unscaled 24x24 lock icon centered at (108, 212)
  drawCustomIcon(display, 108, 212, fg, CustomIcon::lockIconLarge);

  // Centered label at Y = 264 (increased font size: size 0 = 12px smooth anti-aliased font)
  centeredLabel(0, 264, 240, "Swipe up to unlock", 0, fg);'''

new_hero = '''  // Inverted downArrow chevron (up-arrow ^) above lock button centered at X = 108 (w = 24), Y = 200
  drawCustomIconFlippedV(display, 108, 200, muted, CustomIcon::downArrowIcon);

  // Circular lock button at X = 120, Y = 246, Radius = 26
  display.fillCircle(120, 246, 26, cardBg);
  display.drawCircle(120, 246, 26, darkTheme ? 0x2945 : 0xD6BA);
  // High-resolution unscaled 24x24 lock icon centered at (108, 234)
  drawCustomIcon(display, 108, 234, fg, CustomIcon::lockIconLarge);

  // Centered label at Y = 286 (increased font size: size 0 = 12px smooth anti-aliased font)
  centeredLabel(0, 286, 240, "Swipe up to unlock", 0, fg);'''

old_hero_c = old_hero.replace('\r\n', '\n')
new_hero_c = new_hero.replace('\r\n', '\n')
stext_c = stext.replace('\r\n', '\n')

assert old_hero_c in stext_c, 'old_hero not found'
stext_c = stext_c.replace(old_hero_c, new_hero_c, 1)

# Hitbox in settings_app.h
old_hero_tap = '''    // Only taps on circular lock button (cx = 120, cy = 224, radius = 36)
    int dx = x - 120, dy = y - 224;'''

new_hero_tap = '''    // Only taps on circular lock button (cx = 120, cy = 246, radius = 36)
    int dx = x - 120, dy = y - 246;'''

assert old_hero_tap in stext_c, 'old_hero_tap not found in settings_app.h'
stext_c = stext_c.replace(old_hero_tap, new_hero_tap, 1)

if '\r\n' in stext:
    stext_c = stext_c.replace('\n', '\r\n')

with open('firmware/src/settings_app.h', 'w', encoding='utf-8') as f:
    f.write(stext_c)

print('Updated settings_app.h lock hero screen!')
