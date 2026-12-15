import os

sensors_app_code = '''static int sensorsScroll = 0;
static int sensorsGuideSubpage = 0;
static uint32_t sensorsScanStartMs = 0;

static void drawSensorsApp() {
  statusBar();

  if (sensorsGuideSubpage > 0) {
    // -------------------------------------------------------------
    // SENSOR SYNC & SETUP WALKTHROUGH GUIDE
    // -------------------------------------------------------------
    // Header Bar with Back Button
    display.fillRoundRect(6, 30, 80, 26, 13, uiCard());
    drawCustomIcon(display, 12, 35, uiFg(), CustomIcon::GoBackIcon, 16, 16);
    label(30, 37, "BACK", 1, uiFg());

    const char* title = "";
    uint16_t headerCol = uiFg();
    if (sensorsGuideSubpage == 1) { title = "MAGENE H303 HRM"; headerCol = 0xF800; }
    else if (sensorsGuideSubpage == 2) { title = "SPEED SENSOR"; headerCol = TEAL; }
    else if (sensorsGuideSubpage == 3) { title = "CADENCE SENSOR"; headerCol = 0xFA60; }
    else if (sensorsGuideSubpage == 4) { title = "POWER METER"; headerCol = 0xFE20; }

    centeredLabel(88, 36, 146, title, 1, headerCol);

    // Step-by-Step Instructions Container Card
    display.fillRoundRect(6, 62, 228, 180, 10, uiCard());

    struct StepItem { const char* num; const char* line1; const char* line2; };
    StepItem steps[4];

    if (sensorsGuideSubpage == 1) { // HRM
      steps[0] = {"1", "Moisten rubber electrode pads", "on strap with water or gel"};
      steps[1] = {"2", "Snap H303 sensor onto strap", "Ensure Magene logo is upright"};
      steps[2] = {"3", "Wear strap snugly around chest", "Position directly below pectorals"};
      steps[3] = {"4", "Sensor turns on from skin contact", "Broadcasts ANT+ (2457MHz) & BLE"};
    } else if (sensorsGuideSubpage == 2) { // Speed
      steps[0] = {"1", "Select SPEED MODE (Green LED)", "Reinstall CR2032 battery to switch"};
      steps[1] = {"2", "Attach curved rubber pad", "Strap securely to front or rear hub"};
      steps[2] = {"3", "Spin wheel 2-3 rotations", "Wakes internal sensor from sleep"};
      steps[3] = {"4", "Speed calculated from wheel hub", "Zero GPS multipath or drift errors"};
    } else if (sensorsGuideSubpage == 3) { // Cadence
      steps[0] = {"1", "Select CADENCE MODE (Red LED)", "Reinstall CR2032 battery to switch"};
      steps[1] = {"2", "Attach flat silicone pad", "Strap to inside face of left crank"};
      steps[2] = {"3", "Rotate crank arm 2 full turns", "Accelerometer wakes from standby"};
      steps[3] = {"4", "Live pedaling RPM broadcasts", "Streams to display & FIT records"};
    } else { // Power
      steps[0] = {"1", "Rotate crank arms 3-4 times", "Powers up strain-gauge radio"};
      steps[1] = {"2", "Keep cranks vertical & unweighted", "For zero-offset torque balance"};
      steps[2] = {"3", "ANT+ Channel 1 binds automatically", "Standard 4.00 Hz TDMA period"};
      steps[3] = {"4", "Live power (Watts) & balance", "Saved to FIT & activity summary"};
    }

    for (int i = 0; i < 4; i++) {
      int sy = 70 + i * 42;
      display.fillCircle(22, sy + 14, 10, headerCol);
      centeredLabel(12, sy + 10, 20, steps[i].num, 1, 0xFFFF);
      label(40, sy + 6, steps[i].line1, 1, uiFg());
      label(40, sy + 20, steps[i].line2, 1, uiMuted());
    }

    // Bottom Action Button: [ START PAIRING NOW ]
    display.fillRoundRect(16, 248, 208, 34, 17, (millis() - sensorsScanStartMs < 5000) ? 0x07E0 : 0x051F);
    centeredLabel(16, 258, 208, (millis() - sensorsScanStartMs < 5000) ? "SEARCHING SENSORS..." : "START PAIRING NOW", 1, 0xFFFF);

    drawGlobalNav();
    return;
  }

  // -------------------------------------------------------------
  // MAIN SENSORS DASHBOARD
  // -------------------------------------------------------------
  // Header Status Bar: ANT+ & BLE Radio Indicators + Scan Button
  int hy = 30;
  card(6, hy, 228, 34, uiCard());
  // ANT+ Indicator
  display.fillCircle(18, hy + 17, 4, antReady ? 0x07E0 : 0xF800);
  label(26, hy + 12, "ANT+ (CORE 0)", 1, uiFg());
  // BLE Indicator
  display.fillCircle(118, hy + 17, 4, 0x051F);
  label(126, hy + 12, "BLE READY", 1, uiFg());

  // Pair Action Pill
  bool scanning = (millis() - sensorsScanStartMs < 5000);
  uint16_t pairBg = scanning ? 0x07E0 : 0xFA60;
  display.fillRoundRect(172, hy + 4, 56, 26, 13, pairBg);
  centeredLabel(172, hy + 10, 56, scanning ? "SCAN" : "PAIR", 1, 0xFFFF);

  // Card 1: Heart Rate Monitor (Magene H303)
  int y1 = 68 - sensorsScroll;
  if (y1 >= 24 && y1 < 290) {
    card(6, y1, 228, 48, uiCard());
    drawCustomIcon(display, 14, y1 + 12, 0xF800, CustomIcon::heartRateIcon, 24, 24);
    label(44, y1 + 9, "HEART RATE (HRM)", 1, uiFg());
    bool hrActive = (bleHRReady || (antHRMs && millis() - antHRMs < 4000 && antHR > 0));
    int curHr = bleHRReady ? bleHR : antHR;
    if (hrActive) {
      String sub = antHrmDevId ? ("ANT+ #" + String(antHrmDevId) + " (" + String(antHrmRssi) + "dBm)") : "BLE HRM Connected";
      label(44, y1 + 27, sub, 1, 0x07E0);
      String val = String(curHr) + " BPM";
      int vw = textWidth(val, 2);
      label(226 - vw, y1 + 14, val, 2, 0x07E0);
    } else {
      label(44, y1 + 27, "Magene H303 • Tap for guide", 1, uiMuted());
      display.fillRoundRect(168, y1 + 12, 58, 24, 12, darkTheme ? 0x2124 : 0xCE79);
      centeredLabel(168, y1 + 18, 58, "GUIDE", 1, uiFg());
    }
  }

  // Card 2: Speed Sensor (Magene S314 / CAD70)
  int y2 = 122 - sensorsScroll;
  if (y2 >= 24 && y2 < 290) {
    card(6, y2, 228, 48, uiCard());
    drawCustomIcon(display, 14, y2 + 12, TEAL, CustomIcon::speedometerIcon, 24, 24);
    label(44, y2 + 9, "SPEED SENSOR", 1, uiFg());
    bool spdActive = (bleSpeedReady || (antSpeedMs && millis() - antSpeedMs < 4000));
    float curSpd = bleSpeedReady ? bleSpeed : antSpeed;
    if (spdActive) {
      String sub = antSpdDevId ? ("ANT+ #" + String(antSpdDevId) + " • 2096mm") : "Wheel Hub • 2096mm";
      label(44, y2 + 27, sub, 1, 0x07E0);
      String val = String(curSpd, 1) + " KM/H";
      int vw = textWidth(val, 2);
      label(226 - vw, y2 + 14, val, 2, TEAL);
    } else {
      label(44, y2 + 27, "Wheel Hub • Green LED Mode", 1, uiMuted());
      display.fillRoundRect(168, y2 + 12, 58, 24, 12, darkTheme ? 0x2124 : 0xCE79);
      centeredLabel(168, y2 + 18, 58, "GUIDE", 1, uiFg());
    }
  }

  // Card 3: Cadence Sensor (Magene S314 / CAD70)
  int y3 = 176 - sensorsScroll;
  if (y3 >= 24 && y3 < 290) {
    card(6, y3, 228, 48, uiCard());
    drawCustomIcon(display, 14, y3 + 12, 0xFA60, CustomIcon::bikeIcon, 24, 24);
    label(44, y3 + 9, "CADENCE SENSOR", 1, uiFg());
    bool cadActive = (bleCadReady || (antCadMs && millis() - antCadMs < 4000));
    int curCad = bleCadReady ? bleCad : antCad;
    if (cadActive) {
      String sub = antCadDevId ? ("ANT+ #" + String(antCadDevId)) : "Crank Arm Connected";
      label(44, y3 + 27, sub, 1, 0x07E0);
      String val = String(curCad) + " RPM";
      int vw = textWidth(val, 2);
      label(226 - vw, y3 + 14, val, 2, 0xFA60);
    } else {
      label(44, y3 + 27, "Crank Arm • Red LED Mode", 1, uiMuted());
      display.fillRoundRect(168, y3 + 12, 58, 24, 12, darkTheme ? 0x2124 : 0xCE79);
      centeredLabel(168, y3 + 18, 58, "GUIDE", 1, uiFg());
    }
  }

  // Card 4: Power Meter
  int y4 = 230 - sensorsScroll;
  if (y4 >= 24 && y4 < 290) {
    card(6, y4, 228, 48, uiCard());
    drawCustomIcon(display, 14, y4 + 12, 0xFE20, CustomIcon::powerIcon, 24, 24);
    label(44, y4 + 9, "POWER METER", 1, uiFg());
    bool pwrActive = (blePowerReady || (antPowerMs && millis() - antPowerMs < 4000));
    int curPwr = blePowerReady ? blePower : antPower;
    if (pwrActive) {
      String sub = antPowerDevId ? ("ANT+ #" + String(antPowerDevId)) : "Power Meter Connected";
      label(44, y4 + 27, sub, 1, 0x07E0);
      String val = String(curPwr) + " W";
      int vw = textWidth(val, 2);
      label(226 - vw, y4 + 14, val, 2, 0xFE20);
    } else {
      label(44, y4 + 27, "ANT+ Ch 1 • Tap for guide", 1, uiMuted());
      display.fillRoundRect(168, y4 + 12, 58, 24, 12, darkTheme ? 0x2124 : 0xCE79);
      centeredLabel(168, y4 + 18, 58, "GUIDE", 1, uiFg());
    }
  }

  drawGlobalNav();
}
'''

