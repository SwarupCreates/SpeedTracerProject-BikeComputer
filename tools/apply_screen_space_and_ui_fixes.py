# Screen Space and UI Polish Apply Script
import os, sys

def patch_quick_settings(filepath):
    print(f'Patching {filepath}...')
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read()

    # 1. Enlarge clock unconditionally in drawHomeClockWidget
    old_clock = '''  if (activeFontId == FONT_GOOGLE_SANS) {
    // Large 56px smooth Google Sans digits centered at Y = 44 (height 44px)
    drawSmoothClock56(44, local.tm_hour, local.tm_min, fg);
    centeredLabel(0, 96, DISP_W, dateStr, 0, fg);
  } else {
    // Enlarged smooth digits with active theme font (height 28px) at Y = 48
    centeredLabel(0, 48, DISP_W, timeBuf, 3, fg);
    centeredLabel(0, 90, DISP_W, dateStr, 0, fg);
  }'''
    new_clock = '''  // Large 56px smooth digits centered at Y = 38 (height 44px)
  drawSmoothClock56(38, local.tm_hour, local.tm_min, fg);
  centeredLabel(0, 90, DISP_W, dateStr, 0, fg);'''
    assert old_clock in content, 'old_clock not found'
    content = content.replace(old_clock, new_clock, 1)

    # 2. GPS pill satellite count enlarged to size 3 & vertically centered, switch icon grey (uiMuted)
    old_row1 = '''    // Row 1 Left: GPS Status Pill
    display.fillRoundRect(8, 126, 108, 54, 27, gpsBg);
    String satStr = (countValid && sats > 0) ? String(sats) : (gpsDataReady ? "0" : "--");
    int satNumW = textWidth(satStr, 2);
    int totalGpsW = 26 + 8 + satNumW;
    int gpsStartX = 8 + (108 - totalGpsW) / 2;
    drawCustomIcon(display, gpsStartX, 126 + 14, gpsFg, CustomIcon::satelliteIconLarge, 26, 26);
    label(gpsStartX + 26 + 8, 126 + 18, satStr, 2, gpsFg);

    // Row 1 Right: Sport Switcher Pill (108x54, R=27)
    display.fillRoundRect(124, 126, 108, 54, 27, uiCard());
    int switchStartX = 124 + (108 - (24 + 12 + 24)) / 2;
    uint16_t sportAltColor = darkTheme ? 0x475F : 0x034E;
    drawCustomIcon(display, switchStartX, 126 + 15, sportAltColor, runningMode ? CustomIcon::bikeIcon : CustomIcon::runIcon, 24, 24);
    drawCustomIcon(display, switchStartX + 24 + 12, 126 + 15, uiFg(), CustomIcon::switchIcon, 24, 24);'''

    new_row1 = '''    // Row 1 Left: GPS Status Pill
    display.fillRoundRect(8, 126, 108, 54, 27, gpsBg);
    String satStr = (countValid && sats > 0) ? String(sats) : (gpsDataReady ? "0" : "--");
    int satNumW = textWidth(satStr, 3);
    int iconW = 28;
    int gap = 8;
    int totalGpsW = iconW + gap + satNumW;
    int gpsStartX = 8 + (108 - totalGpsW) / 2;
    drawCustomIcon(display, gpsStartX, 126 + 13, gpsFg, CustomIcon::satelliteIconLarge, iconW, iconW);
    label(gpsStartX + iconW + gap, 126 + 17, satStr, 3, gpsFg);

    // Row 1 Right: Sport Switcher Pill (108x54, R=27)
    display.fillRoundRect(124, 126, 108, 54, 27, uiCard());
    int switchStartX = 124 + (108 - (24 + 12 + 24)) / 2;
    uint16_t sportAltColor = darkTheme ? 0x475F : 0x034E;
    drawCustomIcon(display, switchStartX, 126 + 15, sportAltColor, runningMode ? CustomIcon::bikeIcon : CustomIcon::runIcon, 24, 24);
    drawCustomIcon(display, switchStartX + 24 + 12, 126 + 15, uiMuted(), CustomIcon::switchIcon, 24, 24);'''
    assert old_row1 in content, 'old_row1 not found'
    content = content.replace(old_row1, new_row1, 1)

    # 3. globalBack for HOME_SETTINGS
    old_back = '''    else if(homePage == HOME_APPS) {
      homePage = HOME_MAIN;
      appsScroll = 0;
    }'''
    new_back = '''    else if(homePage == HOME_APPS) {
      homePage = HOME_MAIN;
      appsScroll = 0;
    }
    else if(homePage == HOME_SETTINGS) {
      if (settingsPage != SET_MAIN) {
        if (settingChangePin) { settingChangePin = false; pinInput = ""; secMessage = ""; }
        else if (settingFormatConfirm) { settingFormatConfirm = false; }
        else if (settingsPage == SET_FONT) { settingsPage = SET_THEME; }
        else if (settingsPage == SET_THEME) { settingsPage = SET_MAIN; settingsScroll = 0; }
        else { settingsPage = SET_MAIN; settingsScroll = 0; }
      } else {
        homePage = HOME_APPS;
        settingsScroll = 0;
      }
    }'''
    assert old_back in content, 'old_back not found'
    content = content.replace(old_back, new_back, 1)

    # 4. Remove drawScreenHeader from drawLibrary()
    old_lib = '''    drawScreenHeader(routes ? "SAVED ROUTES" : "MY ACTIVITIES", routes ? CustomIcon::routeMapIcon : CustomIcon::historyIcon, true);

  if(!libraryCount){
    card(6,76,228,150,uiCard());
    drawCustomIcon(display,108,105,uiMuted(),routes?CustomIcon::routeMapIcon:CustomIcon::historyIcon);
    centeredLabel(6,140,228,libraryMessage.length()?libraryMessage:routes?"No saved routes":"No saved activities",1,uiMuted());
    centeredLabel(6,168,228,routes?"Add routes to SD /routes":"Finish and save an activity",1,uiMuted());
  }
  for(int i=0;i<libraryCount;i++){
    int y=68+i*44;card(6,y,228,40,uiCard());
    drawCustomIcon(display,14,y+12,TEAL,routes?CustomIcon::routeMapIcon:CustomIcon::historyIcon);
    String title=libraryNames[i];title.replace(".fit","");title.replace(".json","");title.replace(".gpx","");
    label(38,y+5,fitBrowserText(title,184),1);
    label(38,y+23,routes?"Route - tap to view":libraryNames[i].startsWith("run-")?"Run - tap to view":"Ride - tap to view",1,uiMuted());
  }'''

    new_lib = '''  statusBar();

  if(!libraryCount){
    card(6,42,228,150,uiCard());
    drawCustomIcon(display,108,71,uiMuted(),routes?CustomIcon::routeMapIcon:CustomIcon::historyIcon);
    centeredLabel(6,106,228,libraryMessage.length()?libraryMessage:routes?"No saved routes":"No saved activities",1,uiMuted());
    centeredLabel(6,134,228,routes?"Add routes to SD /routes":"Finish and save an activity",1,uiMuted());
  }
  for(int i=0;i<libraryCount;i++){
    int y=34+i*44;card(6,y,228,40,uiCard());
    drawCustomIcon(display,14,y+12,TEAL,routes?CustomIcon::routeMapIcon:CustomIcon::historyIcon);
    String title=libraryNames[i];title.replace(".fit","");title.replace(".json","");title.replace(".gpx","");
    label(38,y+5,fitBrowserText(title,184),1);
    label(38,y+23,routes?"Route - tap to view":libraryNames[i].startsWith("run-")?"Run - tap to view":"Ride - tap to view",1,uiMuted());
  }'''
    assert old_lib in content, 'old_lib not found'
    content = content.replace(old_lib, new_lib, 1)

    # 4b. Adjust libraryTap
    old_lib_tap = '''  int row=(y-68)/44;
  if(y>=68 && row>=0 && row<libraryCount && y<68+row*44+40){'''
    new_lib_tap = '''  int row=(y-34)/44;
  if(y>=34 && row>=0 && row<libraryCount && y<34+row*44+40){'''
    assert old_lib_tap in content, 'old_lib_tap not found'
    content = content.replace(old_lib_tap, new_lib_tap, 1)

    # 5. Remove drawScreenHeader from drawActivitySettingsApp
    old_act_set = '''static void drawActivitySettingsApp() {
  drawScreenHeader("ACTIVITY SETTINGS", CustomIcon::configureIcon, true);

  // Tile 1: Ride Max Speed (Gauge limit)
  int y = 62;
  card(6, y, 228, 42, uiCard());
  drawBikeIcon(display, 16, y + 10, TEAL);
  label(44, y + 6, "RIDE MAX SPEED", 1, uiFg());
  label(44, y + 22, String((int)cfg.maxSpeedRide) + " KM/H (Gauge)", 1, uiMuted());
  display.fillRoundRect(152, y + 7, 30, 28, 6, darkTheme ? 0x2124 : 0xCE79);
  display.drawRoundRect(152, y + 7, 30, 28, 6, darkTheme ? 0x2945 : 0xB596);
  centeredLabel(152, y + 13, 30, "-", 2, uiFg());
  display.fillRoundRect(190, y + 7, 30, 28, 6, darkTheme ? 0x2124 : 0xCE79);
  display.drawRoundRect(190, y + 7, 30, 28, 6, darkTheme ? 0x2945 : 0xB596);
  centeredLabel(190, y + 13, 30, "+", 2, uiFg());

  // Tile 2: Run Max Speed (Gauge limit)
  y = 108;
  card(6, y, 228, 42, uiCard());
  drawCustomIcon(display, 16, y + 10, ORANGE, CustomIcon::runIcon);
  label(44, y + 6, "RUN MAX SPEED", 1, uiFg());
  label(44, y + 22, String((int)cfg.maxSpeedRun) + " KM/H (Gauge)", 1, uiMuted());
  display.fillRoundRect(152, y + 7, 30, 28, 6, darkTheme ? 0x2124 : 0xCE79);
  display.drawRoundRect(152, y + 7, 30, 28, 6, darkTheme ? 0x2945 : 0xB596);
  centeredLabel(152, y + 13, 30, "-", 2, uiFg());
  display.fillRoundRect(190, y + 7, 30, 28, 6, darkTheme ? 0x2124 : 0xCE79);
  display.drawRoundRect(190, y + 7, 30, 28, 6, darkTheme ? 0x2945 : 0xB596);
  centeredLabel(190, y + 13, 30, "+", 2, uiFg());

  // Tile 3: Sport Mode Toggle
  y = 154;
  card(6, y, 228, 42, uiCard());
  drawCustomIcon(display, 16, y + 10, uiFg(), runningMode ? CustomIcon::runIcon : CustomIcon::bikeIcon);
  label(44, y + 6, "ACTIVE SPORT", 1, uiFg());
  label(44, y + 22, runningMode ? "Running Mode" : "Cycling Mode", 1, uiMuted());
  display.fillRoundRect(152, y + 7, 68, 28, 14, runningMode ? ORANGE : TEAL);
  centeredLabel(152, y + 14, 68, runningMode ? "RUN" : "RIDE", 1, 0xFFFF);

  // Tile 4: Countdown Timer (3s / 5s / 10s)
  y = 200;
  card(6, y, 228, 42, uiCard());
  drawCustomIcon(display, 16, y + 10, 0xFA40, CustomIcon::routeMapIcon);
  label(44, y + 6, "START COUNTDOWN", 1, uiFg());
  label(44, y + 22, "Timer before activity starts", 1, uiMuted());
  display.fillRoundRect(152, y + 7, 68, 28, 14, 0xFA40);
  centeredLabel(152, y + 14, 68, String(cfg.countdownSec) + " SEC", 1, 0xFFFF);

  // Tile 5: Speed Deadzone info
  y = 246;
  card(6, y, 228, 38, uiCard());
  drawSatelliteIcon(display, 16, y + 10, uiFg());
  label(44, y + 6, "GPS SPEED DEADZONE", 1, uiFg());
  label(44, y + 20, runningMode ? "Run: < 0.8 km/h clamped to 0" : "Ride: < 1.0 km/h clamped to 0", 1, uiMuted());
}'''

    new_act_set = '''static void drawActivitySettingsApp() {
  statusBar();

  // Tile 1: Ride Max Speed (Gauge limit)
  int y = 34;
  card(6, y, 228, 42, uiCard());
  drawBikeIcon(display, 16, y + 10, TEAL);
  label(44, y + 6, "RIDE MAX SPEED", 1, uiFg());
  label(44, y + 22, String((int)cfg.maxSpeedRide) + " KM/H (Gauge)", 1, uiMuted());
  display.fillRoundRect(152, y + 7, 30, 28, 6, darkTheme ? 0x2124 : 0xCE79);
  display.drawRoundRect(152, y + 7, 30, 28, 6, darkTheme ? 0x2945 : 0xB596);
  centeredLabel(152, y + 13, 30, "-", 2, uiFg());
  display.fillRoundRect(190, y + 7, 30, 28, 6, darkTheme ? 0x2124 : 0xCE79);
  display.drawRoundRect(190, y + 7, 30, 28, 6, darkTheme ? 0x2945 : 0xB596);
  centeredLabel(190, y + 13, 30, "+", 2, uiFg());

  // Tile 2: Run Max Speed (Gauge limit)
  y = 82;
  card(6, y, 228, 42, uiCard());
  drawCustomIcon(display, 16, y + 10, ORANGE, CustomIcon::runIcon);
  label(44, y + 6, "RUN MAX SPEED", 1, uiFg());
  label(44, y + 22, String((int)cfg.maxSpeedRun) + " KM/H (Gauge)", 1, uiMuted());
  display.fillRoundRect(152, y + 7, 30, 28, 6, darkTheme ? 0x2124 : 0xCE79);
  display.drawRoundRect(152, y + 7, 30, 28, 6, darkTheme ? 0x2945 : 0xB596);
  centeredLabel(152, y + 13, 30, "-", 2, uiFg());
  display.fillRoundRect(190, y + 7, 30, 28, 6, darkTheme ? 0x2124 : 0xCE79);
  display.drawRoundRect(190, y + 7, 30, 28, 6, darkTheme ? 0x2945 : 0xB596);
  centeredLabel(190, y + 13, 30, "+", 2, uiFg());

  // Tile 3: Sport Mode Toggle
  y = 130;
  card(6, y, 228, 42, uiCard());
  drawCustomIcon(display, 16, y + 10, uiFg(), runningMode ? CustomIcon::runIcon : CustomIcon::bikeIcon);
  label(44, y + 6, "ACTIVE SPORT", 1, uiFg());
  label(44, y + 22, runningMode ? "Running Mode" : "Cycling Mode", 1, uiMuted());
  display.fillRoundRect(152, y + 7, 68, 28, 14, runningMode ? ORANGE : TEAL);
  centeredLabel(152, y + 14, 68, runningMode ? "RUN" : "RIDE", 1, 0xFFFF);

  // Tile 4: Countdown Timer (3s / 5s / 10s)
  y = 178;
  card(6, y, 228, 42, uiCard());
  drawCustomIcon(display, 16, y + 10, 0xFA40, CustomIcon::routeMapIcon);
  label(44, y + 6, "START COUNTDOWN", 1, uiFg());
  label(44, y + 22, "Timer before activity starts", 1, uiMuted());
  display.fillRoundRect(152, y + 7, 68, 28, 14, 0xFA40);
  centeredLabel(152, y + 14, 68, String(cfg.countdownSec) + " SEC", 1, 0xFFFF);

  // Tile 5: Speed Deadzone info
  y = 226;
  card(6, y, 228, 38, uiCard());
  drawSatelliteIcon(display, 16, y + 10, uiFg());
  label(44, y + 6, "GPS SPEED DEADZONE", 1, uiFg());
  label(44, y + 20, runningMode ? "Run: < 0.8 km/h clamped to 0" : "Ride: < 1.0 km/h clamped to 0", 1, uiMuted());
}'''
    assert old_act_set in content, 'old_act_set not found'
    content = content.replace(old_act_set, new_act_set, 1)

    # 5b. tapActivitySettings adjustments
    old_tap_act = '''static void tapActivitySettings(int x, int y) {
  if (y < 56 && x < 48) {
    homePage = HOME_APPS;
    uiRevision++;
    return;
  }

  // Tile 1: Ride Max Speed (y=68..120)
  if (y >= 68 && y < 120) {
    if (x >= 140 && x < 184) {
      cfg.maxSpeedRide = max(20.0f, cfg.maxSpeedRide - 5.0f);
      saveActivityConfig();
      uiRevision++;
    } else if (x >= 184 && x < 232) {
      cfg.maxSpeedRide = min(120.0f, cfg.maxSpeedRide + 5.0f);
      saveActivityConfig();
      uiRevision++;
    }
    return;
  }

  // Tile 2: Run Max Speed (y=126..178)
  if (y >= 126 && y < 178) {
    if (x >= 140 && x < 184) {
      cfg.maxSpeedRun = max(10.0f, cfg.maxSpeedRun - 2.0f);
      saveActivityConfig();
      uiRevision++;
    } else if (x >= 184 && x < 232) {
      cfg.maxSpeedRun = min(40.0f, cfg.maxSpeedRun + 2.0f);
      saveActivityConfig();
      uiRevision++;
    }
    return;
  }

  // Tile 3: Active Sport Toggle (y=154..196)
  if (y >= 154 && y < 196) {
    runningMode = !runningMode;
    saveActivityConfig();
    uiRevision++;
    return;
  }

  // Tile 4: Start Countdown Toggle (y=200..242)
  if (y >= 200 && y < 242) {
    if (cfg.countdownSec == 3) cfg.countdownSec = 5;
    else if (cfg.countdownSec == 5) cfg.countdownSec = 10;
    else cfg.countdownSec = 3;
    saveActivityConfig();
    uiRevision++;
    return;
  }
}'''

    new_tap_act = '''static void tapActivitySettings(int x, int y) {
  // Tile 1: Ride Max Speed (y=34..78)
  if (y >= 34 && y < 78) {
    if (x >= 140 && x < 184) {
      cfg.maxSpeedRide = max(20.0f, cfg.maxSpeedRide - 5.0f);
      saveActivityConfig();
      uiRevision++;
    } else if (x >= 184 && x < 232) {
      cfg.maxSpeedRide = min(120.0f, cfg.maxSpeedRide + 5.0f);
      saveActivityConfig();
      uiRevision++;
    }
    return;
  }

  // Tile 2: Run Max Speed (y=82..126)
  if (y >= 82 && y < 126) {
    if (x >= 140 && x < 184) {
      cfg.maxSpeedRun = max(10.0f, cfg.maxSpeedRun - 2.0f);
      saveActivityConfig();
      uiRevision++;
    } else if (x >= 184 && x < 232) {
      cfg.maxSpeedRun = min(40.0f, cfg.maxSpeedRun + 2.0f);
      saveActivityConfig();
      uiRevision++;
    }
    return;
  }

  // Tile 3: Active Sport Toggle (y=130..174)
  if (y >= 130 && y < 174) {
    runningMode = !runningMode;
    saveActivityConfig();
    uiRevision++;
    return;
  }

  // Tile 4: Start Countdown Toggle (y=178..222)
  if (y >= 178 && y < 222) {
    if (cfg.countdownSec == 3) cfg.countdownSec = 5;
    else if (cfg.countdownSec == 5) cfg.countdownSec = 10;
    else cfg.countdownSec = 3;
    saveActivityConfig();
    uiRevision++;
    return;
  }
}'''
    assert old_tap_act in content, 'old_tap_act not found'
    content = content.replace(old_tap_act, new_tap_act, 1)

    # 6. HOME_APPS: Remove drawScreenHeader and shift up to y = 34
    old_apps_draw = '''    if (appsListView) {
      // LIST VIEW: 1 app per row, large button with label beside, clean minimal background
      const int rowH = 56;
      const int rowPitch = 64;
      const int gutterX = 20;
      const int btnR = 24;
      const int btnCx = gutterX + btnR; // 44

      for (int i = 0; i < kNumApps; i++) {
        int cardY = 66 + i * rowPitch - appsScroll;
        if (cardY + rowH < 56 || cardY > 290) continue;

        // Circular colored app button on the left (R = 24, diameter 48)
        int btnCy = cardY + rowH / 2;
        display.fillCircle(btnCx, btnCy, btnR, kApps[i].color);
        drawCustomIcon(display, btnCx - 16, btnCy - 16, 0xFFFF, kApps[i].icon, 32, 32);

        // App label beside button in row (size 2 = 18pt font, more than double size 1)
        label(btnCx + btnR + 14, cardY + 20, kApps[i].name, 2, uiFg());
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
    }

    // Re-draw fixed header and status bar to cleanly clip top scroll
    display.fillRect(0, 0, DISP_W, 56, uiBg());
    statusBar(true, false);
    drawScreenHeader("All Apps", CustomIcon::allAppsIcon, false);

    // Re-draw fixed bottom nav bar to cleanly clip bottom scroll
    display.fillRect(0, 290, DISP_W, 30, uiBg());
    drawGlobalNav();'''

    new_apps_draw = '''    if (appsListView) {
      // LIST VIEW: 1 app per row, large button with label beside, clean minimal background
      const int rowH = 56;
      const int rowPitch = 64;
      const int gutterX = 20;
      const int btnR = 24;
      const int btnCx = gutterX + btnR; // 44

      for (int i = 0; i < kNumApps; i++) {
        int cardY = 34 + i * rowPitch - appsScroll;
        if (cardY + rowH < 26 || cardY > 290) continue;

        // Circular colored app button on the left (R = 24, diameter 48)
        int btnCy = cardY + rowH / 2;
        display.fillCircle(btnCx, btnCy, btnR, kApps[i].color);
        drawCustomIcon(display, btnCx - 16, btnCy - 16, 0xFFFF, kApps[i].icon, 32, 32);

        // App label beside button in row (size 2 = 18pt font, more than double size 1)
        label(btnCx + btnR + 14, cardY + 20, kApps[i].name, 2, uiFg());
      }
    } else {
      // GRID VIEW: 2-column icon grid
      const int R = 38;
      const int rowPitch = 114;

      for (int i = 0; i < kNumApps; i++) {
        int col = i % 2;
        int row = i / 2;
        int cx = (col == 0) ? 68 : 172;
        int cy = 68 + row * rowPitch - appsScroll;

        // Cull items completely offscreen
        if (cy + R + 24 < 26 || cy - R > 290) continue;

        display.fillCircle(cx, cy, R, kApps[i].color);
        drawCustomIcon(display, cx - 20, cy - 20, 0xFFFF, kApps[i].icon);
        centeredLabel(cx - 58, cy + R + 7, 116, kApps[i].name, 0, uiFg());
      }
    }

    // Re-draw status bar to cleanly clip top scroll
    display.fillRect(0, 0, DISP_W, 26, uiBg());
    statusBar(true, false);

    // Re-draw fixed bottom nav bar to cleanly clip bottom scroll
    display.fillRect(0, 290, DISP_W, 30, uiBg());
    drawGlobalNav();'''
    assert old_apps_draw in content, 'old_apps_draw not found'
    content = content.replace(old_apps_draw, new_apps_draw, 1)

    # 6b. HOME_APPS tap:
    old_apps_tap = '''    if(homePage==HOME_APPS){
      if(y < 56 || y >= 290) return;
      int hitApp = -1;
      if (appsListView) {
        const int rowH = 56;
        const int rowPitch = 64;
        for (int i = 0; i < 7; i++) {
          int cardY = 66 + i * rowPitch - appsScroll;
          if (x >= 10 && x <= 235 && y >= cardY && y <= cardY + rowH) {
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
      }'''

    new_apps_tap = '''    if(homePage==HOME_APPS){
      if(y < 26 || y >= 290) return;
      int hitApp = -1;
      if (appsListView) {
        const int rowH = 56;
        const int rowPitch = 64;
        for (int i = 0; i < 7; i++) {
          int cardY = 34 + i * rowPitch - appsScroll;
          if (x >= 10 && x <= 235 && y >= cardY && y <= cardY + rowH) {
            hitApp = i;
            break;
          }
        }
      } else {
        for(int i = 0; i < 7; i++){
          int col = i % 2;
          int row = i / 2;
          int cx = (col == 0) ? 68 : 172;
          int cy = 68 + row * 114 - appsScroll;
          int dx = x - cx;
          int dy = y - cy;
          bool inCircle = (dx * dx + dy * dy <= 44 * 44);
          bool inLabel = (abs(dx) <= 58 && (y >= cy + 34 && y <= cy + 64));
          if (inCircle || inLabel) {
            hitApp = i;
            break;
          }
        }
      }'''
    assert old_apps_tap in content, 'old_apps_tap not found'
    content = content.replace(old_apps_tap, new_apps_tap, 1)

    # 7. HOME_FILES: Remove drawScreenHeader and shift up to y = 34
    old_files_draw = '''    String folderName = (browserPath == "/") ? "MY FILES" : browserPath;
    if (folderName.length() > 1 && folderName.startsWith("/")) folderName = folderName.substring(1);
    drawScreenHeader(truncateHeading(folderName, 16).c_str(), CustomIcon::folderIcon, browserPath != "/");




    if(!sdOk)label(10,100,"SD card unavailable",1,0xFA08);
    else if(browserError.length())label(10,100,browserError,1,0xFA08);
    else if(!browserCount)label(10,100,"This folder is empty",1,uiMuted());
    for(int i=0;i<browserCount;i++){int y=68+i*44;'''

    new_files_draw = '''    statusBar();
    if(!sdOk)label(10,48,"SD card unavailable",1,0xFA08);
    else if(browserError.length())label(10,48,browserError,1,0xFA08);
    else if(!browserCount)label(10,48,"This folder is empty",1,uiMuted());
    for(int i=0;i<browserCount;i++){int y=34+i*44;'''
    assert old_files_draw in content, 'old_files_draw not found'
    content = content.replace(old_files_draw, new_files_draw, 1)

    # 7b. HOME_FILES tap:
    old_files_tap = '''      int row=(y-68)/44;
      if(y>=68 && row>=0 && row<browserCount && y<68+row*44+40){'''
    new_files_tap = '''      int row=(y-34)/44;
      if(y>=34 && row>=0 && row<browserCount && y<34+row*44+40){'''
    assert old_files_tap in content, 'old_files_tap not found'
    content = content.replace(old_files_tap, new_files_tap, 1)

    # 8. MAP SEARCH: Remove drawScreenHeader and shift to y = 34
    old_search_draw = '''static void drawMapSearchApp() {
  drawScreenHeader("SEARCH COORD", CustomIcon::locationPinIcon, true);

  // Input boxes
  display.fillRoundRect(12, 68, 216, 26, 6, uiCard());
  display.drawRoundRect(12, 68, 216, 26, 6, mapSearchField == 0 ? TEAL : (darkTheme ? 0x2945 : 0xD6BA));
  label(18, 74, "LAT: " + mapSearchLat + (mapSearchField == 0 ? "_" : ""), 1, uiFg());

  display.fillRoundRect(12, 98, 216, 26, 6, uiCard());
  display.drawRoundRect(12, 98, 216, 26, 6, mapSearchField == 1 ? TEAL : (darkTheme ? 0x2945 : 0xD6BA));
  label(18, 104, "LON: " + mapSearchLon + (mapSearchField == 1 ? "_" : ""), 1, uiFg());

  // Keypad: 4 rows x 3 columns
  const char* keys[4][3] = {
    {"1", "2", "3"},
    {"4", "5", "6"},
    {"7", "8", "9"},
    {".", "0", "DEL"}
  };
  for (int r = 0; r < 4; r++) {
    for (int c = 0; c < 3; c++) {
      int kx = 14 + c * 72;
      int ky = 130 + r * 30;
      display.fillRoundRect(kx, ky, 68, 26, 6, uiCard());
      display.drawRoundRect(kx, ky, 68, 26, 6, darkTheme ? 0x2945 : 0xD6BA);
      centeredLabel(kx, ky + 6, 68, keys[r][c], 1, (r == 3 && c == 2) ? 0xFA08 : uiFg());
    }
  }

  // Action Buttons row at y = 254
  // CLEAR
  display.fillRoundRect(14, 254, 68, 28, 6, uiCard());
  display.drawRoundRect(14, 254, 68, 28, 6, darkTheme ? 0x2945 : 0xD6BA);
  centeredLabel(14, 262, 68, "CLEAR", 1, uiMuted());

  // MY LOC
  display.fillRoundRect(86, 254, 68, 28, 6, uiCard());
  display.drawRoundRect(86, 254, 68, 28, 6, darkTheme ? 0x2945 : 0xD6BA);
  centeredLabel(86, 262, 68, "MY LOC", 1, uiFg());

  // SEARCH
  display.fillRoundRect(158, 254, 68, 28, 6, TEAL);
  display.drawRoundRect(158, 254, 68, 28, 6, TEAL);
  centeredLabel(158, 262, 68, "SEARCH", 1, 0xFFFF);
}'''

    new_search_draw = '''static void drawMapSearchApp() {
  statusBar();

  // Input boxes
  display.fillRoundRect(12, 34, 216, 26, 6, uiCard());
  display.drawRoundRect(12, 34, 216, 26, 6, mapSearchField == 0 ? TEAL : (darkTheme ? 0x2945 : 0xD6BA));
  label(18, 40, "LAT: " + mapSearchLat + (mapSearchField == 0 ? "_" : ""), 1, uiFg());

  display.fillRoundRect(12, 64, 216, 26, 6, uiCard());
  display.drawRoundRect(12, 64, 216, 26, 6, mapSearchField == 1 ? TEAL : (darkTheme ? 0x2945 : 0xD6BA));
  label(18, 70, "LON: " + mapSearchLon + (mapSearchField == 1 ? "_" : ""), 1, uiFg());

  // Keypad: 4 rows x 3 columns
  const char* keys[4][3] = {
    {"1", "2", "3"},
    {"4", "5", "6"},
    {"7", "8", "9"},
    {".", "0", "DEL"}
  };
  for (int r = 0; r < 4; r++) {
    for (int c = 0; c < 3; c++) {
      int kx = 14 + c * 72;
      int ky = 96 + r * 32;
      display.fillRoundRect(kx, ky, 68, 28, 6, uiCard());
      display.drawRoundRect(kx, ky, 68, 28, 6, darkTheme ? 0x2945 : 0xD6BA);
      centeredLabel(kx, ky + 7, 68, keys[r][c], 1, (r == 3 && c == 2) ? 0xFA08 : uiFg());
    }
  }

  // Action Buttons row at y = 232
  // CLEAR
  display.fillRoundRect(14, 232, 68, 28, 6, uiCard());
  display.drawRoundRect(14, 232, 68, 28, 6, darkTheme ? 0x2945 : 0xD6BA);
  centeredLabel(14, 240, 68, "CLEAR", 1, uiMuted());

  // MY LOC
  display.fillRoundRect(86, 232, 68, 28, 6, uiCard());
  display.drawRoundRect(86, 232, 68, 28, 6, darkTheme ? 0x2945 : 0xD6BA);
  centeredLabel(86, 240, 68, "MY LOC", 1, uiFg());

  // SEARCH
  display.fillRoundRect(158, 232, 68, 28, 6, TEAL);
  display.drawRoundRect(158, 232, 68, 28, 6, TEAL);
  centeredLabel(158, 240, 68, "SEARCH", 1, 0xFFFF);

  display.fillRect(0, 286, 240, 34, uiBg());
  drawGlobalNav();
}'''
    assert old_search_draw in content, 'old_search_draw not found'
    content = content.replace(old_search_draw, new_search_draw, 1)

    # 8b. MAP SEARCH tap
    old_search_tap = '''      // Header back
      if (y < 56 && x < 48) {
        homePage = HOME_MAPS;
        uiRevision++;
        return;
      }
      // Lat input box (y=68..94)
      if (y >= 68 && y <= 94) {
        mapSearchField = 0;
        uiRevision++;
        return;
      }
      // Lon input box (y=98..124)
      if (y >= 98 && y <= 124) {
        mapSearchField = 1;
        uiRevision++;
        return;
      }
      // Keypad (y=130..250)
      if (y >= 130 && y <= 250) {
        int r = (y - 130) / 30;
        int c = (x - 14) / 72;
        if (r >= 0 && r < 4 && c >= 0 && c < 3) {
          const char* keys[4][3] = {
            {"1", "2", "3"},
            {"4", "5", "6"},
            {"7", "8", "9"},
            {".", "0", "DEL"}
          };
          String& cur = (mapSearchField == 0) ? mapSearchLat : mapSearchLon;
          if (r == 3 && c == 2) {
            if (cur.length() > 0) cur.remove(cur.length() - 1);
          } else {
            if (cur.length() < 10) cur += keys[r][c];
          }
          uiRevision++;
          return;
        }
      }
      // Action row (y=254..284)
      if (y >= 252 && y <= 286) {
        // CLEAR (x=14..82)
        if (x >= 12 && x <= 84) {
          if (mapSearchField == 0) mapSearchLat = "";
          else mapSearchLon = "";
          uiRevision++;
          return;
        }
        // MY LOC (x=86..154)
        if (x >= 86 && x <= 156) {
          if (ride.gpsFixed && isfinite(ride.lat) && isfinite(ride.lon) && ride.lat != 0.0) {
            mapSearchLat = String(ride.lat, 5);
            mapSearchLon = String(ride.lon, 5);
          } else {
            mapSearchLat = "22.5946";
            mapSearchLon = "88.4258";
          }
          uiRevision++;
          return;
        }
        // SEARCH (x=158..228)
        if (x >= 158 && x <= 230) {
          double lat = mapSearchLat.toDouble();
          double lon = mapSearchLon.toDouble();
          if (isfinite(lat) && isfinite(lon) && lat >= -90.0 && lat <= 90.0 && lon >= -180.0 && lon <= 180.0 && (lat != 0.0 || lon != 0.0)) {
            mapViewerLat = lat;
            mapViewerLon = lon;
            g_mapCache.updatePosition(mapViewerLat, mapViewerLon);
            homePage = HOME_MAPS;
            uiRevision++;
          }
          return;
        }
      }'''

    new_search_tap = '''      // Lat input box (y=34..60)
      if (y >= 34 && y <= 60) {
        mapSearchField = 0;
        uiRevision++;
        return;
      }
      // Lon input box (y=64..90)
      if (y >= 64 && y <= 90) {
        mapSearchField = 1;
        uiRevision++;
        return;
      }
      // Keypad (y=96..224)
      if (y >= 96 && y <= 224) {
        int r = (y - 96) / 32;
        int c = (x - 14) / 72;
        if (r >= 0 && r < 4 && c >= 0 && c < 3) {
          const char* keys[4][3] = {
            {"1", "2", "3"},
            {"4", "5", "6"},
            {"7", "8", "9"},
            {".", "0", "DEL"}
          };
          String& cur = (mapSearchField == 0) ? mapSearchLat : mapSearchLon;
          if (r == 3 && c == 2) {
            if (cur.length() > 0) cur.remove(cur.length() - 1);
          } else {
            if (cur.length() < 10) cur += keys[r][c];
          }
          uiRevision++;
          return;
        }
      }
      // Action row (y=230..264)
      if (y >= 230 && y <= 264) {
        // CLEAR (x=14..82)
        if (x >= 12 && x <= 84) {
          if (mapSearchField == 0) mapSearchLat = "";
          else mapSearchLon = "";
          uiRevision++;
          return;
        }
        // MY LOC (x=86..154)
        if (x >= 86 && x <= 156) {
          if (ride.gpsFixed && isfinite(ride.lat) && isfinite(ride.lon) && ride.lat != 0.0) {
            mapSearchLat = String(ride.lat, 5);
            mapSearchLon = String(ride.lon, 5);
          } else {
            mapSearchLat = "22.5946";
            mapSearchLon = "88.4258";
          }
          uiRevision++;
          return;
        }
        // SEARCH (x=158..228)
        if (x >= 158 && x <= 230) {
          double lat = mapSearchLat.toDouble();
          double lon = mapSearchLon.toDouble();
          if (isfinite(lat) && isfinite(lon) && lat >= -90.0 && lat <= 90.0 && lon >= -180.0 && lon <= 180.0 && (lat != 0.0 || lon != 0.0)) {
            mapViewerLat = lat;
            mapViewerLon = lon;
            g_mapCache.updatePosition(mapViewerLat, mapViewerLon);
            homePage = HOME_MAPS;
            uiRevision++;
          }
          return;
        }
      }'''
    assert old_search_tap in content, 'old_search_tap not found'
    content = content.replace(old_search_tap, new_search_tap, 1)

    with open(filepath, 'w', encoding='utf-8') as f:
        f.write(content)
    print(f'Successfully updated {filepath}')

patch_quick_settings('firmware/src/quick_settings.h')
patch_quick_settings('schematikIO-Export/src/quick_settings.h')
