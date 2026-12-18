import sys

# 1. Update Config struct in firmware/src/firmware.cpp
with open('firmware/src/firmware.cpp', 'r', encoding='utf-8', newline='') as f:
    fc = f.read()

target_cfg = '  float maxSpeedRun     = 20.0f;'
assert target_cfg in fc, 'target_cfg not found in firmware.cpp'
replacement_cfg = '  float maxSpeedRun     = 20.0f;\n  int   countdownSec    = 3;'
fc = fc.replace(target_cfg, replacement_cfg, 1)

target_prefs = 'cfg.maxSpeedRun      = prefs.getFloat("maxSpdRun", 20.0f);'
assert target_prefs in fc, 'target_prefs not found in firmware.cpp'
replacement_prefs = 'cfg.maxSpeedRun      = prefs.getFloat("maxSpdRun", 20.0f);\n    cfg.countdownSec     = prefs.getInt("cntdownSec", 3);\n    if (cfg.countdownSec != 3 && cfg.countdownSec != 5 && cfg.countdownSec != 10) cfg.countdownSec = 3;'
fc = fc.replace(target_prefs, replacement_prefs, 1)

# Also update frame rate check in loop
target_loop_fps = '(gpsWaiting || gpsRadarInspector || (welcomeOpen && homePage == HOME_COMPASS))'
assert target_loop_fps in fc, 'target_loop_fps not found in firmware.cpp'
replacement_loop_fps = '(gpsWaiting || gpsRadarInspector || countdownStart || countdownGoStart || (welcomeOpen && homePage == HOME_COMPASS))'
fc = fc.replace(target_loop_fps, replacement_loop_fps, 1)

with open('firmware/src/firmware.cpp', 'w', encoding='utf-8', newline='') as f:
    f.write(fc)
print('Updated firmware.cpp successfully!')

# 2. Update quick_settings.h
with open('firmware/src/quick_settings.h', 'r', encoding='utf-8', newline='') as f:
    qs = f.read()

# Add countdownGoStart, gpsWaitStartMs
target_vars = 'uint32_t countdownStart=0;\nbool gpsWaiting=false;'
target_vars_clean = target_vars.replace('\r\n', '\n')
if '\r\n' in qs:
    target_vars_clean = target_vars_clean.replace('\n', '\r\n')
assert target_vars_clean in qs, 'target_vars not found'

replacement_vars = 'uint32_t countdownStart=0;\nuint32_t countdownGoStart=0;\nuint32_t gpsWaitStartMs=0;\nbool gpsWaiting=false;'
if '\r\n' in qs:
    replacement_vars = replacement_vars.replace('\n', '\r\n')
qs = qs.replace(target_vars_clean, replacement_vars, 1)

# Update saveActivityConfig to save cntdownSec
target_save_cfg = 'p.putFloat("maxSpdRun", cfg.maxSpeedRun);'
assert target_save_cfg in qs, 'target_save_cfg not found'
replacement_save_cfg = 'p.putFloat("maxSpdRun", cfg.maxSpeedRun);\n    p.putInt("cntdownSec", cfg.countdownSec);'
if '\r\n' in qs:
    replacement_save_cfg = replacement_save_cfg.replace('\n', '\r\n')
qs = qs.replace(target_save_cfg, replacement_save_cfg, 1)

# Update requestRideStart to record gpsWaitStartMs
target_req = 'gpsWaiting=true;gpsRadarInspector=false;gpsScroll=0;quickOpen=false;uiRevision++;'
assert target_req in qs, 'target_req not found'
replacement_req = 'gpsWaiting=true;gpsWaitStartMs=millis();gpsRadarInspector=false;gpsScroll=0;quickOpen=false;uiRevision++;'
qs = qs.replace(target_req, replacement_req, 1)

