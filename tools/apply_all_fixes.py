# Comprehensive Screen Space & UI Fixes
import os, sys

def patch_quick_settings(filepath):
    print(f'Patching {filepath}...')
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read().replace('\r\n', '\n')

    # 1. Enlarge clock unconditionally in drawHomeClockWidget
    old_clock = """  if (activeFontId == FONT_GOOGLE_SANS) {
    // Large 56px smooth Google Sans digits centered at Y = 44 (height 44px)
    drawSmoothClock56(44, local.tm_hour, local.tm_min, fg);
    centeredLabel(0, 96, DISP_W, dateStr, 0, fg);
  } else {
    // Enlarged smooth digits with active theme font (height 28px) at Y = 48
    centeredLabel(0, 48, DISP_W, timeBuf, 3, fg);
    centeredLabel(0, 90, DISP_W, dateStr, 0, fg);
  }"""
    new_clock = """  // Large 56px smooth digits centered at Y = 38 (height 44px)
  drawSmoothClock56(38, local.tm_hour, local.tm_min, fg);
  centeredLabel(0, 90, DISP_W, dateStr, 0, fg);"""
    assert old_clock in content, 'old_clock not found'
    content = content.replace(old_clock, new_clock, 1)

    # 2. GPS pill satellite count enlarged to size 3 & vertically centered, switch icon grey (uiMuted)
    old_row1 = """    // Row 1 Left: GPS Status Pill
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
    drawCustomIcon(display, switchStartX + 24 + 12, 126 + 15, uiFg(), CustomIcon::switchIcon, 24, 24);"""

    new_row1 = """    // Row 1 Left: GPS Status Pill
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
    drawCustomIcon(display, switchStartX + 24 + 12, 126 + 15, uiMuted(), CustomIcon::switchIcon, 24, 24);"""
    assert old_row1 in content, 'old_row1 not found'
    content = content.replace(old_row1, new_row1, 1)

    # 3. globalBack for HOME_SETTINGS
    old_back = """    else if(homePage == HOME_APPS) {
      homePage = HOME_MAIN;
      appsScroll = 0;
    }"""
    new_back = """    else if(homePage == HOME_APPS) {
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
    }"""
    assert old_back in content, 'old_back not found'
    content = content.replace(old_back, new_back, 1)

    # 4. Remove drawScreenHeader from drawLibrary()
    old_lib = """    drawScreenHeader(routes ? "SAVED ROUTES" : "MY ACTIVITIES", routes ? CustomIcon::routeMapIcon : CustomIcon::historyIcon, true);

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
  }"""

    new_lib = """  statusBar();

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
  }"""
    assert old_lib in content, 'old_lib not found'
    content = content.replace(old_lib, new_lib, 1)

    # 4b. Adjust libraryTap
    old_lib_tap = """  int row=(y-68)/44;
  if(y>=68 && row>=0 && row<libraryCount && y<68+row*44+40){"""
    new_lib_tap = """  int row=(y-34)/44;
  if(y>=34 && row>=0 && row<libraryCount && y<34+row*44+40){"""
    assert old_lib_tap in content, 'old_lib_tap not found'
    content = content.replace(old_lib_tap, new_lib_tap, 1)

    # 5. Remove drawScreenHeader from drawActivitySettingsApp
    old_act_set = """static void drawActivitySettingsApp() {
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
}"""

    new_act_set = """static void drawActivitySettingsApp() {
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
}"""
    assert old_act_set in content, 'old_act_set not found'
    content = content.replace(old_act_set, new_act_set, 1)

    # 5b. tapActivitySettings adjustments
    old_tap_act = """static void tapActivitySettings(int x, int y) {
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

  // Tile 4: Countdown Timer (y=200..242)
  if (y >= 200 && y < 242) {
    if (cfg.countdownSec == 3) cfg.countdownSec = 5;
    else if (cfg.countdownSec == 5) cfg.countdownSec = 10;
    else cfg.countdownSec = 3;
    saveActivityConfig();
    uiRevision++;
    return;
  }
}"""

    new_tap_act = """static void tapActivitySettings(int x, int y) {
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
}"""
    assert old_tap_act in content, 'old_tap_act not found'
    content = content.replace(old_tap_act, new_tap_act, 1)

    # 6. HOME_APPS: Remove drawScreenHeader and shift up to y = 34
    old_apps_draw = """    if (appsListView) {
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
    drawGlobalNav();"""

    new_apps_draw = """    if (appsListView) {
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
    drawGlobalNav();"""
    assert old_apps_draw in content, 'old_apps_draw not found'
    content = content.replace(old_apps_draw, new_apps_draw, 1)

    # 6b. HOME_APPS tap:
    old_apps_tap = """    if(homePage==HOME_APPS){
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
      }"""

    new_apps_tap = """    if(homePage==HOME_APPS){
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
      }"""
    assert old_apps_tap in content, 'old_apps_tap not found'
    content = content.replace(old_apps_tap, new_apps_tap, 1)

    # 7. HOME_FILES: Remove drawScreenHeader and shift up to y = 34
    old_files_draw = """    String folderName = (browserPath == "/") ? "MY FILES" : browserPath;
    if (folderName.length() > 1 && folderName.startsWith("/")) folderName = folderName.substring(1);
    drawScreenHeader(truncateHeading(folderName, 16).c_str(), CustomIcon::folderIcon, browserPath != "/");




    if(!sdOk)label(10,100,"SD card unavailable",1,0xFA08);
    else if(browserError.length())label(10,100,browserError,1,0xFA08);
    else if(!browserCount)label(10,100,"This folder is empty",1,uiMuted());
    for(int i=0;i<browserCount;i++){int y=68+i*44;"""

    new_files_draw = """    statusBar();
    if(!sdOk)label(10,48,"SD card unavailable",1,0xFA08);
    else if(browserError.length())label(10,48,browserError,1,0xFA08);
    else if(!browserCount)label(10,48,"This folder is empty",1,uiMuted());
    for(int i=0;i<browserCount;i++){int y=34+i*44;"""
    assert old_files_draw in content, 'old_files_draw not found'
    content = content.replace(old_files_draw, new_files_draw, 1)

    # 7b. HOME_FILES tap:
    old_files_tap = """      int row=(y-68)/44;
      if(y>=68 && row>=0 && row<browserCount && y<68+row*44+40){"""
    new_files_tap = """      int row=(y-34)/44;
      if(y>=34 && row>=0 && row<browserCount && y<34+row*44+40){"""
    assert old_files_tap in content, 'old_files_tap not found'
    content = content.replace(old_files_tap, new_files_tap, 1)

    # 8. MAP SEARCH: Remove drawScreenHeader and shift to y = 34
    old_search_draw = """static void drawMapSearchApp() {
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
}"""

    new_search_draw = """static void drawMapSearchApp() {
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
}"""
    assert old_search_draw in content, 'old_search_draw not found'
    content = content.replace(old_search_draw, new_search_draw, 1)

    # 8b. MAP SEARCH tap
    old_search_tap = """    if(homePage==HOME_MAP_SEARCH){
      // LAT input box (y=68..94)
      if (x >= 12 && x <= 228 && y >= 68 && y <= 94) {
        mapSearchField = 0;
        uiRevision++;
        return;
      }
      // LON input box (y=98..124)
      if (x >= 12 && x <= 228 && y >= 98 && y <= 124) {
        mapSearchField = 1;
        uiRevision++;
        return;
      }
      // Keypad area (y=130..250)
      if (x >= 14 && x <= 230 && y >= 130 && y <= 250) {
        int kr = (y - 130) / 30;
        int kc = (x - 14) / 72;
        if (kr >= 0 && kr < 4 && kc >= 0 && kc < 3) {
          const char* keys[4][3] = {
            {"1", "2", "3"},
            {"4", "5", "6"},
            {"7", "8", "9"},
            {".", "0", "DEL"}
          };
          String& target = (mapSearchField == 0) ? mapSearchLat : mapSearchLon;
          if (kr == 3 && kc == 2) {
            if (target.length() > 0) target.remove(target.length() - 1);
          } else {
            if (target.length() < 12) target += keys[kr][kc];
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
      }
      return;
    }"""

    new_search_tap = """    if(homePage==HOME_MAP_SEARCH){
      // LAT input box (y=34..60)
      if (x >= 12 && x <= 228 && y >= 34 && y <= 60) {
        mapSearchField = 0;
        uiRevision++;
        return;
      }
      // LON input box (y=64..90)
      if (x >= 12 && x <= 228 && y >= 64 && y <= 90) {
        mapSearchField = 1;
        uiRevision++;
        return;
      }
      // Keypad area (y=96..224)
      if (x >= 14 && x <= 230 && y >= 96 && y <= 224) {
        int kr = (y - 96) / 32;
        int kc = (x - 14) / 72;
        if (kr >= 0 && kr < 4 && kc >= 0 && kc < 3) {
          const char* keys[4][3] = {
            {"1", "2", "3"},
            {"4", "5", "6"},
            {"7", "8", "9"},
            {".", "0", "DEL"}
          };
          String& target = (mapSearchField == 0) ? mapSearchLat : mapSearchLon;
          if (kr == 3 && kc == 2) {
            if (target.length() > 0) target.remove(target.length() - 1);
          } else {
            if (target.length() < 12) target += keys[kr][kc];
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
      }
      return;
    }"""
    assert old_search_tap in content, 'old_search_tap not found'
    content = content.replace(old_search_tap, new_search_tap, 1)

    # Convert to CRLF
    content = content.replace('\n', '\r\n')
    with open(filepath, 'w', encoding='utf-8') as f:
        f.write(content)
    print(f'Successfully updated {filepath}')

