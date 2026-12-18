import re
import sys

def patch_quick_settings(filepath):
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read()

    # 1. Update MAX_APPS_SCROLL at top of file
    old_scroll_def = """int appsScroll = 0;
const int MAX_APPS_SCROLL = 220;"""
    
    new_scroll_def = """int appsScroll = 0;
const int MAX_APPS_SCROLL = 200;
static inline int getAppsMaxScroll() {
  return appsListView ? 268 : 200;
}"""
    assert old_scroll_def in content, "old_scroll_def not found"
    content = content.replace(old_scroll_def, new_scroll_def, 1)

    # 2. Add kinetic scrolling engine right above pollQuickTouch
    old_above_poll = """  } else {
    quickDetail = tile + 1;
  }
  uiRevision++;
}

static void pollQuickTouch() {"""

    new_above_poll = """  } else {
    quickDetail = tile + 1;
  }
  uiRevision++;
}

// ─── 60 FPS Kinetic Scrolling Engine ───────────────────────────────────────
static float scrollVelocity = 0.0f;
static bool touchScrolling = false;
static int lastTouchY = 0;
static uint32_t lastTouchYMs = 0;

static inline bool isScrollingActive() {
  return (fabsf(scrollVelocity) > 0.2f) || touchScrolling;
}

static void serviceKineticScroll() {
  if (fabsf(scrollVelocity) > 0.25f && !touchScrolling) {
    if (quickOpen && !quickDetail) {
      int next = constrain((int)roundf(quickScroll + scrollVelocity), 0, 140);
      if (next == quickScroll || next == 0 || next == 140) scrollVelocity = 0.0f;
      quickScroll = next;
    } else if (isLibrary() && librarySelection.length()) {
      int maxS = (homePage == HOME_ROUTES) ? 120 : ARCHIVE_MAX_SCROLL;
      int next = constrain((int)roundf(archiveScroll + scrollVelocity), 0, maxS);
      if (next == archiveScroll || next == 0 || next == maxS) scrollVelocity = 0.0f;
      archiveScroll = next;
    } else if (welcomeOpen && !quickOpen && homePage == HOME_APPS) {
      int maxS = getAppsMaxScroll();
      int next = constrain((int)roundf(appsScroll + scrollVelocity), 0, maxS);
      if (next == appsScroll || next == 0 || next == maxS) scrollVelocity = 0.0f;
      appsScroll = next;
    } else if (welcomeOpen && !quickOpen && homePage == HOME_SETTINGS && settingsPage == SET_MAIN) {
      int next = constrain((int)roundf(settingsScroll + scrollVelocity), 0, 140);
      if (next == settingsScroll || next == 0 || next == 140) scrollVelocity = 0.0f;
      settingsScroll = next;
    } else if (gpsWaiting || gpsRadarInspector) {
      int next = constrain((int)roundf(gpsScroll + scrollVelocity), 0, 128);
      if (next == gpsScroll || next == 0 || next == 128) scrollVelocity = 0.0f;
      gpsScroll = next;
    } else {
      scrollVelocity = 0.0f;
    }
    scrollVelocity *= 0.90f; // Silky smooth deceleration curve
    if (fabsf(scrollVelocity) <= 0.25f) scrollVelocity = 0.0f;
    uiRevision++;
  }
}

static void pollQuickTouch() {"""
    assert old_above_poll in content, "old_above_poll not found"
    content = content.replace(old_above_poll, new_above_poll, 1)

    # 3. Update getAppLoadingMeta and drawLoadingScreen
    old_meta_and_loading = """static void getAppLoadingMeta(HomePage page, CustomIcon &icon, uint16_t &color) {
  switch (page) {
    case HOME_MAPS:
    case HOME_MAP_SEARCH:
      icon = CustomIcon::mapAppIconLarge; color = 0x33FB; break;
    case HOME_COMPASS:
      icon = CustomIcon::compassIconLarge; color = 0xE800; break;
    case HOME_ACTIVITY:
    case HOME_RIDES:
      icon = CustomIcon::activitiesIconLarge; color = 0xFA61; break;
    case HOME_ROUTES:
      icon = CustomIcon::routeMapIconLarge; color = 0x5444; break;
    case HOME_SETTINGS:
      icon = CustomIcon::systemIconLarge; color = 0x79F7; break;
    case HOME_ACTIVITY_SETTINGS:
      icon = CustomIcon::configureIconLarge; color = 0xDBC0; break;
    case HOME_FILES:
      icon = CustomIcon::folderIconLarge; color = 0x0CA1; break;
    default:
      icon = CustomIcon::activitiesIconLarge; color = 0xFA61; break;
  }
}

static void drawLoadingScreen(const char* title = "Loading asset ...", const char* subtitle = "Please wait!") {
  statusBar(true, true);
  display.fillRect(0, 28, 240, 292, uiBg());

  CustomIcon appIcon;
  uint16_t appColor;
  getAppLoadingMeta(homePage, appIcon, appColor);

  const int cx = 120, cy = 135;
  const int circleR = 34;

  // Circular container of that app color in the screen center
  display.fillCircle(cx, cy, circleR, appColor);

  // White app icon in the center of the circular container
  drawCustomIcon(display, cx - 18, cy - 18, 0xFFFF, appIcon, 36, 36);

  // "Loading asset ..." in a bigger font than now (font size 2 = 18pt smooth font)
  centeredLabel(10, 186, 220, "Loading asset ...", 2, uiFg());
  if (subtitle && strlen(subtitle) > 0) {
    centeredLabel(10, 212, 220, subtitle, 1, uiMuted());
  }

  display.refresh();
}"""

    new_meta_and_loading = """static void getAppLoadingMeta(HomePage page, CustomIcon &icon, uint16_t &color) {
  switch (page) {
    case HOME_MAPS:
    case HOME_MAP_SEARCH:
      icon = CustomIcon::mapAppIconLarge; color = 0x33FB; break;
    case HOME_COMPASS:
      icon = CustomIcon::compassIconLarge; color = 0xE800; break;
    case HOME_SENSORS:
      icon = CustomIcon::heartRateIcon; color = 0x051F; break;
    case HOME_ACTIVITY:
    case HOME_RIDES:
      icon = CustomIcon::activitiesIconLarge; color = 0xFA61; break;
    case HOME_ROUTES:
      icon = CustomIcon::routeMapIconLarge; color = 0x5444; break;
    case HOME_SETTINGS:
      icon = CustomIcon::systemIconLarge; color = 0x79F7; break;
    case HOME_ACTIVITY_SETTINGS:
      icon = CustomIcon::configureIconLarge; color = 0xDBC0; break;
    case HOME_FILES:
      icon = CustomIcon::folderIconLarge; color = 0x0CA1; break;
    default:
      icon = CustomIcon::activitiesIconLarge; color = 0xFA61; break;
  }
}

static void drawLoadingScreen(const char* title = "Loading asset ...", const char* subtitle = "Please wait!", HomePage targetPage = HOME_MAIN) {
  statusBar(true, true);
  display.fillRect(0, 28, 240, 292, uiBg());

  CustomIcon appIcon;
  uint16_t appColor;
  HomePage p = (targetPage != HOME_MAIN) ? targetPage : homePage;
  getAppLoadingMeta(p, appIcon, appColor);

  const int cx = 120, cy = 135;
  const int circleR = 34;

  // Circular container of that app color in the screen center
  display.fillCircle(cx, cy, circleR, appColor);

  // White app icon in the center of the circular container
  drawCustomIcon(display, cx - 18, cy - 18, 0xFFFF, appIcon, 36, 36);

  // Display specific app loading title (font size 2 = 18pt smooth font)
  centeredLabel(10, 186, 220, (title && strlen(title) > 0) ? title : "Loading ...", 2, uiFg());
  if (subtitle && strlen(subtitle) > 0) {
    centeredLabel(10, 212, 220, subtitle, 1, uiMuted());
  }

  display.refresh();
}"""
    assert old_meta_and_loading in content, "old_meta_and_loading not found"
    content = content.replace(old_meta_and_loading, new_meta_and_loading, 1)

    # 4. Update openBrowser
    old_open_browser = 'static void openBrowser(String path){drawLoadingScreen("Loading files...", "Please wait!");browserPath=path;browserPage=0;homePage=HOME_FILES;fileDetailOpen=false;fileDeleteConfirm=false;loadBrowser();uiRevision++;}'
    new_open_browser = 'static void openBrowser(String path){homePage=HOME_FILES;drawLoadingScreen("Loading Files...", "Please wait!", HOME_FILES);browserPath=path;browserPage=0;fileDetailOpen=false;fileDeleteConfirm=false;loadBrowser();uiRevision++;}'
    assert old_open_browser in content, "old_open_browser not found"
    content = content.replace(old_open_browser, new_open_browser, 1)

    # 5. Update openLibrary
    old_open_library = 'static void openLibrary(HomePage page){drawLoadingScreen("Loading assets...", "Please wait!");homePage=page;libraryPage=0;loadLibrary();uiRevision++;}'
    new_open_library = 'static void openLibrary(HomePage page){homePage=page;const char* t=(page==HOME_ROUTES)?"Loading Routes...":"Loading Activities...";drawLoadingScreen(t, "Please wait!", page);libraryPage=0;loadLibrary();uiRevision++;}'
    assert old_open_library in content, "old_open_library not found"
    content = content.replace(old_open_library, new_open_library, 1)

    # 6. Route start / load in libraryTap
    old_route_loading = 'drawLoadingScreen("Starting Route...", "Please wait!");'
    new_route_loading = 'drawLoadingScreen("Starting Route...", "Please wait!", HOME_ROUTES);'
    assert old_route_loading in content, "old_route_loading not found"
    content = content.replace(old_route_loading, new_route_loading, 1)

    old_load_route = 'drawLoadingScreen("Loading Route...", "Please wait!");'
    new_load_route = 'drawLoadingScreen("Loading Route...", "Please wait!", HOME_ROUTES);'
    assert old_load_route in content, "old_load_route not found"
    content = content.replace(old_load_route, new_load_route, 1)

    old_load_assets = 'drawLoadingScreen("Loading assets...", "Please wait!");\n    prevActivitySelection = "";'
    new_load_assets = 'bool routes = (homePage == HOME_ROUTES);\n    drawLoadingScreen(routes ? "Loading Route..." : "Loading Activity...", "Please wait!", homePage);\n    prevActivitySelection = "";'
    assert old_load_assets in content, "old_load_assets not found"
    content = content.replace(old_load_assets, new_load_assets, 1)

    old_back_assets = 'drawLoadingScreen("Loading assets...", "Please wait!");\n          homePage = prevActivityPage;'
    new_back_assets = 'drawLoadingScreen("Loading Activity...", "Please wait!", prevActivityPage);\n          homePage = prevActivityPage;'
    assert old_back_assets in content, "old_back_assets not found"
    content = content.replace(old_back_assets, new_back_assets, 1)

    # 7. Update HOME_APPS hitApp clicks to show specific loading animation
    old_hit_app = """        if(hitApp == 0){ // Maps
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
        }"""

    new_hit_app = """        if(hitApp == 0){ // Maps
          if(ride.gpsFixed && isfinite(ride.lat) && isfinite(ride.lon) && ride.lat != 0.0){
            mapViewerLat = ride.lat;
            mapViewerLon = ride.lon;
          }
          homePage = HOME_MAPS;
          drawLoadingScreen("Loading Maps...", "Please wait!", HOME_MAPS);
          g_mapCache.updatePosition(mapViewerLat, mapViewerLon);
          uiRevision++;
        }
        else if(hitApp == 1){ // Compass
          homePage = HOME_COMPASS;
          drawLoadingScreen("Loading Compass...", "Please wait!", HOME_COMPASS);
          uiRevision++;
        }
        else if(hitApp == 2){ // Sensors
          homePage = HOME_SENSORS;
          drawLoadingScreen("Loading Sensors...", "Please wait!", HOME_SENSORS);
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
          drawLoadingScreen("Loading Settings...", "Please wait!", HOME_SETTINGS);
          settingsPage = SET_MAIN;
          settingsScroll = 0;
          uiRevision++;
        }
        else if(hitApp == 6){ // Activity Settings
          homePage = HOME_ACTIVITY_SETTINGS;
          drawLoadingScreen("Loading Settings...", "Please wait!", HOME_ACTIVITY_SETTINGS);
          uiRevision++;
        }"""
    assert old_hit_app in content, "old_hit_app not found"
    content = content.replace(old_hit_app, new_hit_app, 1)

    # 8. Compass button on Home screen
    old_home_compass = """      if (x < 120) {
        homePage = HOME_COMPASS;
        uiRevision++;
      } else {"""
    new_home_compass = """      if (x < 120) {
        homePage = HOME_COMPASS;
        drawLoadingScreen("Loading Compass...", "Please wait!", HOME_COMPASS);
        uiRevision++;
      } else {"""
    assert old_home_compass in content, "old_home_compass not found"
    content = content.replace(old_home_compass, new_home_compass, 1)

    # 9. Touch handling: kinetic inertia tracking and release in pollQuickTouch
    old_touch_header = """  if (!touchReady || millis() - poll < 25) return;
  poll = millis();"""
    new_touch_header = """  if (!touchReady || millis() - poll < 8) return;
  poll = millis();"""
    assert old_touch_header in content, "old_touch_header not found"
    content = content.replace(old_touch_header, new_touch_header, 1)

    old_candidate = """    if(candidateX<0 || abs(x-candidateX)>12 || abs(y-candidateY)>12){
      candidateX=x;candidateY=y;candidateMs=millis();return;
    }
    if(millis()-candidateMs<25)return;
    held = true;candidateX=-1;"""
    new_candidate = """    if(candidateX<0 || abs(x-candidateX)>12 || abs(y-candidateY)>12){
      candidateX=x;candidateY=y;candidateMs=millis();return;
    }
    if(millis()-candidateMs<10)return;
    held = true;candidateX=-1;
    if (fabsf(scrollVelocity) > 0.8f) {
      scrollVelocity = 0.0f; // Finger catch halts running glide
      moved = true;          // Prevent accidental item tap
    }
    lastTouchY = y;
    lastTouchYMs = millis();"""
    assert old_candidate in content, "old_candidate not found"
    content = content.replace(old_candidate, new_candidate, 1)

    old_move_check = """  if(rootGesture){
    endX=x;endY=y;
    if(abs(y-startY)>7 || abs(x-startX)>7)moved=true;"""
    new_move_check = """  if(rootGesture){
    endX=x;endY=y;
    if(abs(y-startY)>5 || abs(x-startX)>5){
      moved=true;
      touchScrolling=true;
    }"""
    assert old_move_check in content, "old_move_check not found"
    content = content.replace(old_move_check, new_move_check, 1)

    old_apps_scroll = """      } else if(welcomeOpen && !quickOpen && homePage == HOME_APPS){
        int maxS = appsListView ? 220 : MAX_APPS_SCROLL;
        int offset=constrain(startScroll+startY-y,0,maxS);
        if(offset!=appsScroll){appsScroll=offset;uiRevision++;}"""
    new_apps_scroll = """      } else if(welcomeOpen && !quickOpen && homePage == HOME_APPS){
        uint32_t now = millis();
        if (lastTouchYMs > 0 && now > lastTouchYMs) {
          uint32_t dt = now - lastTouchYMs;
          if (dt <= 60) {
            float v = (float)(lastTouchY - y) / (float)dt * 16.0f;
            scrollVelocity = 0.45f * scrollVelocity + 0.55f * v;
          }
        }
        lastTouchY = y;
        lastTouchYMs = now;
        int maxS = getAppsMaxScroll();
        int offset=constrain(startScroll+startY-y,0,maxS);
        if(offset!=appsScroll){appsScroll=offset;uiRevision++;}"""
    assert old_apps_scroll in content, "old_apps_scroll not found"
    content = content.replace(old_apps_scroll, new_apps_scroll, 1)

    old_settings_scroll = """      } else if(welcomeOpen && !quickOpen && homePage == HOME_SETTINGS && settingsPage == SET_MAIN){
        int offset=constrain(startScroll+startY-y,0,140);
        if(offset!=settingsScroll){settingsScroll=offset;uiRevision++;}
      } else if (quickOpen) {
        int offset=constrain(startScroll+startY-y,0,140);
        if(offset!=quickScroll){quickScroll=offset;uiRevision++;}
      }"""
    new_settings_scroll = """      } else if(welcomeOpen && !quickOpen && homePage == HOME_SETTINGS && settingsPage == SET_MAIN){
        uint32_t now = millis();
        if (lastTouchYMs > 0 && now > lastTouchYMs) {
          uint32_t dt = now - lastTouchYMs;
          if (dt <= 60) {
            float v = (float)(lastTouchY - y) / (float)dt * 16.0f;
            scrollVelocity = 0.45f * scrollVelocity + 0.55f * v;
          }
        }
        lastTouchY = y;
        lastTouchYMs = now;
        int offset=constrain(startScroll+startY-y,0,140);
        if(offset!=settingsScroll){settingsScroll=offset;uiRevision++;}
      } else if (quickOpen) {
        uint32_t now = millis();
        if (lastTouchYMs > 0 && now > lastTouchYMs) {
          uint32_t dt = now - lastTouchYMs;
          if (dt <= 60) {
            float v = (float)(lastTouchY - y) / (float)dt * 16.0f;
            scrollVelocity = 0.45f * scrollVelocity + 0.55f * v;
          }
        }
        lastTouchY = y;
        lastTouchYMs = now;
        int offset=constrain(startScroll+startY-y,0,140);
        if(offset!=quickScroll){quickScroll=offset;uiRevision++;}
      }"""
    assert old_settings_scroll in content, "old_settings_scroll not found"
    content = content.replace(old_settings_scroll, new_settings_scroll, 1)

    old_archive_scroll = """        } else {
          int maxS = (homePage == HOME_ROUTES) ? 120 : ARCHIVE_MAX_SCROLL;
          int offset=constrain(startScroll+startY-y,0,maxS);
          if(offset!=archiveScroll){archiveScroll=offset;uiRevision++;}
        }"""
    new_archive_scroll = """        } else {
          uint32_t now = millis();
          if (lastTouchYMs > 0 && now > lastTouchYMs) {
            uint32_t dt = now - lastTouchYMs;
            if (dt <= 60) {
              float v = (float)(lastTouchY - y) / (float)dt * 16.0f;
              scrollVelocity = 0.45f * scrollVelocity + 0.55f * v;
            }
          }
          lastTouchY = y;
          lastTouchYMs = now;
          int maxS = (homePage == HOME_ROUTES) ? 120 : ARCHIVE_MAX_SCROLL;
          int offset=constrain(startScroll+startY-y,0,maxS);
          if(offset!=archiveScroll){archiveScroll=offset;uiRevision++;}
        }"""
    assert old_archive_scroll in content, "old_archive_scroll not found"
    content = content.replace(old_archive_scroll, new_archive_scroll, 1)

    old_release_end = """      } else if (!moved) {
        quickTap(endX, endY);
      }
    }
    rootGesture=false;sliderGesture=false;mapPanGesture=false;held=false;candidateX=-1;
  };"""
    new_release_end = """      } else if (!moved) {
        quickTap(endX, endY);
      }
    }
    touchScrolling = false;
    if (moved && !sliderGesture && !mapPanGesture) {
      if (fabsf(scrollVelocity) >= 0.8f) {
        scrollVelocity = constrain(scrollVelocity, -28.0f, 28.0f);
      } else {
        scrollVelocity = 0.0f;
      }
    } else {
      scrollVelocity = 0.0f;
    }
    rootGesture=false;sliderGesture=false;mapPanGesture=false;held=false;candidateX=-1;
  };"""
    assert old_release_end in content, "old_release_end not found"
    content = content.replace(old_release_end, new_release_end, 1)

    with open(filepath, 'w', encoding='utf-8') as f:
        f.write(content)
    print(f"Patched {filepath} successfully")

patch_quick_settings('firmware/src/quick_settings.h')
patch_quick_settings('schematikIO-Export/src/quick_settings.h')
