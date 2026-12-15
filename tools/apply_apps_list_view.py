import os
import re

# 1. Update firmware.cpp in both locations
for path in ['firmware/src/firmware.cpp', 'schematikIO-Export/src/firmware.cpp']:
    with open(path, 'r', encoding='utf-8') as f:
        content = f.read()

    if 'bool appsListView=false;' not in content:
        content = content.replace('bool darkTheme=false;', 'bool darkTheme=false;\nbool appsListView=false;')

    set_apps_code = """static void setAppsListView(bool value){
  if(appsListView==value)return;
  appsListView=value;
  Preferences p;
  if(p.begin("cyclo",false)){
    if(p.putBool("appsList",value)!=1)Serial.println("Apps layout save failed");
    p.end();
  }else Serial.println("Apps layout storage unavailable");
}
"""
    if 'setAppsListView' not in content:
        target = 'else Serial.println("Theme storage unavailable");\n}'
        replacement = 'else Serial.println("Theme storage unavailable");\n}\n\n' + set_apps_code
        assert target in content, f'Target not found in {path}'
        content = content.replace(target, replacement)

    if 'appsListView = prefs.getBool("appsList"' not in content:
        target2 = 'darkTheme = prefs.getBool("darkTheme", false);'
        replacement2 = 'darkTheme = prefs.getBool("darkTheme", false);\n    appsListView = prefs.getBool("appsList", false);'
        assert target2 in content, f'Target2 not found in {path}'
        content = content.replace(target2, replacement2)

    with open(path, 'w', encoding='utf-8') as f:
        f.write(content)
    print('Updated', path)

# 2. Update settings_app.h in both locations
for path in ['firmware/src/settings_app.h', 'schematikIO-Export/src/settings_app.h']:
    with open(path, 'r', encoding='utf-8') as f:
        content = f.read()

    # Forward declaration
    if 'extern bool appsListView;' not in content:
        content = content.replace(
            'static void setDarkTheme(bool value);',
            'static void setDarkTheme(bool value);\nstatic void setAppsListView(bool value);\nextern bool appsListView;'
        )

    # In drawThemeSettings (SET_THEME):
    theme_old = """    // 2. System Font Card (y = 122, h = 48)
    display.fillRoundRect(6, 122, 228, 48, 12, uiCard());
    drawCustomIcon(display, 16, 135, uiFg(), CustomIcon::fontIcon, 22, 22);
    label(46, 130, "System Font", 1, uiFg());
    label(46, 146, SYSTEM_FONT_NAMES[activeFontId], 0, 0x34C2);
    drawCustomIcon(display, 212, 138, uiMuted(), CustomIcon::goNextIcon, 16, 16);

    // 3. Info Note Card (y = 178, h = 64)
    display.fillRoundRect(6, 178, 228, 64, 12, uiCard());
    label(16, 190, "Dynamic Font Engine", 1, uiFg());
    label(16, 206, "Typography updates across all", 0, uiMuted());
    label(16, 220, "dashboards, maps, and menus.", 0, uiMuted());"""

    theme_new = """    // 2. System Font Card (y = 120, h = 48)
    display.fillRoundRect(6, 120, 228, 48, 12, uiCard());
    drawCustomIcon(display, 16, 133, uiFg(), CustomIcon::fontIcon, 22, 22);
    label(46, 128, "System Font", 1, uiFg());
    label(46, 144, SYSTEM_FONT_NAMES[activeFontId], 0, 0x34C2);
    drawCustomIcon(display, 212, 136, uiMuted(), CustomIcon::goNextIcon, 16, 16);

    // 3. Apps Screen Layout Card (y = 174, h = 48)
    display.fillRoundRect(6, 174, 228, 48, 12, uiCard());
    drawCustomIcon(display, 16, 187, uiFg(), CustomIcon::allAppsIcon, 22, 22);
    label(46, 182, "Apps Layout", 1, uiFg());
    label(46, 198, appsListView ? "Single column list" : "2-column icon grid", 0, uiMuted());

    // Toggle pill for Apps Layout (Grid / List)
    int tx2 = 166, ty2 = 185, tw2 = 56, th2 = 26;
    uint16_t toggleBg2 = appsListView ? 0x34C2 : (darkTheme ? 0x3A4B : 0xBDD7);
    display.fillRoundRect(tx2, ty2, tw2, th2, 13, toggleBg2);
    int circleX2 = appsListView ? (tx2 + tw2 - 13) : (tx2 + 13);
    display.fillCircle(circleX2, ty2 + 13, 10, 0xFFFF);
    label(appsListView ? (tx2 + 6) : (tx2 + 25), ty2 + 8, appsListView ? "LIST" : "GRID", 0, 0xFFFF);

    // 4. Info Note Card (y = 228, h = 48)
    display.fillRoundRect(6, 228, 228, 48, 12, uiCard());
    label(16, 236, "Theme & Appearance", 1, uiFg());
    label(16, 252, "Customize look, typography & launcher.", 0, uiMuted());"""

    if theme_old in content:
        content = content.replace(theme_old, theme_new)

    tap_old = """  else if (settingsPage == SET_THEME) {
    if (x >= 6 && x < 234 && y >= 66 && y < 114) {
      setDarkTheme(!darkTheme);
      uiRevision++;
    } else if (x >= 6 && x < 234 && y >= 122 && y < 170) {
      settingsPage = SET_FONT;
      uiRevision++;
    }
  }"""

    tap_new = """  else if (settingsPage == SET_THEME) {
    if (x >= 6 && x < 234 && y >= 66 && y < 114) {
      setDarkTheme(!darkTheme);
      uiRevision++;
    } else if (x >= 6 && x < 234 && y >= 120 && y < 168) {
      settingsPage = SET_FONT;
      uiRevision++;
    } else if (x >= 6 && x < 234 && y >= 174 && y < 222) {
      setAppsListView(!appsListView);
      uiRevision++;
    }
  }"""

    if tap_old in content:
        content = content.replace(tap_old, tap_new)

    with open(path, 'w', encoding='utf-8') as f:
        f.write(content)
    print('Updated', path)