# Update updateRideCountdown
target_update_countdown = '''static void updateRideCountdown() {
  if(gpsWaiting && !shutdownDialog && gpsStartReady()){
    gpsWaiting=false;countdownStart=millis();uiRevision++;
  }
  if(countdownStart && !gpsStartReady()){
    countdownStart=0;gpsWaiting=true;uiRevision++;
  }
  if(countdownStart && !shutdownDialog && millis()-countdownStart>=3000) {
    countdownStart=0; toggleRide();
    if(rideStarted){welcomeOpen=false;currentScreen=nav.hasDestination&&routeLen>1?SCR_MAP:SCR_DASH;}
    uiRevision++;
  }
}'''

target_update_countdown_clean = target_update_countdown.replace('\r\n', '\n')
if '\r\n' in qs:
    target_update_countdown_clean = target_update_countdown_clean.replace('\n', '\r\n')

new_update_countdown = '''static void updateRideCountdown() {
  // 1. GPS waiting: MUST show GPS status for at least 2000 ms, then check gpsStartReady()
  if (gpsWaiting && !shutdownDialog) {
    if (millis() - gpsWaitStartMs >= 2000 && gpsStartReady()) {
      gpsWaiting = false;
      countdownStart = millis();
      countdownGoStart = 0;
      uiRevision++;
    }
  }

  // If GPS lost during countdown before GO, revert to GPS status
  if (countdownStart && !countdownGoStart && !gpsStartReady()) {
    countdownStart = 0;
    gpsWaiting = true;
    gpsWaitStartMs = millis();
    uiRevision++;
  }

  // 2. Countdown phase: run for cfg.countdownSec seconds
  uint32_t totalCountdownMs = (uint32_t)cfg.countdownSec * 1000UL;
  if (countdownStart && !countdownGoStart && !shutdownDialog) {
    if (millis() - countdownStart >= totalCountdownMs) {
      // Countdown finished -> Show big "GO" screen!
      countdownGoStart = millis();
      uiRevision++;
    }
  }

  // 3. "GO" screen phase: display for 700ms before launching activity panes
  if (countdownGoStart && !shutdownDialog) {
    if (millis() - countdownGoStart >= 700) {
      countdownStart = 0;
      countdownGoStart = 0;
      toggleRide();
      if (rideStarted) {
        welcomeOpen = false;
        currentScreen = (nav.hasDestination && routeLen > 1) ? SCR_MAP : SCR_DASH;
      }
      uiRevision++;
    }
  }
}'''
if '\r\n' in qs:
    new_update_countdown = new_update_countdown.replace('\n', '\r\n')

assert target_update_countdown_clean in qs, 'target_update_countdown not found'
qs = qs.replace(target_update_countdown_clean, new_update_countdown, 1)

