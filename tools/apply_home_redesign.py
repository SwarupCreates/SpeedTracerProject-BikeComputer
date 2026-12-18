import re

def update_quick_settings(filepath):
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read()

    # 1. Add homeSlider variables
    if 'homeSliderOffset' not in content:
        content = content.replace(
            'bool homeHeroClock = false;',
            'bool homeHeroClock = false;\nstatic int homeSliderOffset = 0;\nstatic bool homeSliderDragging = false;\nstatic int homeSliderStartX = 0;'
        )

    # 2. Update drawHomeClockWidget
    clock_regex = re.compile(r'static void drawHomeClockWidget\(\)\s*\{.*?(?=\s*bool drawLifecycleScreen)', re.DOTALL)
    new_clock_widget = """static void drawHomeClockWidget() {
  uint16_t fg = uiFg();
  time_t now = time(nullptr);
  struct tm local;
  bool timeValid = (now >= 1704067200);
  if (timeValid) {
    localtime_r(&now, &local);
  } else {
    memset(&local, 0, sizeof(local));
    uint32_t sec = millis() / 1000UL;
    local.tm_hour = (sec / 3600UL) % 24;
    local.tm_min = (sec / 60UL) % 60;
    local.tm_sec = sec % 60;
    local.tm_mday = 6;
    local.tm_mon = 10;
    local.tm_year = 126;
  }

  const char* const days[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
  const char* const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  int h12 = local.tm_hour % 12;
  if (h12 == 0) h12 = 12;

  char timeBuf[16];
  snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", local.tm_hour, local.tm_min);

  String dateStr;
  if (timeValid) {
    dateStr = String(days[local.tm_wday]) + " " + String(local.tm_mday) + " " + String(months[local.tm_mon]) + ", " + String(1900 + local.tm_year);
  } else {
    dateStr = "Friday 6 Nov, 2026";
  }

  // Large smooth digits centered at Y = 38 (cap height ~20px, total visual height 28px)
  centeredLabel(0, 38, DISP_W, timeBuf, 3, fg);

  // Date subtitle centered at Y = 74 (size 0 = 12px smooth font)
  centeredLabel(0, 74, DISP_W, dateStr, 0, fg);
}
"""
    content = clock_regex.sub(new_clock_widget, content)

    # 3. Update HOME_MAIN rendering in drawLifecycleScreen
    old_home_render = re.compile(r'statusBar\(\);\s*if \(homeHeroClock\) \{.*?centeredLabel\(153,266,77,"MY FILES",1\);\s*\}', re.DOTALL)
    new_home_render = """statusBar();
    if (homeHeroClock) {
      drawHomeClockWidget();
    } else {
      display.drawBrandLogo((DISP_W - 118) / 2, 40, !darkTheme, 118, 48);
    }

    // Row 1: Two Clean Pill Cards (108x54, R=27, Y=100..154)
    bool ready = gpsStartReady();
    int sats = startSatellites();
    bool countValid = gpsDataReady && ((geprcGps.lastStatus && millis() - geprcGps.lastStatus < 3000) || (gps.satellites.isValid() && gps.satellites.age() < 3000));
    uint16_t gpsBg = darkTheme ? (ready ? 0x0900 : (gpsDataReady ? 0x2100 : 0x1082)) : (ready ? 0xD753 : 0xFDE7);
    uint16_t gpsFg = darkTheme ? (ready ? 0x7FE0 : (gpsDataReady ? 0xFD20 : 0x8410)) : (ready ? 0x2400 : 0x9800);

    // Row 1 Left: GPS Status Pill
    display.fillRoundRect(8, 100, 108, 54, 27, gpsBg);
    String satStr = (countValid && sats > 0) ? String(sats) : (gpsDataReady ? "0" : "--");
    int satNumW = textWidth(satStr, 2);
    int totalGpsW = 26 + 8 + satNumW;
    int gpsStartX = 8 + (108 - totalGpsW) / 2;
    drawCustomIcon(display, gpsStartX, 114, gpsFg, CustomIcon::satelliteIconLarge, 26, 26);
    label(gpsStartX + 26 + 8, 118, satStr, 2, gpsFg);

    // Row 1 Right: Sport Switcher Pill (108x54, R=27)
    display.fillRoundRect(124, 100, 108, 54, 27, uiCard());
    int switchStartX = 124 + (108 - (24 + 12 + 24)) / 2;
    uint16_t sportAltColor = darkTheme ? 0x475F : 0x034E;
    drawCustomIcon(display, switchStartX, 115, sportAltColor, runningMode ? CustomIcon::bikeIcon : CustomIcon::runIcon, 24, 24);
    drawCustomIcon(display, switchStartX + 24 + 12, 115, uiFg(), CustomIcon::switchIcon, 24, 24);

    // Row 2: Slide-to-Start Slider (224x54, R=27, Y=164..218)
    display.fillRoundRect(8, 164, 224, 54, 27, uiCard());
    centeredLabel(88, 184, 136, rideStarted ? "Swipe to open >" : "Swipe to start >", 0, uiMuted());
    int pillX = 8 + homeSliderOffset;
    display.fillRoundRect(pillX, 164, 78, 54, 27, 0xF800);
    drawCustomIcon(display, pillX + (78 - 28) / 2, 177, 0xFFFF, runningMode ? CustomIcon::runIconLarge : CustomIcon::bikeIconLarge, 28, 28);

    // Row 3: Two Clean Pill Cards (108x54, R=27, Y=228..282)
    // Row 3 Left: Compass App Pill (amber background)
    uint16_t compassBg = darkTheme ? 0x2900 : 0xFFE0;
    display.fillRoundRect(8, 228, 108, 54, 27, compassBg);
    drawCustomIcon(display, 8 + (108 - 28) / 2, 241, 0xFE64, CustomIcon::compassIconLarge, 28, 28);

    // Row 3 Right: All Apps Launcher Pill (3x3 white dot matrix)
    display.fillRoundRect(124, 228, 108, 54, 27, uiCard());
    int dotCx = 124 + 54;
    int dotCy = 228 + 27;
    for (int dy = -7; dy <= 7; dy += 7) {
      for (int dx = -7; dx <= 7; dx += 7) {
        display.fillCircle(dotCx + dx, dotCy + dy, 2, uiFg());
      }
    }
  }"""
    content = old_home_render.sub(new_home_render, content)

    # 4. Update quickTap for HOME_MAIN
    old_tap = re.compile(r'if \(y >= 28 && y < 140\) \{.*?else if\(x>=123 && x<234\)openBrowser\("/"\);\s*\}', re.DOTALL)
    new_tap = """if (y >= 28 && y < 98) {
      homeHeroClock = !homeHeroClock;
      saveHomeHeroPref();
      uiRevision++;
      return;
    }
    if (y >= 98 && y < 158) {
      if (x < 120) {
        openGpsInspector();
      } else {
        if (rideStarted) {
          activityMessage = "Save activity before switching mode";
        } else {
          runningMode = !runningMode;
          activityMessage = runningMode ? "Running mode" : "Cycling mode";
        }
        uiRevision++;
      }
      return;
    }
    if (y >= 224 && y < 288) {
      if (x < 120) {
        homePage = HOME_COMPASS;
        uiRevision++;
      } else {
        homePage = HOME_APPS;
        appsScroll = 0;
        uiRevision++;
      }
      return;
    }"""
    content = old_tap.sub(new_tap, content)

    # 5. Update release() in pollQuickTouch
    old_release = """    if(rootGesture && !sliderGesture) {
      if (welcomeOpen && !quickOpen && homePage == HOME_MAIN) {
        int dx = endX - startX;
        int dy = endY - startY;
        if (startY < 140) {
          if (abs(dx) >= 20 && abs(dx) > abs(dy)) {
            homeHeroClock = !homeHeroClock;
            saveHomeHeroPref();
            uiRevision++;
          } else if (!moved) {
            homeHeroClock = !homeHeroClock;
            saveHomeHeroPref();
            uiRevision++;
          }
        } else {
          if (abs(dx) >= 35 && abs(dx) > abs(dy) * 1.5) {
            homeHeroClock = !homeHeroClock;
            saveHomeHeroPref();
            uiRevision++;
          } else if (!moved || (abs(dx) < 20 && abs(dy) < 20)) {
            quickTap(startX, startY);
          }
        }
      } else if (!moved) {
        quickTap(endX, endY);
      }
    }"""

    new_release = """    if (homeSliderDragging) {
      if (homeSliderOffset >= 110) {
        if (rideStarted) {
          welcomeOpen = false;
          currentScreen = (nav.hasDestination && routeLen > 1) ? SCR_MAP : SCR_DASH;
        } else {
          requestRideStart();
        }
      }
      homeSliderOffset = 0;
      homeSliderDragging = false;
      uiRevision++;
      rootGesture = false; sliderGesture = false; mapPanGesture = false; held = false; candidateX = -1;
      return;
    }
    if(rootGesture && !sliderGesture) {
      if (welcomeOpen && !quickOpen && homePage == HOME_MAIN) {
        int dx = endX - startX;
        int dy = endY - startY;
        if (startY < 98) {
          if (abs(dx) >= 20 && abs(dx) > abs(dy)) {
            homeHeroClock = !homeHeroClock;
            saveHomeHeroPref();
            uiRevision++;
          } else if (!moved) {
            homeHeroClock = !homeHeroClock;
            saveHomeHeroPref();
            uiRevision++;
          }
        } else if (!moved || (abs(dx) < 20 && abs(dy) < 20)) {
          quickTap(startX, startY);
        }
      } else if (!moved) {
        quickTap(endX, endY);
      }
    }"""
    content = content.replace(old_release, new_release)

    # 6. Update dragging move in pollQuickTouch
    old_move = """    if(sliderGesture)setBrightnessFromTouch(x);
    else if(moved){"""
    new_move = """    if(sliderGesture)setBrightnessFromTouch(x);
    else if(homeSliderDragging){
      homeSliderOffset = constrain(x - homeSliderStartX, 0, 146);
      uiRevision++;
    } else if(moved){"""
    content = content.replace(old_move, new_move)

    # 7. Update touch down in pollQuickTouch
    old_touch_down = """    } else if(welcomeOpen && !quickOpen && homePage == HOME_MAIN && y >= 28 && y < 290){
      rootGesture=true;moved=false;startX=endX=x;startY=endY=y;
      sliderGesture=false;
    } else quickTap(x, y);"""

    new_touch_down = """    } else if(welcomeOpen && !quickOpen && homePage == HOME_MAIN && y >= 28 && y < 290){
      rootGesture=true;moved=false;startX=endX=x;startY=endY=y;
      sliderGesture=false;
      if (y >= 160 && y < 224 && x >= 4 && x <= 8 + homeSliderOffset + 88) {
        homeSliderDragging = true;
        homeSliderStartX = x;
        homeSliderOffset = 0;
      }
    } else quickTap(x, y);"""
    content = content.replace(old_touch_down, new_touch_down)

    with open(filepath, 'w', encoding='utf-8') as f:
        f.write(content)
    print(f"Updated {filepath}")

update_quick_settings('firmware/src/quick_settings.h')
update_quick_settings('schematikIO-Export/src/quick_settings.h')