# 3. Update quick_settings.h in both locations
for path in ['firmware/src/quick_settings.h', 'schematikIO-Export/src/quick_settings.h']:
    with open(path, 'r', encoding='utf-8') as f:
        content = f.read()

    # Forward declaration of appsListView if needed
    if 'extern bool appsListView;' not in content:
        content = content.replace('int appsScroll = 0;', 'extern bool appsListView;\nint appsScroll = 0;')

    # 3A. Remove scrollbar in drawLibrary() routes detail (lines ~370-376)
    sb1_old = """      // Scrollbar on the right edge
      const int routeMaxScroll = 120;
      if (routeMaxScroll > 0) {
        int thumbH = 40;
        int thumbY = 32 + (archiveScroll * (250 - thumbH) / routeMaxScroll);
        display.fillRoundRect(236, thumbY, 3, thumbH, 1, uiMuted());
      }"""
    assert sb1_old in content, f'sb1_old not found in {path}'
    content = content.replace(sb1_old, '// Scrollbar removed per user design request')

    # 3B. Remove scrollbar in drawLibrary() activities detail (lines ~520-525)
    sb2_old = """    // Scrollbar on the right edge
    if (ARCHIVE_MAX_SCROLL > 0) {
      int thumbH = 40;
      int thumbY = 70 + (archiveScroll * (216 - thumbH) / ARCHIVE_MAX_SCROLL);
      display.fillRoundRect(236, thumbY, 3, thumbH, 1, uiMuted());
    }"""
    assert sb2_old in content, f'sb2_old not found in {path}'
    content = content.replace(sb2_old, '// Scrollbar removed per user design request')

    # 3C. Update drawHomeSubpage() HOME_APPS with List / Grid view and remove scrollbar (lines ~1365-1390)
    apps_draw_old = """    const int R = 38;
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
    }

    // Scrollbar indicator
    const int maxS = MAX_APPS_SCROLL;
    if (maxS > 0) {
      int trackH = 290 - 58 - 36;
      int thumbY = 58 + (appsScroll * trackH) / maxS;
      display.fillRoundRect(236, thumbY, 3, 36, 1, uiMuted());
    }"""

    apps_draw_new = """    if (appsListView) {
      // LIST VIEW: 1 app per row, button with label beside in row, column layout
      const int rowH = 48;
      const int rowPitch = 56;

      for (int i = 0; i < kNumApps; i++) {
        int cardY = 66 + i * rowPitch - appsScroll;
        if (cardY + rowH < 56 || cardY > 290) continue;

        display.fillRoundRect(6, cardY, 228, rowH, 12, uiCard());
        if (!darkTheme) display.drawRoundRect(6, cardY, 228, rowH, 12, 0xD69A);

        // Circular colored app button on the left (R = 17, diameter 34)
        int btnCx = 28;
        int btnCy = cardY + rowH / 2;
        int btnR = 17;
        display.fillCircle(btnCx, btnCy, btnR, kApps[i].color);
        drawCustomIcon(display, btnCx - 12, btnCy - 12, 0xFFFF, kApps[i].icon, 24, 24);

        // App label beside button in row
        label(54, cardY + 16, kApps[i].name, 1, uiFg());

        // goNext chevron on the right
        drawCustomIcon(display, 212, cardY + 16, uiMuted(), CustomIcon::goNextIcon, 16, 16);
      }
    } else {
      // GRID VIEW: 2-column icon grid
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
      }
    }"""

    assert apps_draw_old in content, f'apps_draw_old not found in {path}'
    content = content.replace(apps_draw_old, apps_draw_new)

    # 3D. Update quickTap for HOME_APPS to handle both list and grid
    tap_apps_old = """    if(homePage==HOME_APPS){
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
        if (inCircle || inLabel) {
          if(i == 0){ // Maps
            if(ride.gpsFixed && isfinite(ride.lat) && isfinite(ride.lon) && ride.lat != 0.0){
              mapViewerLat = ride.lat;
              mapViewerLon = ride.lon;
            }
            g_mapCache.updatePosition(mapViewerLat, mapViewerLon);
            homePage = HOME_MAPS;
            uiRevision++;
          }
          else if(i == 1){ // Compass
            homePage = HOME_COMPASS;
            uiRevision++;
          }
          else if(i == 2){ // My Activities
            openLibrary(HOME_ACTIVITY);
          }
          else if(i == 3){ // Past Routes
            openLibrary(HOME_ROUTES);
          }
          else if(i == 4){ // Settings
            homePage = HOME_SETTINGS;
            settingsPage = SET_MAIN;
            settingsScroll = 0;
            uiRevision++;
          }
          else if(i == 5){ // Activity Settings
            homePage = HOME_ACTIVITY_SETTINGS;
            uiRevision++;
          }
          else if(i == 6){ // My Files
            openBrowser("/");
          }
          return;
        }
      }
      return;
    }"""

    tap_apps_new = """    if(homePage==HOME_APPS){
      if(y < 56 || y >= 290) return;
      int hitApp = -1;
      if (appsListView) {
        const int rowH = 48;
        const int rowPitch = 56;
        for (int i = 0; i < 7; i++) {
          int cardY = 66 + i * rowPitch - appsScroll;
          if (x >= 6 && x <= 234 && y >= cardY && y <= cardY + rowH) {
            hitApp = i;
            break;
          }
        }
      } else {
        for(int i = 0; i < 7; i++){
          int col = i % 2;
          int row = i / 2;
          int cx = (col == 0) ? 68 : 172;
          int cy = 102 + row * 114 - appsScroll;
          int dx = x - cx;
          int dy = y - cy;
          bool inCircle = (dx * dx + dy * dy <= 44 * 44);
          bool inLabel = (abs(dx) <= 58 && (y >= cy + 34 && y <= cy + 64));
          if (inCircle || inLabel) {
            hitApp = i;
            break;
          }
        }
      }
      if (hitApp >= 0) {
        if(hitApp == 0){ // Maps
          if(ride.gpsFixed && isfinite(ride.lat) && isfinite(ride.lon) && ride.lat != 0.0){
            mapViewerLat = ride.lat;
            mapViewerLon = ride.lon;
          }
          g_mapCache.updatePosition(mapViewerLat, mapViewerLon);
          homePage = HOME_MAPS;
          uiRevision++;
        }
        else if(hitApp == 1){ // Compass
          homePage = HOME_COMPASS;
          uiRevision++;
        }
        else if(hitApp == 2){ // My Activities
          openLibrary(HOME_ACTIVITY);
        }
        else if(hitApp == 3){ // Past Routes
          openLibrary(HOME_ROUTES);
        }
        else if(hitApp == 4){ // Settings
          homePage = HOME_SETTINGS;
          settingsPage = SET_MAIN;
          settingsScroll = 0;
          uiRevision++;
        }
        else if(hitApp == 5){ // Activity Settings
          homePage = HOME_ACTIVITY_SETTINGS;
          uiRevision++;
        }
        else if(hitApp == 6){ // My Files
          openBrowser("/");
        }
        return;
      }
    }"""

    assert tap_apps_old in content, f'tap_apps_old not found in {path}'
    content = content.replace(tap_apps_old, tap_apps_new)

    # 3E. Update drag gesture constraint for HOME_APPS
    drag_old = """      } else if(welcomeOpen && !quickOpen && homePage == HOME_APPS){
        int offset=constrain(startScroll+startY-y,0,MAX_APPS_SCROLL);
        if(offset!=appsScroll){appsScroll=offset;uiRevision++;}"""

    drag_new = """      } else if(welcomeOpen && !quickOpen && homePage == HOME_APPS){
        int maxS = appsListView ? 180 : MAX_APPS_SCROLL;
        int offset=constrain(startScroll+startY-y,0,maxS);
        if(offset!=appsScroll){appsScroll=offset;uiRevision++;}"""

    assert drag_old in content, f'drag_old not found in {path}'
    content = content.replace(drag_old, drag_new)

    # 3F. Remove scrollbar in Quick Settings drawer (line ~2818)
    sb4_old = """  // Small position indicator; all settings remain reachable above the fixed tray.
  display.fillRoundRect(236,32+quickScroll*174/140,3,40,1,uiMuted());"""
    assert sb4_old in content, f'sb4_old not found in {path}'
    content = content.replace(sb4_old, '  // Scrollbar removed per user design request')

    with open(path, 'w', encoding='utf-8') as f:
        f.write(content)
    print('Updated', path)

print('All files successfully updated!')
