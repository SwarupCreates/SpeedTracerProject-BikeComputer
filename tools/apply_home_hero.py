import os

def update_quick_settings(path):
    with open(path, "r", encoding="utf-8") as f:
        content = f.read()

    # 1. Add homeHeroClock declaration
    target_decl = "HomePage homePage=HOME_MAIN;"
    replacement_decl = "HomePage homePage=HOME_MAIN;\nbool homeHeroClock = false;"
    if target_decl in content and "bool homeHeroClock = false;" not in content:
        content = content.replace(target_decl, replacement_decl, 1)

    # 2. Add saveHomeHeroPref()
    target_save = "static void saveActivityConfig() {"
    save_code = """static void saveHomeHeroPref() {
  Preferences p;
  if (p.begin("cyclo", false)) {
    p.putBool("heroClock", homeHeroClock);
    p.end();
  }
}

"""
    if target_save in content and "saveHomeHeroPref" not in content:
        content = content.replace(target_save, save_code + target_save, 1)

    # 3. Add drawHomeClockWidget() before drawLifecycleScreen
    target_lifecycle = "bool drawLifecycleScreen() {"
    clock_widget_code = """static void drawHomeClockWidget() {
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
    local.tm_mday = 1;
    local.tm_mon = 0;
    local.tm_year = 124;
  }

  const char* const days[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
  const char* const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  int h12 = local.tm_hour % 12;
  if (h12 == 0) h12 = 12;

  String dateStr;
  if (timeValid) {
    dateStr = String(days[local.tm_wday]) + " " + String(local.tm_mday) + " " + String(months[local.tm_mon]) + ", " + String(1900 + local.tm_year);
  } else {
    dateStr = "Waiting for time sync";
  }

  // Large 56px smooth digital clock centered at Y = 44
  drawSmoothClock56(44, h12, local.tm_min, fg);

  // Date subtitle centered at Y = 96 (size 0 = 12px smooth anti-aliased font)
  centeredLabel(0, 96, DISP_W, dateStr, 0, fg);
}

"""
    if target_lifecycle in content and "drawHomeClockWidget" not in content:
        content = content.replace(target_lifecycle, clock_widget_code + target_lifecycle, 1)

    # 4. Update state string to include homeHeroClock
    target_state = 'else if(welcomeOpen && !quickOpen) state="welcome:"+String(homePage)+":"+'
    repl_state = 'else if(welcomeOpen && !quickOpen) state="welcome:"+String(homePage)+":"+String(homeHeroClock)+":"+'
    if target_state in content:
        content = content.replace(target_state, repl_state, 1)

    # 5. In drawLifecycleScreen: render logo or clock based on homeHeroClock
    target_logo = "display.drawBrandLogo((DISP_W-BOOT_LOGO_WIDTH)/2,48,!darkTheme);"
    repl_logo = """if (homeHeroClock) {
      drawHomeClockWidget();
    } else {
      display.drawBrandLogo((DISP_W-BOOT_LOGO_WIDTH)/2,48,!darkTheme);
    }"""
    if target_logo in content:
        content = content.replace(target_logo, repl_logo, 1)

    # 6. In quickTap: handle tap in hero area (y >= 28 && y < 140)
    target_hero_tap = "if(y>=140 && y<176 && x>=6 && x<190){\n      openGpsInspector();"
    repl_hero_tap = """if (y >= 28 && y < 140) {
      homeHeroClock = !homeHeroClock;
      saveHomeHeroPref();
      uiRevision++;
      return;
    }
    if(y>=140 && y<176 && x>=6 && x<190){
      openGpsInspector();"""
    if target_hero_tap in content:
        content = content.replace(target_hero_tap, repl_hero_tap, 1)

    # 7. In pollQuickTouch release(): handle swipe / tap on HOME_MAIN
    target_release = "if(rootGesture && !sliderGesture && !moved)quickTap(endX,endY);"
    repl_release = """if(rootGesture && !sliderGesture) {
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
    if target_release in content:
        content = content.replace(target_release, repl_release, 1)

    # 8. In pollQuickTouch: arm rootGesture for HOME_MAIN
    target_arm = """} else if(welcomeOpen && !quickOpen && homePage == HOME_SETTINGS && settingsPage == SET_MAIN && y >= 54 && y < 286){
      rootGesture=true;moved=false;startX=endX=x;startY=endY=y;startScroll=settingsScroll;
      sliderGesture=false;
    } else quickTap(x, y);"""
    repl_arm = """} else if(welcomeOpen && !quickOpen && homePage == HOME_SETTINGS && settingsPage == SET_MAIN && y >= 54 && y < 286){
      rootGesture=true;moved=false;startX=endX=x;startY=endY=y;startScroll=settingsScroll;
      sliderGesture=false;
    } else if(welcomeOpen && !quickOpen && homePage == HOME_MAIN && y >= 28 && y < 290){
      rootGesture=true;moved=false;startX=endX=x;startY=endY=y;
      sliderGesture=false;
    } else quickTap(x, y);"""
    if target_arm in content:
        content = content.replace(target_arm, repl_arm, 1)

    with open(path, "w", encoding="utf-8") as f:
        f.write(content)
    print(f"Updated {path}")

def update_firmware_cpp(path):
    with open(path, "r", encoding="utf-8") as f:
        content = f.read()

    target_pref = 'if (cfg.countdownSec != 3 && cfg.countdownSec != 5 && cfg.countdownSec != 10) cfg.countdownSec = 3;'
    repl_pref = """if (cfg.countdownSec != 3 && cfg.countdownSec != 5 && cfg.countdownSec != 10) cfg.countdownSec = 3;
    homeHeroClock        = prefs.getBool("heroClock", false);"""
    if target_pref in content and 'prefs.getBool("heroClock"' not in content:
        content = content.replace(target_pref, repl_pref, 1)

    with open(path, "w", encoding="utf-8") as f:
        f.write(content)
    print(f"Updated {path}")

if __name__ == "__main__":
    update_quick_settings("firmware/src/quick_settings.h")
    update_quick_settings("schematikIO-Export/src/quick_settings.h")
    update_firmware_cpp("firmware/src/firmware.cpp")
    update_firmware_cpp("schematikIO-Export/src/firmware.cpp")