def patch_settings_app(filepath):
    print(f'Patching {filepath}...')
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read().replace('\r\n', '\n')

    # 1. SET_MAIN: remove header and shift tiles up to y = 34
    old_set_main = """    display.fillRect(0, 29, 240, 261, uiBg());
    for (int i = 0; i < 6; i++) {
      int y = 56 - settingsScroll + i * 54;
      if (y + 48 <= 56 || y >= 286) continue;
      display.fillRoundRect(6, y, 228, 48, 12, uiCard());
      drawCustomIcon(display, 16, y + 13, uiFg(), icons[i], 22, 22);
      label(46, y + 18, titles[i], 1, uiFg());
      drawCustomIcon(display, 212, y + 16, uiMuted(), CustomIcon::goNextIcon, 16, 16);
    }

    // Fixed header overlay (covers y = 29..55, clean transition)
    display.fillRect(0, 29, 240, 27, uiBg());
    drawScreenHeader("SETTINGS", CustomIcon::configureIcon, true);

    // Redraw fixed status bar and navigation bar to prevent any bleed
    statusBar(true, false);
    display.fillRect(0, 286, 240, 34, uiBg());
    drawGlobalNav();"""

    new_set_main = """    display.fillRect(0, 26, 240, 264, uiBg());
    for (int i = 0; i < 6; i++) {
      int y = 34 - settingsScroll + i * 54;
      if (y + 48 <= 26 || y >= 286) continue;
      display.fillRoundRect(6, y, 228, 48, 12, uiCard());
      drawCustomIcon(display, 16, y + 13, uiFg(), icons[i], 22, 22);
      label(46, y + 18, titles[i], 1, uiFg());
      drawCustomIcon(display, 212, y + 16, uiMuted(), CustomIcon::goNextIcon, 16, 16);
    }"""
    assert old_set_main in content, 'old_set_main not found'
    content = content.replace(old_set_main, new_set_main, 1)

    # 2. SET_THEME: remove header and shift cards up
    old_set_theme = """  else if (settingsPage == SET_THEME) {
    drawScreenHeader("THEME", CustomIcon::themeSwitcherIcon, true);

    // 1. Dark Mode Toggle Card (y = 66, h = 48)
    display.fillRoundRect(6, 66, 228, 48, 12, uiCard());
    drawCustomIcon(display, 16, 79, uiFg(), CustomIcon::themeSwitcherIcon, 22, 22);
    label(46, 74, "Dark Mode", 1, uiFg());
    label(46, 90, darkTheme ? "AMOLED black background" : "Clean light background", 0, uiMuted());

    // Toggle pill
    int tx = 166, ty = 77, tw = 56, th = 26;
    uint16_t toggleBg = darkTheme ? 0x34C2 : (darkTheme ? 0x3A4B : 0xBDD7);
    display.fillRoundRect(tx, ty, tw, th, 13, toggleBg);
    int circleX = darkTheme ? (tx + tw - 13) : (tx + 13);
    display.fillCircle(circleX, ty + 13, 10, 0xFFFF);
    label(darkTheme ? (tx + 7) : (tx + 27), ty + 8, darkTheme ? "ON" : "OFF", 0, 0xFFFF);

    // 2. System Font Card (y = 120, h = 48)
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
    label(16, 252, "Customize look, typography & launcher.", 0, uiMuted());
  }"""

    new_set_theme = """  else if (settingsPage == SET_THEME) {
    // 1. Dark Mode Toggle Card (y = 34, h = 48)
    display.fillRoundRect(6, 34, 228, 48, 12, uiCard());
    drawCustomIcon(display, 16, 47, uiFg(), CustomIcon::themeSwitcherIcon, 22, 22);
    label(46, 42, "Dark Mode", 1, uiFg());
    label(46, 58, darkTheme ? "AMOLED black background" : "Clean light background", 0, uiMuted());

    // Toggle pill
    int tx = 166, ty = 45, tw = 56, th = 26;
    uint16_t toggleBg = darkTheme ? 0x34C2 : (darkTheme ? 0x3A4B : 0xBDD7);
    display.fillRoundRect(tx, ty, tw, th, 13, toggleBg);
    int circleX = darkTheme ? (tx + tw - 13) : (tx + 13);
    display.fillCircle(circleX, ty + 13, 10, 0xFFFF);
    label(darkTheme ? (tx + 7) : (tx + 27), ty + 8, darkTheme ? "ON" : "OFF", 0, 0xFFFF);

    // 2. System Font Card (y = 88, h = 48)
    display.fillRoundRect(6, 88, 228, 48, 12, uiCard());
    drawCustomIcon(display, 16, 101, uiFg(), CustomIcon::fontIcon, 22, 22);
    label(46, 96, "System Font", 1, uiFg());
    label(46, 112, SYSTEM_FONT_NAMES[activeFontId], 0, 0x34C2);
    drawCustomIcon(display, 212, 104, uiMuted(), CustomIcon::goNextIcon, 16, 16);

    // 3. Apps Screen Layout Card (y = 142, h = 48)
    display.fillRoundRect(6, 142, 228, 48, 12, uiCard());
    drawCustomIcon(display, 16, 155, uiFg(), CustomIcon::allAppsIcon, 22, 22);
    label(46, 150, "Apps Layout", 1, uiFg());
    label(46, 166, appsListView ? "Single column list" : "2-column icon grid", 0, uiMuted());

    // Toggle pill for Apps Layout (Grid / List)
    int tx2 = 166, ty2 = 153, tw2 = 56, th2 = 26;
    uint16_t toggleBg2 = appsListView ? 0x34C2 : (darkTheme ? 0x3A4B : 0xBDD7);
    display.fillRoundRect(tx2, ty2, tw2, th2, 13, toggleBg2);
    int circleX2 = appsListView ? (tx2 + tw2 - 13) : (tx2 + 13);
    display.fillCircle(circleX2, ty2 + 13, 10, 0xFFFF);
    label(appsListView ? (tx2 + 6) : (tx2 + 25), ty2 + 8, appsListView ? "LIST" : "GRID", 0, 0xFFFF);

    // 4. Info Note Card (y = 196, h = 48)
    display.fillRoundRect(6, 196, 228, 48, 12, uiCard());
    label(16, 204, "Theme & Appearance", 1, uiFg());
    label(16, 220, "Customize look, typography & launcher.", 0, uiMuted());
  }"""
    assert old_set_theme in content, 'old_set_theme not found'
    content = content.replace(old_set_theme, new_set_theme, 1)

    # 3. SET_FONT: remove header and shift fonts to y = 34
    old_set_font = """  else if (settingsPage == SET_FONT) {
    drawScreenHeader("SYSTEM FONT", CustomIcon::fontIcon, true);

    const char* fontDescs[] = {
      "Modern Geometric Sans",
      "Clean Balanced Sans",
      "Semi Bold Grotesque",
      "Semi Bold Dynamic Italic",
      "Modern Monospace Style",
      "Futuristic Tech Modular"
    };

    for (int i = 0; i < 6; i++) {
      int y = 58 + i * 38;"""

    new_set_font = """  else if (settingsPage == SET_FONT) {
    const char* fontDescs[] = {
      "Modern Geometric Sans",
      "Clean Balanced Sans",
      "Semi Bold Grotesque",
      "Semi Bold Dynamic Italic",
      "Modern Monospace Style",
      "Futuristic Tech Modular"
    };

    for (int i = 0; i < 6; i++) {
      int y = 34 + i * 38;"""
    assert old_set_font in content, 'old_set_font not found'
    content = content.replace(old_set_font, new_set_font, 1)

    # 4. SET_LANGUAGE: remove header and shift
    old_set_lang = """  else if (settingsPage == SET_LANGUAGE) {
    drawScreenHeader("LANGUAGE", CustomIcon::languageIcon, true);

    display.fillRoundRect(6, 68, 228, 54, 12, uiCard());

    // Selected radio circle
    display.drawCircle(24, 95, 8, 0x34C2);
    display.fillCircle(24, 95, 4, 0x34C2);

    label(44, 80, "English (United States)", 1, uiFg());
    label(44, 98, "Active system language", 1, uiMuted());

    display.fillRoundRect(6, 130, 228, 64, 12, uiCard());"""

    new_set_lang = """  else if (settingsPage == SET_LANGUAGE) {
    display.fillRoundRect(6, 34, 228, 54, 12, uiCard());

    // Selected radio circle
    display.drawCircle(24, 61, 8, 0x34C2);
    display.fillCircle(24, 61, 4, 0x34C2);

    label(44, 46, "English (United States)", 1, uiFg());
    label(44, 64, "Active system language", 1, uiMuted());

    display.fillRoundRect(6, 96, 228, 64, 12, uiCard());"""
    assert old_set_lang in content, 'old_set_lang not found'
    content = content.replace(old_set_lang, new_set_lang, 1)

    # 5. SET_TIME_REGION: remove header and shift
    old_set_time = """  else if (settingsPage == SET_TIME_REGION) {
    drawScreenHeader("TIME & REGION", CustomIcon::historyIcon, true);

    // Live Clock Hero Card
    display.fillRoundRect(6, 64, 228, 66, 12, uiCard());

    time_t now = time(nullptr);
    char timeBuf[16] = "--:-- --";
    if (now >= 1704067200) {
      struct tm local;
      localtime_r(&now, &local);
      int h12 = local.tm_hour % 12 == 0 ? 12 : local.tm_hour % 12;
      snprintf(timeBuf, sizeof(timeBuf), "%d:%02d %s", h12, local.tm_min, local.tm_hour < 12 ? "AM" : "PM");
    }
    label(18, 74, timeBuf, 3, darkTheme ? 0x07FF : 0x0419);
    label(18, 106, "India Standard Time (IST)", 1, uiMuted());

    // Details Card
    display.fillRoundRect(6, 138, 228, 80, 12, uiCard());
    label(16, 148, "Region: Asia / Kolkata", 1, uiFg());
    label(16, 164, "Timezone: UTC+05:30 (No DST)", 1, uiFg());
    label(16, 180, "Auto-Sync: Phone BLE (CTS) / GPS", 1, uiMuted());
    label(16, 196, now >= 1704067200 ? "Sync Status: Locked" : "Sync Status: Searching for fix", 1, now >= 1704067200 ? 0x2564 : 0xFA08);

    // Info Note
    display.fillRoundRect(6, 226, 228, 48, 12, uiCard());"""

    new_set_time = """  else if (settingsPage == SET_TIME_REGION) {
    // Live Clock Hero Card
    display.fillRoundRect(6, 34, 228, 66, 12, uiCard());

    time_t now = time(nullptr);
    char timeBuf[16] = "--:-- --";
    if (now >= 1704067200) {
      struct tm local;
      localtime_r(&now, &local);
      int h12 = local.tm_hour % 12 == 0 ? 12 : local.tm_hour % 12;
      snprintf(timeBuf, sizeof(timeBuf), "%d:%02d %s", h12, local.tm_min, local.tm_hour < 12 ? "AM" : "PM");
    }
    label(18, 44, timeBuf, 3, darkTheme ? 0x07FF : 0x0419);
    label(18, 76, "India Standard Time (IST)", 1, uiMuted());

    // Details Card
    display.fillRoundRect(6, 108, 228, 80, 12, uiCard());
    label(16, 118, "Region: Asia / Kolkata", 1, uiFg());
    label(16, 134, "Timezone: UTC+05:30 (No DST)", 1, uiFg());
    label(16, 150, "Auto-Sync: Phone BLE (CTS) / GPS", 1, uiMuted());
    label(16, 166, now >= 1704067200 ? "Sync Status: Locked" : "Sync Status: Searching for fix", 1, now >= 1704067200 ? 0x2564 : 0xFA08);

    // Info Note
    display.fillRoundRect(6, 196, 228, 48, 12, uiCard());"""
    assert old_set_time in content, 'old_set_time not found'
    content = content.replace(old_set_time, new_set_time, 1)

    # 6. SET_SECURITY: remove header and shift
    old_set_sec = """  else if (settingsPage == SET_SECURITY) {
    drawScreenHeader("SECURITY", CustomIcon::lockIcon, true);

    if (settingChangePin) {
      display.fillRoundRect(6, 68, 228, 66, 12, uiCard());
      label(16, 78, "SET NEW 4-DIGIT PIN", 1, uiFg());
      label(16, 92, "Enter 4 numbers below:", 1, uiMuted());

      int dotStartX = 87;
      for (int i = 0; i < 4; i++) {
        int dx = dotStartX + i * 22;
        if (i < (int)pinInput.length()) display.fillCircle(dx, 116, 5, uiFg());
        else display.drawCircle(dx, 116, 5, uiMuted());
      }
      drawKeypad(146);
    } else {
      // 1. Screen Lock Toggle Card (y = 62, h = 40)
      display.fillRoundRect(6, 62, 228, 40, 10, uiCard());
      label(16, 69, "Screen Lock", 1, uiFg());
      label(16, 84, screenLockEnabled ? "PIN required on wake" : "Direct access (no PIN)", 1, uiMuted());
      // Toggle Pill
      int tx = 168, ty = 69, tw = 54, th = 26;
      uint16_t toggleBg = screenLockEnabled ? 0x34C2 : (darkTheme ? 0x3A4B : 0xBDD7);
      display.fillRoundRect(tx, ty, tw, th, 13, toggleBg);
      int circleX = screenLockEnabled ? (tx + tw - 13) : (tx + 13);
      display.fillCircle(circleX, ty + 13, 10, 0xFFFF);
      label(screenLockEnabled ? (tx + 7) : (tx + 27), ty + 8, screenLockEnabled ? "ON" : "OFF", 1, 0xFFFF);

      // 2. Change PIN Card (y = 108, h = 40)
      display.fillRoundRect(6, 108, 228, 40, 10, uiCard());
      label(16, 115, "Change Password / PIN", 1, uiFg());
      label(16, 130, String("Current PIN: ") + (screenLockPin.length() ? "****" : "None"), 1, uiMuted());
      drawCustomIcon(display, 212, 120, uiMuted(), CustomIcon::goNextIcon, 16, 16);

      // 3. Screen Timeout Card (y = 154, h = 40)
      display.fillRoundRect(6, 154, 228, 40, 10, uiCard());
      label(16, 161, "Screen Timeout", 1, uiFg());
      const char* tLabel = "1 min";
      for (int i = 0; i < NUM_TIMEOUT_PRESETS; i++) {
        if (TIMEOUT_PRESETS[i] == screenTimeoutSec) { tLabel = TIMEOUT_LABELS[i]; break; }
      }
      label(16, 176, String("Auto-off: ") + tLabel + " (tap to cycle)", 1, uiMuted());
      label(170, 168, tLabel, 1, 0x34C2);

      // 4. Lockscreen Dark Mode Toggle (y = 200, h = 40)
      display.fillRoundRect(6, 200, 228, 40, 10, uiCard());
      label(16, 207, "Lockscreen Dark Mode", 1, uiFg());
      label(16, 222, lockscreenDarkOnly ? "Always AMOLED black" : "Follows active theme", 1, uiMuted());
      // Toggle Pill
      int tx2 = 168, ty2 = 207, tw2 = 54, th2 = 26;
      uint16_t toggleBg2 = lockscreenDarkOnly ? 0x34C2 : (darkTheme ? 0x3A4B : 0xBDD7);
      display.fillRoundRect(tx2, ty2, tw2, th2, 13, toggleBg2);
      int circleX2 = lockscreenDarkOnly ? (tx2 + tw2 - 13) : (tx2 + 13);
      display.fillCircle(circleX2, ty2 + 13, 10, 0xFFFF);
      label(lockscreenDarkOnly ? (tx2 + 7) : (tx2 + 27), ty2 + 8, lockscreenDarkOnly ? "ON" : "OFF", 1, 0xFFFF);

      // 5. Lock Device Now Button (y = 246, h = 38)
      display.fillRoundRect(6, 246, 228, 38, 12, uiCard());
      drawCustomIcon(display, 16, 254, uiFg(), CustomIcon::lockIcon, 22, 22);
      label(46, 258, "Lock Device Now", 1, uiFg());
      drawCustomIcon(display, 212, 257, uiFg(), CustomIcon::goNextIcon, 16, 16);

      // Status Note
      label(12, 276, secMessage.length() ? secMessage : "Protects settings & device with PIN lock.", 1, uiMuted());
    }"""

    new_set_sec = """  else if (settingsPage == SET_SECURITY) {
    if (settingChangePin) {
      display.fillRoundRect(6, 34, 228, 66, 12, uiCard());
      label(16, 44, "SET NEW 4-DIGIT PIN", 1, uiFg());
      label(16, 58, "Enter 4 numbers below:", 1, uiMuted());

      int dotStartX = 87;
      for (int i = 0; i < 4; i++) {
        int dx = dotStartX + i * 22;
        if (i < (int)pinInput.length()) display.fillCircle(dx, 82, 5, uiFg());
        else display.drawCircle(dx, 82, 5, uiMuted());
      }
      drawKeypad(112);
    } else {
      // 1. Screen Lock Toggle Card (y = 34, h = 40)
      display.fillRoundRect(6, 34, 228, 40, 10, uiCard());
      label(16, 41, "Screen Lock", 1, uiFg());
      label(16, 56, screenLockEnabled ? "PIN required on wake" : "Direct access (no PIN)", 1, uiMuted());
      // Toggle Pill
      int tx = 168, ty = 41, tw = 54, th = 26;
      uint16_t toggleBg = screenLockEnabled ? 0x34C2 : (darkTheme ? 0x3A4B : 0xBDD7);
      display.fillRoundRect(tx, ty, tw, th, 13, toggleBg);
      int circleX = screenLockEnabled ? (tx + tw - 13) : (tx + 13);
      display.fillCircle(circleX, ty + 13, 10, 0xFFFF);
      label(screenLockEnabled ? (tx + 7) : (tx + 27), ty + 8, screenLockEnabled ? "ON" : "OFF", 1, 0xFFFF);

      // 2. Change PIN Card (y = 80, h = 40)
      display.fillRoundRect(6, 80, 228, 40, 10, uiCard());
      label(16, 87, "Change Password / PIN", 1, uiFg());
      label(16, 102, String("Current PIN: ") + (screenLockPin.length() ? "****" : "None"), 1, uiMuted());
      drawCustomIcon(display, 212, 92, uiMuted(), CustomIcon::goNextIcon, 16, 16);

      // 3. Screen Timeout Card (y = 126, h = 40)
      display.fillRoundRect(6, 126, 228, 40, 10, uiCard());
      label(16, 133, "Screen Timeout", 1, uiFg());
      const char* tLabel = "1 min";
      for (int i = 0; i < NUM_TIMEOUT_PRESETS; i++) {
        if (TIMEOUT_PRESETS[i] == screenTimeoutSec) { tLabel = TIMEOUT_LABELS[i]; break; }
      }
      label(16, 148, String("Auto-off: ") + tLabel + " (tap to cycle)", 1, uiMuted());
      label(170, 140, tLabel, 1, 0x34C2);

      // 4. Lockscreen Dark Mode Toggle (y = 172, h = 40)
      display.fillRoundRect(6, 172, 228, 40, 10, uiCard());
      label(16, 179, "Lockscreen Dark Mode", 1, uiFg());
      label(16, 194, lockscreenDarkOnly ? "Always AMOLED black" : "Follows active theme", 1, uiMuted());
      // Toggle Pill
      int tx2 = 168, ty2 = 179, tw2 = 54, th2 = 26;
      uint16_t toggleBg2 = lockscreenDarkOnly ? 0x34C2 : (darkTheme ? 0x3A4B : 0xBDD7);
      display.fillRoundRect(tx2, ty2, tw2, th2, 13, toggleBg2);
      int circleX2 = lockscreenDarkOnly ? (tx2 + tw2 - 13) : (tx2 + 13);
      display.fillCircle(circleX2, ty2 + 13, 10, 0xFFFF);
      label(lockscreenDarkOnly ? (tx2 + 7) : (tx2 + 27), ty2 + 8, lockscreenDarkOnly ? "ON" : "OFF", 1, 0xFFFF);

      // 5. Lock Device Now Button (y = 218, h = 38)
      display.fillRoundRect(6, 218, 228, 38, 12, uiCard());
      drawCustomIcon(display, 16, 226, uiFg(), CustomIcon::lockIcon, 22, 22);
      label(46, 230, "Lock Device Now", 1, uiFg());
      drawCustomIcon(display, 212, 229, uiFg(), CustomIcon::goNextIcon, 16, 16);

      // Status Note
      label(12, 264, secMessage.length() ? secMessage : "Protects settings & device with PIN lock.", 1, uiMuted());
    }"""
    assert old_set_sec in content, 'old_set_sec not found'
    content = content.replace(old_set_sec, new_set_sec, 1)

    # 7. SET_RESET: remove header and shift
    old_set_res = """  else if (settingsPage == SET_RESET) {
    drawScreenHeader("RESET", CustomIcon::refreshIcon, true);

    if (settingFormatConfirm) {
      display.fillRoundRect(6, 72, 228, 178, 12, uiCard());
      display.drawRoundRect(6, 72, 228, 178, 12, 0xF800);

      drawCustomIcon(display, 110, 80, 0xF800, CustomIcon::warningIcon, 20, 20);
      centeredLabel(6, 104, 228, "FORMAT SD CARD?", 2, 0xF800);
      label(18, 128, "All saved GPX routes, FIT", 1, uiFg());
      label(18, 144, "activities, and offline map tiles", 1, uiFg());
      label(18, 160, "will be permanently erased!", 1, 0xF800);

      // Cancel button
      display.fillRoundRect(16, 186, 96, 42, 21, uiCard());
      centeredLabel(16, 202, 96, "CANCEL", 1, uiFg());

      // Confirm button
      display.fillRoundRect(124, 186, 96, 42, 21, 0xF800);
      centeredLabel(124, 202, 96, "WIPE SD", 1, 0xFFFF);
    } else {
      // 1. Soft Reset Card
      display.fillRoundRect(6, 68, 228, 76, 12, uiCard());
      label(16, 78, "Soft Reset", 2, uiFg());
      label(16, 98, "Reboot system (same as reset button)", 1, uiMuted());

      display.fillRoundRect(16, 114, 204, 24, 12, 0x2564);
      centeredLabel(16, 121, 204, "RESTART DEVICE", 1, 0xFFFF);

      // 2. Format SD Card
      display.fillRoundRect(6, 152, 228, 76, 12, uiCard());
      label(16, 162, "Format MicroSD", 2, uiFg());
      label(16, 182, "Wipes tracks, maps & resets folders", 1, uiMuted());

      display.fillRoundRect(16, 198, 204, 24, 12, 0xF800);
      centeredLabel(16, 205, 204, "FORMAT SD CARD", 1, 0xFFFF);

      // Status Note
      label(12, 240, resetMessage.length() ? resetMessage : (sdOk ? ("SD: " + sdStatus) : "SD Card unavailable"), 1, uiMuted());
    }"""

    new_set_res = """  else if (settingsPage == SET_RESET) {
    if (settingFormatConfirm) {
      display.fillRoundRect(6, 38, 228, 178, 12, uiCard());
      display.drawRoundRect(6, 38, 228, 178, 12, 0xF800);

      drawCustomIcon(display, 110, 46, 0xF800, CustomIcon::warningIcon, 20, 20);
      centeredLabel(6, 70, 228, "FORMAT SD CARD?", 2, 0xF800);
      label(18, 94, "All saved GPX routes, FIT", 1, uiFg());
      label(18, 110, "activities, and offline map tiles", 1, uiFg());
      label(18, 126, "will be permanently erased!", 1, 0xF800);

      // Cancel button
      display.fillRoundRect(16, 152, 96, 42, 21, uiCard());
      centeredLabel(16, 168, 96, "CANCEL", 1, uiFg());

      // Confirm button
      display.fillRoundRect(124, 152, 96, 42, 21, 0xF800);
      centeredLabel(124, 168, 96, "WIPE SD", 1, 0xFFFF);
    } else {
      // 1. Soft Reset Card
      display.fillRoundRect(6, 34, 228, 76, 12, uiCard());
      label(16, 44, "Soft Reset", 2, uiFg());
      label(16, 64, "Reboot system (same as reset button)", 1, uiMuted());

      display.fillRoundRect(16, 80, 204, 24, 12, 0x2564);
      centeredLabel(16, 87, 204, "RESTART DEVICE", 1, 0xFFFF);

      // 2. Format SD Card
      display.fillRoundRect(6, 118, 228, 76, 12, uiCard());
      label(16, 128, "Format MicroSD", 2, uiFg());
      label(16, 148, "Wipes tracks, maps & resets folders", 1, uiMuted());

      display.fillRoundRect(16, 164, 204, 24, 12, 0xF800);
      centeredLabel(16, 171, 204, "FORMAT SD CARD", 1, 0xFFFF);

      // Status Note
      label(12, 206, resetMessage.length() ? resetMessage : (sdOk ? ("SD: " + sdStatus) : "SD Card unavailable"), 1, uiMuted());
    }"""
    assert old_set_res in content, 'old_set_res not found'
    content = content.replace(old_set_res, new_set_res, 1)

    # 8. SET_POWER: remove header and shift
    old_set_pow = """  else if (settingsPage == SET_POWER) {
    drawScreenHeader("POWER", CustomIcon::powerIcon, true);

    // Battery / Hardware Details Card
    display.fillRoundRect(6, 64, 228, 88, 12, uiCard());
    label(16, 74, "Power System Details", 2, uiFg());
    label(16, 96, "Power Source: USB 5V / LiPo Battery", 1, uiFg());
    label(16, 112, "Power Latch: GPIO 7 (SYS_EN Active)", 1, 0x34C2);
    label(16, 126, "Onboard PMIC: ETA6003 Power-Path", 1, uiMuted());
    label(16, 140, "Hardware Key: GPIO 6 (Active Low)", 1, uiMuted());

    // Restart Button
    display.fillRoundRect(6, 160, 228, 48, 14, uiCard());
    drawCustomIcon(display, 18, 173, uiFg(), CustomIcon::refreshIcon, 22, 22);
    label(48, 175, "Restart Device", 2, uiFg());

    // Shut Down Button
    display.fillRoundRect(6, 216, 228, 48, 14, 0xF800);
    drawCustomIcon(display, 44, 229, 0xFFFF, CustomIcon::powerIcon, 22, 22);
    label(76, 230, "Shut Down", 2, 0xFFFF);

    label(12, 272, "To turn back on: press power key or plug USB.", 1, uiMuted());
  }
}"""

    new_set_pow = """  else if (settingsPage == SET_POWER) {
    // Battery / Hardware Details Card
    display.fillRoundRect(6, 34, 228, 88, 12, uiCard());
    label(16, 44, "Power System Details", 2, uiFg());
    label(16, 66, "Power Source: USB 5V / LiPo Battery", 1, uiFg());
    label(16, 82, "Power Latch: GPIO 7 (SYS_EN Active)", 1, 0x34C2);
    label(16, 96, "Onboard PMIC: ETA6003 Power-Path", 1, uiMuted());
    label(16, 110, "Hardware Key: GPIO 6 (Active Low)", 1, uiMuted());

    // Restart Button
    display.fillRoundRect(6, 130, 228, 48, 14, uiCard());
    drawCustomIcon(display, 18, 143, uiFg(), CustomIcon::refreshIcon, 22, 22);
    label(48, 145, "Restart Device", 2, uiFg());

    // Shut Down Button
    display.fillRoundRect(6, 186, 228, 48, 14, 0xF800);
    drawCustomIcon(display, 44, 199, 0xFFFF, CustomIcon::powerIcon, 22, 22);
    label(76, 200, "Shut Down", 2, 0xFFFF);

    label(12, 242, "To turn back on: press power key or plug USB.", 1, uiMuted());
  }

  // Redraw fixed status bar and navigation bar for all settings pages
  statusBar(true, false);
  display.fillRect(0, 286, 240, 34, uiBg());
  drawGlobalNav();
}"""
    assert old_set_pow in content, 'old_set_pow not found'
    content = content.replace(old_set_pow, new_set_pow, 1)

    # 9. tapSettings adjustments
    old_tap_settings = """static void tapSettings(int x, int y) {
  // Back button tap in header: y < 54 && x < 60
  if (y < 54 && x < 60) {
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
    uiRevision++;
    return;
  }

  if (settingsPage == SET_MAIN) {
    if (x >= 6 && x < 234 && y >= 56 && y < 286) {
      int yScrolled = y + settingsScroll;
      int item = -1;
      for (int i = 0; i < 6; i++) {
        int iy = 56 + i * 54;
        if (yScrolled >= iy && yScrolled < iy + 48) { item = i; break; }
      }
      if (item == 0) { settingsPage = SET_THEME; uiRevision++; }
      else if (item == 1) { settingsPage = SET_LANGUAGE; uiRevision++; }
      else if (item == 2) { settingsPage = SET_TIME_REGION; uiRevision++; }
      else if (item == 3) { settingsPage = SET_SECURITY; secMessage = ""; uiRevision++; }
      else if (item == 4) { settingsPage = SET_RESET; resetMessage = ""; settingFormatConfirm = false; uiRevision++; }
      else if (item == 5) { settingsPage = SET_POWER; uiRevision++; }
    }
  }
  else if (settingsPage == SET_THEME) {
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
  }
  else if (settingsPage == SET_FONT) {
    if (x >= 6 && x < 234) {
      for (int i = 0; i < 6; i++) {
        int iy = 58 + i * 38;
        if (y >= iy && y < iy + 34) {
          setActiveFont(i);
          uiRevision++;
          break;
        }
      }
    }
  }
  else if (settingsPage == SET_SECURITY) {
    if (settingChangePin) {
      tapKeypad(x, y, 146, true);
    } else {
      // 1. Toggle Screen Lock (y: 62 to 102)
      if (x >= 6 && x < 234 && y >= 62 && y < 102) {
        screenLockEnabled = !screenLockEnabled;
        saveSecuritySettings();
        secMessage = screenLockEnabled ? "Screen Lock enabled!" : "Screen Lock disabled.";
        uiRevision++;
      }
      // 2. Change PIN (y: 108 to 148)
      else if (x >= 6 && x < 234 && y >= 108 && y < 148) {
        settingChangePin = true;
        pinInput = "";
        secMessage = "";
        uiRevision++;
      }
      // 3. Screen Timeout cycle (y: 154 to 194)
      else if (x >= 6 && x < 234 && y >= 154 && y < 194) {
        int curIdx = 2;
        for (int i = 0; i < NUM_TIMEOUT_PRESETS; i++) {
          if (TIMEOUT_PRESETS[i] == screenTimeoutSec) { curIdx = i; break; }
        }
        curIdx = (curIdx + 1) % NUM_TIMEOUT_PRESETS;
        screenTimeoutSec = TIMEOUT_PRESETS[curIdx];
        saveSecuritySettings();
        secMessage = String("Timeout set: ") + TIMEOUT_LABELS[curIdx];
        uiRevision++;
      }
      // 4. Lockscreen Dark Mode toggle (y: 200 to 240)
      else if (x >= 6 && x < 234 && y >= 200 && y < 240) {
        lockscreenDarkOnly = !lockscreenDarkOnly;
        saveSecuritySettings();
        secMessage = lockscreenDarkOnly ? "Lockscreen: Dark Mode ON" : "Lockscreen: Follows theme";
        uiRevision++;
      }
      // 5. Lock Now (y: 246 to 284)
      else if (x >= 6 && x < 234 && y >= 246 && y < 284) {
        screenLocked = true;
        lockScreenMode = LOCK_HERO;
        pinInput = "";
        pinError = false;
        uiRevision++;
      }
    }
  }
  else if (settingsPage == SET_RESET) {
    if (settingFormatConfirm) {
      if (y >= 186 && y < 228) {
        if (x >= 16 && x < 112) { // Cancel
          settingFormatConfirm = false;
          uiRevision++;
        } else if (x >= 124 && x < 220) { // Wipe SD
          settingFormatConfirm = false;
          executeSdFormat();
          uiRevision++;
        }
      }
    } else {
      // Soft reset
      if (x >= 16 && x < 220 && y >= 114 && y < 138) {
        executeSoftReset();
      }
      // Format SD button
      else if (x >= 16 && x < 220 && y >= 198 && y < 222) {
        settingFormatConfirm = true;
        uiRevision++;
      }
    }
  }
  else if (settingsPage == SET_POWER) {
    // Restart
    if (x >= 6 && x < 234 && y >= 160 && y < 208) {
      executeSoftReset();
    }
    // Shut Down
    else if (x >= 6 && x < 234 && y >= 216 && y < 264) {
      drawLoadingScreen("Shutting down...", "Saving data");
      delay(400);
      enterPowerOff();
    }
  }
}"""

    new_tap_settings = """static void tapSettings(int x, int y) {
  if (settingsPage == SET_MAIN) {
    if (x >= 6 && x < 234 && y >= 26 && y < 286) {
      int yScrolled = y + settingsScroll;
      int item = -1;
      for (int i = 0; i < 6; i++) {
        int iy = 34 + i * 54;
        if (yScrolled >= iy && yScrolled < iy + 48) { item = i; break; }
      }
      if (item == 0) { settingsPage = SET_THEME; uiRevision++; }
      else if (item == 1) { settingsPage = SET_LANGUAGE; uiRevision++; }
      else if (item == 2) { settingsPage = SET_TIME_REGION; uiRevision++; }
      else if (item == 3) { settingsPage = SET_SECURITY; secMessage = ""; uiRevision++; }
      else if (item == 4) { settingsPage = SET_RESET; resetMessage = ""; settingFormatConfirm = false; uiRevision++; }
      else if (item == 5) { settingsPage = SET_POWER; uiRevision++; }
    }
  }
  else if (settingsPage == SET_THEME) {
    if (x >= 6 && x < 234 && y >= 34 && y < 82) {
      setDarkTheme(!darkTheme);
      uiRevision++;
    } else if (x >= 6 && x < 234 && y >= 88 && y < 136) {
      settingsPage = SET_FONT;
      uiRevision++;
    } else if (x >= 6 && x < 234 && y >= 142 && y < 190) {
      setAppsListView(!appsListView);
      uiRevision++;
    }
  }
  else if (settingsPage == SET_FONT) {
    if (x >= 6 && x < 234) {
      for (int i = 0; i < 6; i++) {
        int iy = 34 + i * 38;
        if (y >= iy && y < iy + 34) {
          setActiveFont(i);
          uiRevision++;
          break;
        }
      }
    }
  }
  else if (settingsPage == SET_SECURITY) {
    if (settingChangePin) {
      tapKeypad(x, y, 112, true);
    } else {
      // 1. Toggle Screen Lock (y: 34 to 74)
      if (x >= 6 && x < 234 && y >= 34 && y < 74) {
        screenLockEnabled = !screenLockEnabled;
        saveSecuritySettings();
        secMessage = screenLockEnabled ? "Screen Lock enabled!" : "Screen Lock disabled.";
        uiRevision++;
      }
      // 2. Change PIN (y: 80 to 120)
      else if (x >= 6 && x < 234 && y >= 80 && y < 120) {
        settingChangePin = true;
        pinInput = "";
        secMessage = "";
        uiRevision++;
      }
      // 3. Screen Timeout cycle (y: 126 to 166)
      else if (x >= 6 && x < 234 && y >= 126 && y < 166) {
        int curIdx = 2;
        for (int i = 0; i < NUM_TIMEOUT_PRESETS; i++) {
          if (TIMEOUT_PRESETS[i] == screenTimeoutSec) { curIdx = i; break; }
        }
        curIdx = (curIdx + 1) % NUM_TIMEOUT_PRESETS;
        screenTimeoutSec = TIMEOUT_PRESETS[curIdx];
        saveSecuritySettings();
        secMessage = String("Timeout set: ") + TIMEOUT_LABELS[curIdx];
        uiRevision++;
      }
      // 4. Lockscreen Dark Mode toggle (y: 172 to 212)
      else if (x >= 6 && x < 234 && y >= 172 && y < 212) {
        lockscreenDarkOnly = !lockscreenDarkOnly;
        saveSecuritySettings();
        secMessage = lockscreenDarkOnly ? "Lockscreen: Dark Mode ON" : "Lockscreen: Follows theme";
        uiRevision++;
      }
      // 5. Lock Now (y: 218 to 256)
      else if (x >= 6 && x < 234 && y >= 218 && y < 256) {
        screenLocked = true;
        lockScreenMode = LOCK_HERO;
        pinInput = "";
        pinError = false;
        uiRevision++;
      }
    }
  }
  else if (settingsPage == SET_RESET) {
    if (settingFormatConfirm) {
      if (y >= 152 && y < 194) {
        if (x >= 16 && x < 112) { // Cancel
          settingFormatConfirm = false;
          uiRevision++;
        } else if (x >= 124 && x < 220) { // Wipe SD
          settingFormatConfirm = false;
          executeSdFormat();
          uiRevision++;
        }
      }
    } else {
      // Soft reset
      if (x >= 16 && x < 220 && y >= 80 && y < 104) {
        executeSoftReset();
      }
      // Format SD button
      else if (x >= 16 && x < 220 && y >= 164 && y < 188) {
        settingFormatConfirm = true;
        uiRevision++;
      }
    }
  }
  else if (settingsPage == SET_POWER) {
    // Restart
    if (x >= 6 && x < 234 && y >= 130 && y < 178) {
      executeSoftReset();
    }
    // Shut Down
    else if (x >= 6 && x < 234 && y >= 186 && y < 234) {
      drawLoadingScreen("Shutting down...", "Saving data");
      delay(400);
      enterPowerOff();
    }
  }
}"""
    assert old_tap_settings in content, 'old_tap_settings not found'
    content = content.replace(old_tap_settings, new_tap_settings, 1)

    # Convert to CRLF
    content = content.replace('\n', '\r\n')
    with open(filepath, 'w', encoding='utf-8') as f:
        f.write(content)
    print(f'Successfully updated {filepath}')

patch_quick_settings('firmware/src/quick_settings.h')
patch_quick_settings('schematikIO-Export/src/quick_settings.h')
patch_settings_app('firmware/src/settings_app.h')
patch_settings_app('schematikIO-Export/src/settings_app.h')
print('ALL PATCHES APPLIED SUCCESSFULLY!')