# Update drawActivitySettingsApp & tapActivitySettings
target_act_settings = '''static void drawActivitySettingsApp() {
  drawScreenHeader("ACTIVITY SETTINGS", CustomIcon::configureIcon, true);

  // Tile 1: Ride Max Speed (Gauge limit)
  int y = 68;
  card(6, y, 228, 52, uiCard());
  drawBikeIcon(display, 16, y + 14, TEAL);
  label(44, y + 10, "RIDE MAX SPEED", 1, uiFg());
  label(44, y + 26, String((int)cfg.maxSpeedRide) + " KM/H (Gauge)", 1, uiMuted());
  
  display.fillRoundRect(148, y + 10, 32, 32, 6, darkTheme ? 0x2124 : 0xCE79);
  display.drawRoundRect(148, y + 10, 32, 32, 6, darkTheme ? 0x2945 : 0xB596);
  centeredLabel(148, y + 17, 32, "-", 2, uiFg());

  display.fillRoundRect(188, y + 10, 32, 32, 6, darkTheme ? 0x2124 : 0xCE79);
  display.drawRoundRect(188, y + 10, 32, 32, 6, darkTheme ? 0x2945 : 0xB596);
  centeredLabel(188, y + 17, 32, "+", 2, uiFg());

  // Tile 2: Run Max Speed (Gauge limit)
  y = 126;
  card(6, y, 228, 52, uiCard());
  drawCustomIcon(display, 16, y + 14, ORANGE, CustomIcon::runIcon);
  label(44, y + 10, "RUN MAX SPEED", 1, uiFg());
  label(44, y + 26, String((int)cfg.maxSpeedRun) + " KM/H (Gauge)", 1, uiMuted());

  display.fillRoundRect(148, y + 10, 32, 32, 6, darkTheme ? 0x2124 : 0xCE79);
  display.drawRoundRect(148, y + 10, 32, 32, 6, darkTheme ? 0x2945 : 0xB596);
  centeredLabel(148, y + 17, 32, "-", 2, uiFg());

  display.fillRoundRect(188, y + 10, 32, 32, 6, darkTheme ? 0x2124 : 0xCE79);
  display.drawRoundRect(188, y + 10, 32, 32, 6, darkTheme ? 0x2945 : 0xB596);
  centeredLabel(188, y + 17, 32, "+", 2, uiFg());

  // Tile 3: Sport Mode Toggle
  y = 184;
  card(6, y, 228, 48, uiCard());
  drawCustomIcon(display, 16, y + 12, uiFg(), runningMode ? CustomIcon::runIcon : CustomIcon::bikeIcon);
  label(44, y + 10, "ACTIVE SPORT", 1, uiFg());
  label(44, y + 26, runningMode ? "Running Mode" : "Cycling Mode", 1, uiMuted());
  display.fillRoundRect(154, y + 10, 66, 28, 14, runningMode ? ORANGE : TEAL);
  centeredLabel(154, y + 17, 66, runningMode ? "RUN" : "RIDE", 1, 0xFFFF);

  // Tile 4: Speed Deadzone info
  y = 238;
  card(6, y, 228, 44, uiCard());
  drawSatelliteIcon(display, 16, y + 12, uiFg());
  label(44, y + 8, "GPS SPEED DEADZONE", 1, uiFg());
  label(44, y + 24, runningMode ? "Run: < 1.8 km/h clamped to 0" : "Ride: < 1.2 km/h clamped to 0", 1, uiMuted());
}'''

target_act_settings_clean = target_act_settings.replace('\r\n', '\n')
if '\r\n' in qs:
    target_act_settings_clean = target_act_settings_clean.replace('\n', '\r\n')

new_act_settings = '''static void drawActivitySettingsApp() {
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
  label(44, y + 20, runningMode ? "Run: < 1.8 km/h clamped to 0" : "Ride: < 1.2 km/h clamped to 0", 1, uiMuted());
}'''
if '\r\n' in qs:
    new_act_settings = new_act_settings.replace('\n', '\r\n')

assert target_act_settings_clean in qs, 'target_act_settings not found'
qs = qs.replace(target_act_settings_clean, new_act_settings, 1)

# Update tapActivitySettings to handle tile 4
target_tap_settings = '''  // Tile 3: Active Sport Toggle (y=184..232)
  if (y >= 184 && y < 232) {
    runningMode = !runningMode;
    saveActivityConfig();
    uiRevision++;
    return;
  }
}'''

target_tap_settings_clean = target_tap_settings.replace('\r\n', '\n')
if '\r\n' in qs:
    target_tap_settings_clean = target_tap_settings_clean.replace('\n', '\r\n')

new_tap_settings = '''  // Tile 3: Active Sport Toggle (y=154..196)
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
}'''
if '\r\n' in qs:
    new_tap_settings = new_tap_settings.replace('\n', '\r\n')

assert target_tap_settings_clean in qs, 'target_tap_settings not found'
qs = qs.replace(target_tap_settings_clean, new_tap_settings, 1)

with open('firmware/src/quick_settings.h', 'w', encoding='utf-8', newline='') as f:
    f.write(qs)
print('Updated quick_settings.h (settings & timers) successfully!')
