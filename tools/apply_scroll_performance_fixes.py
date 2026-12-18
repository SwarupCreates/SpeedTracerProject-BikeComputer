import sys

def apply_scroll_performance_fixes():
    # 1. Update firmware.cpp in both trees
    for fpath in ['firmware/src/firmware.cpp', 'schematikIO-Export/src/firmware.cpp']:
        with open(fpath, 'r', encoding='utf-8') as f:
            content = f.read()

        # Forward declaration of isScrollingActive before CycleDisplay
        old_fwd = 'class CycleDisplay : public GFXcanvas16 {'
        new_fwd = 'bool isScrollingActive();\n\nclass CycleDisplay : public GFXcanvas16 {'
        if old_fwd in content and 'bool isScrollingActive();' not in content:
            content = content.replace(old_fwd, new_fwd, 1)

        # In CycleDisplay::init: add panel.setSPISpeed(80000000)
        old_init = """    panel.init(w,h);
    // Rotate the physical panel only; keep the canvas and tile coordinates unchanged.
    // Portrait orientation with the USB-C connector below the screen.
    panel.setRotation(2);"""
        new_init = """    panel.init(w,h);
    panel.setSPISpeed(80000000);
    // Rotate the physical panel only; keep the canvas and tile coordinates unchanged.
    // Portrait orientation with the USB-C connector below the screen.
    panel.setRotation(2);"""
        if old_init in content:
            content = content.replace(old_init, new_init, 1)

        # In CycleDisplay::refresh: add fast blit bypass for scrolling
        old_refresh = """  void refresh(){
     if(!buffer && !compact)return;
     // Compare tiles with 32-bit unrolled word reads, merge adjacent changed tiles into one 16-row transfer.
     static uint16_t strip[DISP_W*16];"""
        new_refresh = """  void refresh(){
     if(!buffer && !compact)return;
     // Fast-path for scrolling: bypass 38,400 PSRAM tile hashes and stream full screen directly at 80 MHz!
     if(buffer && isScrollingActive()){
       panel.drawRGBBitmap(0, 0, buffer, DISP_W, DISP_H);
       first = true; // Invalidate tile hashes so static mode resumes cleanly
       return;
     }
     // Compare tiles with 32-bit unrolled word reads, merge adjacent changed tiles into one 16-row transfer.
     static uint16_t strip[DISP_W*16];"""
        if old_refresh in content:
            content = content.replace(old_refresh, new_refresh, 1)

        # In setup(): boost lcdSPI to 80 MHz
        old_spi = '  lcdSPI.begin(40, -1, 45, 42);'
        new_spi = """  lcdSPI.begin(40, -1, 45, 42);
  lcdSPI.setFrequency(80000000);"""
        if old_spi in content and 'setFrequency(80000000)' not in content:
            content = content.replace(old_spi, new_spi, 1)

        with open(fpath, 'w', encoding='utf-8') as f:
            f.write(content)
        print(f"Patched {fpath}")

    # 2. Update quick_settings.h in both trees
    for qpath in ['firmware/src/quick_settings.h', 'schematikIO-Export/src/quick_settings.h']:
        with open(qpath, 'r', encoding='utf-8') as f:
            content = f.read()

        # Update touchBus speed to 400 kHz Fast Mode
        old_tbus = 'if (!busStarted) busStarted = touchBus.begin(1, 3, 100000);'
        new_tbus = 'if (!busStarted) busStarted = touchBus.begin(1, 3, 400000);'
        if old_tbus in content:
            content = content.replace(old_tbus, new_tbus, 1)

        # Update serviceKineticScroll to be 16ms frame-gated with 0.92f decay
        old_kinetic = """static void serviceKineticScroll() {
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
}"""

        new_kinetic = """bool isScrollingActive() {
  return (fabsf(scrollVelocity) > 0.2f) || touchScrolling;
}

static void serviceKineticScroll() {
  static uint32_t lastKineticMs = 0;
  uint32_t now = millis();
  if (now - lastKineticMs < 16) return; // Locked 60 FPS tick
  lastKineticMs = now;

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
    scrollVelocity *= 0.92f; // Smooth physical glide per 16ms frame
    if (fabsf(scrollVelocity) <= 0.25f) scrollVelocity = 0.0f;
    uiRevision++;
  }
}"""
        # Also remove static inline from isScrollingActive if present above serviceKineticScroll
        old_is_scroll = """static inline bool isScrollingActive() {
  return (fabsf(scrollVelocity) > 0.2f) || touchScrolling;
}"""
        if old_is_scroll in content:
            content = content.replace(old_is_scroll + "\n\n", "", 1)
        if old_kinetic in content:
            content = content.replace(old_kinetic, new_kinetic, 1)

        # Eliminate redundant display.fillScreen(uiBg()) before drawHomeSubpage()
        old_fill = """  display.fillScreen(uiBg());
  if(shutdownDialog) {
    label(24,72,"SHUT DOWN?",2,0xFFFF);
    label(16,116,"Current activity will be saved",1,0xFFFF);
    label(16,140,"USB uses deep-sleep standby",1,0x8410);
    if(shutdownPending){label(16,185,"Release power button",1,0xFFFF);return true;}
    card(12,205,102,48,0x4208);label(30,222,"CANCEL",1,0xFFFF);
    card(126,205,102,48,0xF800);label(147,222,"CONFIRM",1,0xFFFF);
  } else if(gpsWaiting || gpsRadarInspector) {
    drawGpsRadarScreen();
  } else if(countdownStart || countdownGoStart) {
    drawCountdownScreen();
  } else {
    if(homePage!=HOME_MAIN){drawHomeSubpage();return true;}
    statusBar();"""

        new_fill = """  if(shutdownDialog) {
    display.fillScreen(uiBg());
    label(24,72,"SHUT DOWN?",2,0xFFFF);
    label(16,116,"Current activity will be saved",1,0xFFFF);
    label(16,140,"USB uses deep-sleep standby",1,0x8410);
    if(shutdownPending){label(16,185,"Release power button",1,0xFFFF);return true;}
    card(12,205,102,48,0x4208);label(30,222,"CANCEL",1,0xFFFF);
    card(126,205,102,48,0xF800);label(147,222,"CONFIRM",1,0xFFFF);
  } else if(gpsWaiting || gpsRadarInspector) {
    display.fillScreen(uiBg());
    drawGpsRadarScreen();
  } else if(countdownStart || countdownGoStart) {
    display.fillScreen(uiBg());
    drawCountdownScreen();
  } else {
    if(homePage!=HOME_MAIN){drawHomeSubpage();return true;}
    display.fillScreen(uiBg());
    statusBar();"""
        if old_fill in content:
            content = content.replace(old_fill, new_fill, 1)

        # Eliminate heap string concatenations in drawLifecycleScreen welcome state
        old_welcome_state = 'else if(welcomeOpen && !quickOpen) state="welcome:"+String(homePage)+":"+String(homeHeroClock)+":"+String(startSatellites())+":"+String(gpsDataReady)+":"+String(uiRevision)+":"+String(ride.gpsFixed)+":"+String(sdOk)+":"+String(millis()/500)+":"+String(bleCount())+":"+String(WiFi.status());'
        new_welcome_state = """else if(welcomeOpen && !quickOpen) {
    char sbuf[64];
    snprintf(sbuf, sizeof(sbuf), "w:%d:%d:%d:%d:%u:%d:%d:%u:%d:%d",
             (int)homePage, (int)homeHeroClock, startSatellites(), (int)gpsDataReady,
             (unsigned)uiRevision, (int)ride.gpsFixed, (int)sdOk, (unsigned)(millis()/500),
             bleCount(), (int)WiFi.status());
    state = sbuf;
  }"""
        if old_welcome_state in content:
            content = content.replace(old_welcome_state, new_welcome_state, 1)

        with open(qpath, 'w', encoding='utf-8') as f:
            f.write(content)
        print(f"Patched {qpath}")

apply_scroll_performance_fixes()