def update_file(path):
    if not os.path.exists(path):
        return
    with open(path, "r", encoding="utf-8") as f:
        content = f.read()

    content_lf = content.replace("\r\n", "\n")

    # 1. Update enum HomePage
    old_enum = "enum HomePage { HOME_MAIN, HOME_APPS, HOME_FILES, HOME_ACTIVITY, HOME_RIDES, HOME_ROUTES, HOME_SETTINGS, HOME_ACTIVITY_SETTINGS, HOME_COMPASS, HOME_MAPS, HOME_MAP_SEARCH };"
    new_enum = "enum HomePage { HOME_MAIN, HOME_APPS, HOME_FILES, HOME_ACTIVITY, HOME_RIDES, HOME_ROUTES, HOME_SETTINGS, HOME_ACTIVITY_SETTINGS, HOME_COMPASS, HOME_MAPS, HOME_MAP_SEARCH, HOME_SENSORS };"
    if old_enum in content_lf:
        content_lf = content_lf.replace(old_enum, new_enum)
        print("Updated enum in", path)
    else:
        print("Enum already updated or not found in", path)

    # 2. Add drawSensorsApp before drawHomeSubpage
    if "static void drawSensorsApp()" not in content_lf:
        target = "static void drawHomeSubpage(){\n"
        content_lf = content_lf.replace(target, sensors_app_code + "\n" + target)
        print("Added drawSensorsApp in", path)

    # 3. Update kApps in HOME_APPS
    old_apps = """    static const AppItem kApps[] = {
      {"Maps", CustomIcon::mapAppIconLarge, 0x33FB},           // Bright Blue (#3578DD)
      {"Compass", CustomIcon::compassIconLarge, 0xE800},        // Bright Red (#EE0000)
      {"My Activities", CustomIcon::activitiesIconLarge, 0xFA61}, // Bright Orange (#F4510C)
      {"Past Routes", CustomIcon::routeMapIconLarge, 0x5444},   // Leaf Green (#558920)
      {"Settings", CustomIcon::systemIconLarge, 0x79F7},        // Purple (#7C3AED)
      {"Activity Settings", CustomIcon::configureIconLarge, 0xDBC0}, // Amber (#D97706)
      {"My Files", CustomIcon::folderIconLarge, 0x0CA1}         // Teal (#0D9488)
    };
    const int kNumApps = 7;"""

    new_apps = """    static const AppItem kApps[] = {
      {"Maps", CustomIcon::mapAppIconLarge, 0x33FB},           // Bright Blue (#3578DD)
      {"Compass", CustomIcon::compassIconLarge, 0xE800},        // Bright Red (#EE0000)
      {"Sensors", CustomIcon::heartRateIcon, 0x051F},          // Neon Cyan / Royal (#00A2FF)
      {"My Activities", CustomIcon::activitiesIconLarge, 0xFA61}, // Bright Orange (#F4510C)
      {"Past Routes", CustomIcon::routeMapIconLarge, 0x5444},   // Leaf Green (#558920)
      {"Settings", CustomIcon::systemIconLarge, 0x79F7},        // Purple (#7C3AED)
      {"Activity Settings", CustomIcon::configureIconLarge, 0xDBC0}, // Amber (#D97706)
      {"My Files", CustomIcon::folderIconLarge, 0x0CA1}         // Teal (#0D9488)
    };
    const int kNumApps = 8;"""

    if old_apps in content_lf:
        content_lf = content_lf.replace(old_apps, new_apps)
        print("Updated kApps in", path)

    # 4. In drawHomeSubpage: call drawSensorsApp
    subpage_target = "  }else if(homePage==HOME_MAP_SEARCH){\n    drawMapSearchApp();\n"
    subpage_replacement = "  }else if(homePage==HOME_MAP_SEARCH){\n    drawMapSearchApp();\n  }else if(homePage==HOME_SENSORS){\n    drawSensorsApp();\n"
    if subpage_target in content_lf:
        content_lf = content_lf.replace(subpage_target, subpage_replacement)
        print("Added subpage routing in", path)

    # 5. In goBack(): add HOME_SENSORS
    old_back = """    else if(homePage == HOME_COMPASS || homePage == HOME_MAPS) {
      homePage = HOME_APPS;
    }"""
    new_back = """    else if(homePage == HOME_COMPASS || homePage == HOME_MAPS) {
      homePage = HOME_APPS;
    }
    else if(homePage == HOME_SENSORS) {
      if (sensorsGuideSubpage > 0) {
        sensorsGuideSubpage = 0;
      } else {
        homePage = HOME_APPS;
      }
      uiRevision++;
    }"""
    if old_back in content_lf:
        content_lf = content_lf.replace(old_back, new_back)
        print("Updated goBack in", path)

    # 6. In drawLifecycleScreen(): add state hash for HOME_SENSORS
    old_state = '  else if((welcomeOpen || quickOpen) && homePage == HOME_COMPASS) state="compass:"+String(millis()/16)+":"+String((int)(compass.heading*10))+":"+String(darkTheme);'
    new_state = """  else if((welcomeOpen || quickOpen) && homePage == HOME_COMPASS) state="compass:"+String(millis()/16)+":"+String((int)(compass.heading*10))+":"+String(darkTheme);
  else if((welcomeOpen || quickOpen) && homePage == HOME_SENSORS) state="sensors:"+String(millis()/250)+":"+String(antHR)+":"+String(antCad)+":"+String((int)(antSpeed*10))+":"+String(antPower)+":"+String(bleCount())+":"+String(sensorsGuideSubpage)+":"+String(darkTheme);"""
    if old_state in content_lf:
        content_lf = content_lf.replace(old_state, new_state)
        print("Updated lifecycle state in", path)

    # 7. In handleTouch(): update HOME_APPS hit detection & add HOME_SENSORS touch handling
    old_touch_apps = """      if (appsListView) {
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
      }"""

    new_touch_apps = """      if (appsListView) {
        const int rowH = 56;
        const int rowPitch = 64;
        for (int i = 0; i < 8; i++) {
          int cardY = 34 + i * rowPitch - appsScroll;
          if (x >= 10 && x <= 235 && y >= cardY && y <= cardY + rowH) {
            hitApp = i;
            break;
          }
        }
      } else {
        for(int i = 0; i < 8; i++){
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
        else if(hitApp == 2){ // Sensors
          homePage = HOME_SENSORS;
          sensorsScroll = 0;
          sensorsGuideSubpage = 0;
          uiRevision++;
        }
        else if(hitApp == 3){ // My Activities
          openLibrary(HOME_ACTIVITY);
        }
        else if(hitApp == 4){ // Past Routes
          openLibrary(HOME_ROUTES);
        }
        else if(hitApp == 5){ // Settings
          homePage = HOME_SETTINGS;
          settingsPage = SET_MAIN;
          settingsScroll = 0;
          uiRevision++;
        }
        else if(hitApp == 6){ // Activity Settings
          homePage = HOME_ACTIVITY_SETTINGS;
          uiRevision++;
        }
        else if(hitApp == 7){ // My Files
          openBrowser("/");
        }
        return;
      }"""

    if old_touch_apps in content_lf:
        content_lf = content_lf.replace(old_touch_apps, new_touch_apps)
        print("Updated touch apps in", path)

    # 8. Add HOME_SENSORS touch handler
    sensors_touch_code = """    if (homePage == HOME_SENSORS) {
      if (y < 28 || y >= 290) return;
      if (sensorsGuideSubpage > 0) {
        if (x <= 95 && y <= 58) {
          sensorsGuideSubpage = 0;
          uiRevision++;
          return;
        }
        if (y >= 245 && y <= 288) {
          antSearchAll();
          bleRequest(1);
          sensorsScanStartMs = millis();
          sensorsGuideSubpage = 0;
          uiRevision++;
          return;
        }
        return;
      }
      if (x >= 155 && y >= 30 && y <= 66) {
        antSearchAll();
        bleRequest(1);
        sensorsScanStartMs = millis();
        uiRevision++;
        return;
      }
      int relY = y + sensorsScroll;
      if (relY >= 66 && relY < 118) {
        sensorsGuideSubpage = 1;
        uiRevision++;
        return;
      }
      if (relY >= 120 && relY < 172) {
        sensorsGuideSubpage = 2;
        uiRevision++;
        return;
      }
      if (relY >= 174 && relY < 226) {
        sensorsGuideSubpage = 3;
        uiRevision++;
        return;
      }
      if (relY >= 228 && relY < 285) {
        sensorsGuideSubpage = 4;
        uiRevision++;
        return;
      }
      return;
    }
"""
    # Insert right before `if(homePage==HOME_APPS){`
    touch_marker = "    if(homePage==HOME_APPS){\n"
    if sensors_touch_code not in content_lf:
        content_lf = content_lf.replace(touch_marker, sensors_touch_code + touch_marker)
        print("Added sensors touch handler in", path)

    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(content_lf.replace("\n", "\r\n"))
    print("SUCCESS: written", path)

update_file("firmware/src/quick_settings.h")
update_file("schematikIO-Export/src/quick_settings.h")
