#pragma once
static void drawGlobalNav();
RTC_DATA_ATTR static uint32_t rtc_last_epoch = 0;
RTC_DATA_ATTR static uint32_t rtc_last_millis = 0;

static void persistSystemTime() {
  time_t now = time(nullptr);
  if (now >= 1704067200) {
    rtc_last_epoch = (uint32_t)now;
    rtc_last_millis = millis();
    Preferences p;
    if (p.begin("clock", false)) {
      p.putULong("epoch", (uint32_t)now);
      p.end();
    }
  }
}

static void restoreSystemTime() {
  time_t now = time(nullptr);
  if (now >= 1704067200) return; // Already valid

  if (rtc_last_epoch >= 1704067200) {
    uint32_t elapsedSec = (millis() - rtc_last_millis) / 1000UL;
    timeval tv = {(time_t)(rtc_last_epoch + elapsedSec), 0};
    settimeofday(&tv, nullptr);
    return;
  }

  Preferences p;
  if (p.begin("clock", true)) {
    uint32_t saved = p.getULong("epoch", 0);
    p.end();
    if (saved >= 1704067200) {
      timeval tv = {(time_t)saved, 0};
      settimeofday(&tv, nullptr);
    }
  }
}

#include "smooth_clock56.h"

#include <Preferences.h>
#include "smooth_digits48.h"

enum SettingsSubpage {
  SET_MAIN,
  SET_THEME,
  SET_FONT,
  SET_APPS_LAYOUT,
  SET_LANGUAGE,
  SET_TIME_REGION,
  SET_SECURITY,
  SET_RESET,
  SET_POWER,
  SET_BATTERY
};

static SettingsSubpage settingsPage = SET_MAIN;

enum LockScreenMode {
  LOCK_HERO,
  LOCK_KEYPAD
};

static LockScreenMode lockScreenMode = LOCK_HERO;

// Security / Screen Lock State
static bool screenLockEnabled = false;
static String screenLockPin = "1234";
static bool screenLocked = false;
static String pinInput = "";
static bool pinError = false;
static uint32_t pinErrorMs = 0;
static bool settingChangePin = false;
static String secMessage = "";

// Timeout & Dark mode
static int screenTimeoutSec = 60; // Default 1 min
static const int TIMEOUT_PRESETS[] = {10, 30, 60, 180, 300, 0};
static const char* TIMEOUT_LABELS[] = {"10 sec", "30 sec", "1 min", "3 min", "5 min", "Never"};
static const int NUM_TIMEOUT_PRESETS = 6;
static bool lockscreenDarkOnly = true;
static bool screenBlanked = false;
static uint32_t lastTouchActivityMs = 0;

// Reset State
static bool settingFormatConfirm = false;
static String resetMessage = "";

// Forward declarations of core quick_settings functions
static void enterPowerOff();
static uint16_t blendText(uint16_t fg, uint16_t bg, int a);
static void setDarkTheme(bool value);
static void setAppsListView(bool value);
static void setAppsLayoutMode(uint8_t mode);
extern bool appsListView;
extern uint8_t appsLayoutMode;
static void setActiveFont(uint8_t id);
extern uint8_t activeFontId;

static void initSecuritySettings() {
  static bool loaded = false;
  if (!loaded) {
    Preferences p;
    if (p.begin("security", true)) {
      screenLockEnabled = p.getBool("lock_en", false);
      screenLockPin = p.getString("lock_pin", "1234");
      screenTimeoutSec = p.getInt("timeout_s", 60);
      lockscreenDarkOnly = p.getBool("lock_dark", true);
      p.end();
    }
    if (screenLockPin.length() != 4) screenLockPin = "1234";
    if (screenLockEnabled) {
      screenLocked = true;
      lockScreenMode = LOCK_HERO;
    }
    loaded = true;
  }
}

static void saveSecuritySettings() {
  Preferences p;
  if (p.begin("security", false)) {
    p.putBool("lock_en", screenLockEnabled);
    p.putString("lock_pin", screenLockPin);
    p.putInt("timeout_s", screenTimeoutSec);
    p.putBool("lock_dark", lockscreenDarkOnly);
    p.end();
  }
}

static bool wipeSdCardDir(const char* dirPath) {
  if (!sdOk) return false;
  File root = SD_MMC.open(dirPath);
  if (!root || !root.isDirectory()) return false;
  File file = root.openNextFile();
  while (file) {
    String p = file.path();
    if (file.isDirectory()) {
      wipeSdCardDir(p.c_str());
      SD_MMC.rmdir(p.c_str());
    } else {
      SD_MMC.remove(p.c_str());
    }
    file = root.openNextFile();
  }
  return true;
}

static void executeSdFormat() {
  drawLoadingScreen("Formatting SD...", "Please wait!", HOME_SETTINGS);
  if (!sdOk) {
    resetMessage = "SD Card not mounted!";
    return;
  }
  wipeSdCardDir("/sd");
  SD_MMC.mkdir("/maps");
  SD_MMC.mkdir("/activities");
  SD_MMC.mkdir("/routes");
  g_mapCache.begin();
  resetMessage = "SD wiped! Core folders reset.";
}

static void executeSoftReset() {
  drawLoadingScreen("Rebooting device...", "Please wait!", HOME_SETTINGS);
  if (rideStarted || activityFile) saveActivity();
  delay(600);
  ESP.restart();
}

static void drawCircularPinKeypad(uint16_t fg, uint16_t muted, uint16_t cardBg) {
  const char* digits[3][3] = {
    {"1", "2", "3"},
    {"4", "5", "6"},
    {"7", "8", "9"}
  };
  const int rowY[4] = {89, 144, 199, 254};
  const int colX[3] = {60, 120, 180};
  const int btnRadius = 25;
  const int btnDiameter = 50;
  const int btnGap = 10;

  for (int r = 0; r < 3; r++) {
    for (int c = 0; c < 3; c++) {
      int cx = colX[c];
      int cy = rowY[r];
      display.fillCircle(cx, cy, btnRadius, cardBg);
      display.drawCircle(cx, cy, btnRadius, darkTheme ? 0x2945 : 0xD6BA);
      centeredLabel(cx - btnRadius, cy - 7, btnDiameter, digits[r][c], 2, fg);
    }
  }

  int capsuleX = colX[0] - btnRadius;
  int capsuleY = rowY[3] - btnRadius;
  int capsuleW = btnDiameter * 2 + btnGap;
  int capsuleH = btnDiameter;
  display.fillRoundRect(capsuleX, capsuleY, capsuleW, capsuleH, btnRadius, cardBg);
  display.drawRoundRect(capsuleX, capsuleY, capsuleW, capsuleH, btnRadius, darkTheme ? 0x2945 : 0xD6BA);
  drawCustomIcon(display, 90 - 8, rowY[3] - 8, fg, CustomIcon::GoBackIcon);

  display.fillCircle(colX[2], rowY[3], btnRadius, cardBg);
  display.drawCircle(colX[2], rowY[3], btnRadius, darkTheme ? 0x2945 : 0xD6BA);
  centeredLabel(colX[2] - btnRadius, rowY[3] - 7, btnDiameter, "0", 2, fg);
}

static void handleCircularPinKeypadTap(int x, int y, bool isSettingNewPin) {
  if (y >= 60 && y < 227) {
    int r = (y < 117) ? 0 : (y < 172 ? 1 : 2);
    int c = (x < 90) ? 0 : (x < 150 ? 1 : 2);
    char digit = '1' + (r * 3 + c);
    if (pinInput.length() < 4) {
      pinInput += digit;
      pinError = false;
      uiRevision++;
    }
  } else if (y >= 227 && y < 282) {
    if (x < 150) {
      if (pinInput.length() > 0) {
        pinInput.remove(pinInput.length() - 1);
        pinError = false;
        uiRevision++;
        return;
      }
    } else {
      if (pinInput.length() < 4) {
        pinInput += '0';
        pinError = false;
        uiRevision++;
      }
    }
  }

  if (pinInput.length() == 4) {
    if (isSettingNewPin) {
      screenLockPin = pinInput;
      saveSecuritySettings();
      settingChangePin = false;
      pinInput = "";
      secMessage = "PIN: " + screenLockPin;
      uiRevision++;
    } else {
      if (pinInput == screenLockPin) {
        screenLocked = false;
        lockScreenMode = LOCK_HERO;
        pinInput = "";
        pinError = false;
        uiRevision++;
      } else {
        pinError = true;
        pinErrorMs = millis();
        pinInput = "";
        uiRevision++;
      }
    }
  }
}

static void drawSmoothClock48(int startY, int h12, int min, uint16_t fg) {
  char buf[8];
  snprintf(buf, sizeof(buf), "%02d:%02d", h12, min);

  const int colonAdvance = 14 * 16;
  int totalAdvance = 0;
  for (int i = 0; i < 5; i++) {
    char c = buf[i];
    if (c >= '0' && c <= '9') {
      totalAdvance += smoothDigitGlyphs48[c - '0'].advance;
    } else if (c == ':') {
      totalAdvance += colonAdvance;
    }
  }

  int pen = (120 * 16) - (totalAdvance / 2);
  for (int i = 0; i < 5; i++) {
    char c = buf[i];
    if (c >= '0' && c <= '9') {
      const auto& g = smoothDigitGlyphs48[c - '0'];
      int gx = (pen + 8) / 16 + g.x;
      int gy = startY + g.y;
      for (int row = 0; row < g.h; row++) {
        for (int col = 0; col < g.w; col++) {
          int idx = row * g.w + col;
          uint8_t bits = pgm_read_byte(&smoothDigitBits48[g.offset + idx / 2]);
          int a = (bits >> ((idx & 1) ? 0 : 4)) & 15;
          if (a) {
            uint16_t bg = display.backgroundPixel(gx + col, gy + row);
            display.drawPixel(gx + col, gy + row, blendText(fg, bg, a));
          }
        }
      }
      pen += g.advance;
    } else if (c == ':') {
      int cx = (pen + 8) / 16 + 7;
      display.fillCircle(cx, startY + 10, 3, fg);
      display.fillCircle(cx, startY + 24, 3, fg);
      pen += colonAdvance;
    }
  }
}

// Frame 14: Lock Screen Hero (Clock, Date, Up Chevron, Lock Button, "Swipe up to unlock")
static void drawSmoothClock56(int startY, int hour, int min, uint16_t fg) {
  char buf[8];
  snprintf(buf, sizeof(buf), "%02d:%02d", hour, min);
  int totalAdvance = 0;
  for (int i = 0; i < 5; i++) {
    char c = buf[i];
    int idx = (c >= '0' && c <= '9') ? (c - '0') : (c == ':' ? 10 : -1);
    if (idx >= 0) totalAdvance += pgm_read_word(&smoothClockGlyphs56[idx].advance);
  }
  int pen = (120 * 16) - (totalAdvance / 2);
  for (int i = 0; i < 5; i++) {
    char c = buf[i];
    int idx = (c >= '0' && c <= '9') ? (c - '0') : (c == ':' ? 10 : -1);
    if (idx >= 0) {
      uint16_t offset = pgm_read_word(&smoothClockGlyphs56[idx].offset);
      uint16_t advance = pgm_read_word(&smoothClockGlyphs56[idx].advance);
      uint8_t w = pgm_read_byte(&smoothClockGlyphs56[idx].w);
      uint8_t h = pgm_read_byte(&smoothClockGlyphs56[idx].h);
      int8_t gx_ofs = (int8_t)pgm_read_byte(&smoothClockGlyphs56[idx].x);
      int8_t gy_ofs = (int8_t)pgm_read_byte(&smoothClockGlyphs56[idx].y);

      int gx = (pen + 8) / 16 + gx_ofs;
      int gy = startY + (42 - h - gy_ofs);

      for (int row = 0; row < h; row++) {
        for (int col = 0; col < w; col++) {
          int bitIdx = row * w + col;
          uint8_t bits = pgm_read_byte(&smoothClockBits56[offset + bitIdx / 2]);
          int a = (bits >> ((bitIdx & 1) ? 0 : 4)) & 15;
          if (a) {
            uint16_t bg = display.backgroundPixel(gx + col, gy + row);
            display.drawPixel(gx + col, gy + row, blendText(fg, bg, a));
          }
        }
      }
      pen += advance;
    }
  }
}

// Frame 14: Lock Screen Hero (Clock, Date, Up Chevron, Lock Button, "Swipe up to unlock")
static void drawLockHeroScreen() {
  uint16_t bg = uiBg();
  uint16_t fg = uiFg();
  uint16_t muted = uiMuted();
  uint16_t cardBg = uiCard();

  statusBar(true, false);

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

  // Large 56px smooth digital clock centered at Y = 60 (or "--:--" until synced)
  if (timeValid) {
    drawSmoothClock56(60, h12, local.tm_min, fg);
  } else {
    centeredLabel(0, 66, 240, "--:--", 4, muted);
  }

  // Date subtitle centered at Y = 112 (size 0 = 12px smooth font, 8px below clock)
  centeredLabel(0, 112, 240, dateStr.c_str(), 0, fg);

  // Inverted downArrow chevron (up-arrow ^) above lock button centered at X = 108 (w = 24), Y = 200
  drawCustomIconFlippedV(display, 108, 200, muted, CustomIcon::downArrowIcon);

  // Circular lock button at X = 120, Y = 246, Radius = 26
  display.fillCircle(120, 246, 26, cardBg);
  display.drawCircle(120, 246, 26, darkTheme ? 0x2945 : 0xD6BA);
  // High-resolution unscaled 24x24 lock icon centered at (108, 234)
  drawCustomIcon(display, 108, 234, fg, CustomIcon::lockIconLarge);

  // Centered label at Y = 286 (increased font size: size 0 = 12px smooth anti-aliased font)
  centeredLabel(0, 286, 240, "Swipe up to unlock", 0, fg);
}

// Frame 15: Lock Screen Keypad (Status Bar, 4 PIN Dots, 3x4 Keypad, Universal Nav Bar)
static void drawLockKeypadScreen() {
  uint16_t bg = uiBg();
  uint16_t fg = uiFg();
  uint16_t muted = uiMuted();
  uint16_t cardBg = uiCard();

  statusBar(true, false);

  // 4 PIN Dots at Y = 48
  for (int i = 0; i < 4; i++) {
    int dx = 87 + i * 22;
    if (pinError) {
      display.fillCircle(dx, 48, 5, 0xF800);
    } else if (i < (int)pinInput.length()) {
      display.fillCircle(dx, 48, 5, fg);
    } else {
      display.fillCircle(dx, 48, 5, cardBg);
      display.drawCircle(dx, 48, 5, muted);
    }
  }

  // 3x3 Keypad buttons (radius = 25, diameter = 50, gap = 10)
  drawCircularPinKeypad(fg, muted, cardBg);

  // Universal Bottom Navigation Bar (y = 286..319)
  display.fillRect(0, 286, 240, 34, uiBg());
  drawCustomIcon(display, 42, 297, fg, CustomIcon::GoBackIcon);
  drawCustomIcon(display, 112, 297, fg, CustomIcon::HomeIcon);
}

static void drawLockScreen() {
  bool prevDark = darkTheme;
  if (lockscreenDarkOnly) darkTheme = true;
  display.fillScreen(uiBg());

  if (lockScreenMode == LOCK_HERO) {
    drawLockHeroScreen();
  } else {
    drawLockKeypadScreen();
  }

  darkTheme = prevDark;
}

static void tapLockScreen(int x, int y) {
  // Universal Navigation Bar tap: y >= 282 (Back / Home returns to hero lock screen)
  if (y >= 282) {
    if (lockScreenMode == LOCK_KEYPAD) {
      lockScreenMode = LOCK_HERO;
      pinInput = "";
      pinError = false;
      uiRevision++;
    }
    return;
  }

  if (lockScreenMode == LOCK_HERO) {
    // Only taps on circular lock button (cx = 120, cy = 246, radius = 36)
    int dx = x - 120, dy = y - 246;
    if (dx * dx + dy * dy <= 36 * 36) {
      if (screenLockEnabled) {
        lockScreenMode = LOCK_KEYPAD;
        pinInput = "";
        pinError = false;
      } else {
        screenLocked = false;
      }
      uiRevision++;
    }
    return;
  }

  handleCircularPinKeypadTap(x, y, false);
}

static float getEstimatedBatteryCurrentMa() {
  if (!batteryConnected) return 0.0f;
  if (batteryCharging) {
    if (batteryPercent >= 99) return 50.0f;
    if (batteryPercent >= 95) return 140.0f;
    if (batteryPercent >= 90) return 220.0f;
    return 340.0f;
  } else {
    return -s_batEstimatedLoadMa;
  }
}

static void getEstimatedBatteryTimeStr(char* buf, size_t bufLen) {
  if (!batteryConnected) {
    snprintf(buf, bufLen, "No battery detected");
    return;
  }
  const float kCapMah = 3000.0f;
  if (batteryCharging) {
    if (batteryPercent >= 100) {
      snprintf(buf, bufLen, "Fully Charged");
    } else {
      int remainPct = 100 - batteryPercent;
      int mins = (int)((remainPct / 100.0f) * kCapMah / 280.0f * 60.0f);
      if (mins < 3) mins = 3;
      if (mins >= 60) {
        snprintf(buf, bufLen, "%dh %02dm to full", mins / 60, mins % 60);
      } else {
        snprintf(buf, bufLen, "%d min to full", mins);
      }
    }
  } else {
    float draw = fabsf(getEstimatedBatteryCurrentMa());
    if (draw < 20.0f) draw = 150.0f;
    float remainMah = (batteryPercent / 100.0f) * kCapMah;
    int mins = (int)((remainMah / draw) * 60.0f);
    if (mins >= 60) {
      snprintf(buf, bufLen, "%dh %02dm left", mins / 60, mins % 60);
    } else {
      snprintf(buf, bufLen, "%d min left", mins);
    }
  }
}

// Minimal Top Battery Status Header & 18-Segment Bar (Figma Frames 402338 / 402341)
static void drawMinimalBatteryHeaderAndBar() {
  String pctStr = batteryConnected ? (String(batteryPercent) + "%") : "--%";
  if (batteryCharging) {
    int pctW = textWidth(pctStr, 4);
    int boltW = 20;
    int gap = 8;
    int totalW = boltW + gap + pctW;
    int startX = (DISP_W - totalW) / 2;
    drawLightningBolt(display, startX, 40, 0x3CE0);
    label(startX + boltW + gap, 39, pctStr, 4, uiFg());
  } else {
    uint16_t pctCol = batteryConnected ? (batteryPercent <= 15 ? 0xF800 : (batteryPercent <= 30 ? 0xFA60 : uiFg())) : uiMuted();
    centeredLabel(0, 39, DISP_W, pctStr, 4, pctCol);
  }

  // 18 vertical rounded pill segments (X=14..226, Y=81, W=8, H=44, R=4)
  int activeCount = batteryConnected ? constrain((batteryPercent * 18 + 50) / 100, (batteryPercent > 0 ? 1 : 0), 18) : 0;
  uint16_t activeCol = batteryCharging ? 0x3CE0 : (batteryPercent <= 15 ? 0xF800 : (batteryPercent <= 30 ? 0xFA60 : 0x3CE0));
  uint16_t inactiveCol = darkTheme ? 0x3186 : 0xD6BA;

  for (int i = 0; i < 18; i++) {
    int sx = 14 + i * 12;
    uint16_t col = (i < activeCount) ? activeCol : inactiveCol;
    display.fillRoundRect(sx, 81, 8, 44, 4, col);
  }
}

// Minimal Power / Shutdown Screen (Figma Frame 402341)
static void drawPowerMenuScreen(bool isSettingsView = false) {
  display.fillRect(0, 26, 240, 260, uiBg());

  // 1. Top Header & 18-segment bar (identical to Battery page)
  drawMinimalBatteryHeaderAndBar();

  // 2. Shut Down Button (Red pill: X=14..226, Y=142..206, H=64, R=32)
  display.fillRoundRect(14, 142, 212, 64, 32, 0xA800);
  centeredLabel(14, 162, 212, "Shut Down", 3, 0xFFFF);

  // 3. Restart Button (Dark grey pill: X=14..226, Y=214..278, H=64, R=32)
  display.fillRoundRect(14, 214, 212, 64, 32, uiCard());
  centeredLabel(14, 234, 212, "Restart", 3, uiFg());

  // Status bar & nav bar
  statusBar(true, false);
  display.fillRect(0, 286, 240, 34, uiBg());
  drawGlobalNav();
}

static void drawSettingsApp() {
  initSecuritySettings();

  if (settingsPage == SET_MAIN) {
    const char* titles[] = {"Theme & Font", "Language", "Time & Region", "Security", "Battery", "Power", "Reset"};
    CustomIcon icons[] = {
      CustomIcon::themeSwitcherIcon,
      CustomIcon::languageIcon,
      CustomIcon::historyIcon,
      CustomIcon::lockIconLarge,
      CustomIcon::batteryFullIcon,
      CustomIcon::powerIcon,
      CustomIcon::refreshIcon
    };

    display.fillRect(0, 26, 240, 264, uiBg());
    for (int i = 0; i < 7; i++) {
      int y = 38 - settingsScroll + i * 64;
      if (y + 54 <= 26 || y >= 286) continue;
      display.fillRoundRect(8, y, 224, 54, 27, uiCard());
      if (icons[i] == CustomIcon::batteryFullIcon) {
        drawCustomIcon(display, 22, y + 21, uiFg(), icons[i], 24, 12);
      } else if (icons[i] == CustomIcon::themeSwitcherIcon) {
        drawCrispThemeIcon(34, y + 27, uiFg());
      } else {
        drawCustomIcon(display, 22, y + 15, uiFg(), icons[i], 24, 24);
      }
      label(62, y + 19, titles[i], 2, uiFg());
      drawCustomIcon(display, 206, y + 19, uiMuted(), CustomIcon::goNextIcon, 16, 16);
    }
  }
  else if (settingsPage == SET_THEME) {
    // 1. Dark Mode Toggle Card (y = 38, h = 54, R = 27)
    display.fillRoundRect(8, 38, 224, 54, 27, uiCard());
    drawCrispThemeIcon(34, 38 + 27, uiFg());
    label(62, 38 + 19, "Dark Mode", 2, uiFg());

    // Toggle pill
    drawToggleSwitch(168, 38 + 27, darkTheme);

    // 2. System Font Card (y = 102, h = 54, R = 27)
    display.fillRoundRect(8, 102, 224, 54, 27, uiCard());
    drawCustomIcon(display, 22, 102 + 15, uiFg(), CustomIcon::fontIcon, 24, 24);
    label(62, 102 + 19, "System Font", 2, uiFg());
    drawCustomIcon(display, 206, 102 + 19, uiMuted(), CustomIcon::goNextIcon, 16, 16);

    // 3. Apps Screen Layout Card (y = 166, h = 54, R = 27)
    display.fillRoundRect(8, 166, 224, 54, 27, uiCard());
    drawCustomIcon(display, 22, 166 + 15, uiFg(), CustomIcon::allAppsIcon, 24, 24);
    label(62, 166 + 12, "Apps Layout", 2, uiFg());
    const char* curLayoutStr = (appsLayoutMode == 2) ? "Honeycomb" : (appsLayoutMode == 1 ? "List" : "Grid");
    label(62, 166 + 32, curLayoutStr, 0, 0x34C2);
    drawCustomIcon(display, 206, 166 + 19, uiMuted(), CustomIcon::goNextIcon, 16, 16);

    // 4. Info Card (y = 230, h = 54, R = 27)
    display.fillRoundRect(8, 230, 224, 54, 27, uiCard());
    drawCustomIcon(display, 22, 230 + 15, 0x34C2, CustomIcon::configureIconLarge, 24, 24);
    label(62, 230 + 14, "Active Font", 1, uiFg());
    label(62, 230 + 30, SYSTEM_FONT_NAMES[activeFontId], 0, 0x34C2);
  }
  else if (settingsPage == SET_APPS_LAYOUT) {
    const char* titles[] = {"Grid", "List", "Honeycomb"};
    const char* descs[] = {
      "Classic 2-column icon grid",
      "Single column list with labels",
      "Hexagonal Apple Watch style"
    };

    for (int i = 0; i < 3; i++) {
      int y = 42 + i * 76;
      bool sel = (appsLayoutMode == i);
      display.fillRoundRect(8, y, 224, 64, 18, uiCard());
      if (sel) {
        display.drawRoundRect(8, y, 224, 64, 18, 0x34C2);
        display.drawRoundRect(9, y + 1, 222, 62, 17, 0x34C2);
      }

      // Radio circle (cx = 32, cy = y + 32)
      display.drawCircle(32, y + 32, 8, sel ? 0x34C2 : uiMuted());
      if (sel) display.fillCircle(32, y + 32, 4, 0x34C2);

      label(52, y + 14, titles[i], 2, sel ? 0x34C2 : uiFg());
      label(52, y + 38, descs[i], 0, uiMuted());
    }
  }
  else if (settingsPage == SET_FONT) {
    display.fillRect(0, 26, 240, 264, uiBg());
    for (int i = 0; i < 6; i++) {
      int y = 38 - settingsScroll + i * 64;
      if (y + 54 <= 26 || y >= 286) continue;
      bool sel = (activeFontId == i);
      uint16_t pillBg = sel ? (darkTheme ? 0x0940 : 0xD753) : uiCard();
      uint16_t pillFg = sel ? (darkTheme ? 0x7FE0 : 0x2400) : uiFg();
      display.fillRoundRect(8, y, 224, 54, 27, pillBg);
      if (sel) display.drawRoundRect(8, y, 224, 54, 27, pillFg);

      display.drawCircle(28, y + 27, 8, sel ? pillFg : uiMuted());
      if (sel) display.fillCircle(28, y + 27, 4, pillFg);

      label(48, y + 19, SYSTEM_FONT_NAMES[i], 2, pillFg);
    }
  }
  else if (settingsPage == SET_LANGUAGE) {
    display.fillRect(0, 26, 240, 264, uiBg());
    uint16_t actBg = darkTheme ? 0x0940 : 0xD753;
    uint16_t actFg = darkTheme ? 0x7FE0 : 0x2400;

    // Active language capsule (R = 27)
    display.fillRoundRect(8, 38, 224, 54, 27, actBg);
    display.drawRoundRect(8, 38, 224, 54, 27, actFg);
    display.drawCircle(28, 65, 8, actFg);
    display.fillCircle(28, 65, 4, actFg);
    label(48, 57, "English (US)", 2, actFg);

    // Region / Default indicator capsule (R = 27)
    display.fillRoundRect(8, 102, 224, 54, 27, uiCard());
    drawCustomIcon(display, 22, 117, uiMuted(), CustomIcon::languageIcon, 24, 24);
    label(58, 121, "System Default", 2, uiFg());
  }
  else if (settingsPage == SET_TIME_REGION) {
    display.fillRect(0, 26, 240, 264, uiBg());
    time_t now = time(nullptr);
    char timeBuf[16] = "--:-- --";
    if (now >= 1704067200) {
      struct tm local;
      localtime_r(&now, &local);
      int h12 = local.tm_hour % 12 == 0 ? 12 : local.tm_hour % 12;
      snprintf(timeBuf, sizeof(timeBuf), "%d:%02d %s", h12, local.tm_min, local.tm_hour < 12 ? "AM" : "PM");
    }

    // Minimal Hero Clock (centered at top)
    centeredLabel(0, 44, DISP_W, timeBuf, 3, darkTheme ? 0x07FF : 0x0419);
    centeredLabel(0, 78, DISP_W, "IST  \xE2\x80\xA2  UTC+05:30", 1, uiMuted());

    // Capsule 1: Region (224x54, R = 27)
    display.fillRoundRect(8, 108, 224, 54, 27, uiCard());
    drawCustomIcon(display, 22, 123, 0x3DF7, CustomIcon::locationPinIcon, 24, 24);
    label(58, 127, "Asia / Kolkata", 2, uiFg());

    // Capsule 2: Auto-Sync Status (224x54, R = 27)
    bool synced = (now >= 1704067200);
    uint16_t sBg = synced ? (darkTheme ? 0x0940 : 0xD753) : (darkTheme ? 0x2800 : 0xFDE7);
    uint16_t sFg = synced ? (darkTheme ? 0x7FE0 : 0x2400) : (darkTheme ? 0xF800 : 0xC800);
    display.fillRoundRect(8, 172, 224, 54, 27, sBg);
    if (!darkTheme) display.drawRoundRect(8, 172, 224, 54, 27, sFg);
    drawCustomIcon(display, 22, 187, sFg, CustomIcon::historyIcon, 24, 24);
    label(58, 191, "AUTO SYNC", 2, sFg);
    const char* st = synced ? "OK" : "WAIT";
    label(216 - textWidth(st, 1), 195, st, 1, sFg);
  }
  else if (settingsPage == SET_SECURITY) {
    display.fillRect(0, 26, 240, 264, uiBg());
    if (settingChangePin) {
      centeredLabel(0, 32, DISP_W, "NEW PIN", 1, uiMuted());
      for (int i = 0; i < 4; i++) {
        int dx = 87 + i * 22;
        if (i < (int)pinInput.length()) display.fillCircle(dx, 54, 5, uiFg());
        else display.drawCircle(dx, 54, 5, uiMuted());
      }
      drawCircularPinKeypad(uiFg(), uiMuted(), uiCard());
    } else {
      // Row 1 (y = 38, two 108x54, R = 27 pills): PIN Lock Toggle & Screen Timeout
      uint16_t pinBg = screenLockEnabled ? (darkTheme ? 0x0940 : 0xD753) : uiCard();
      uint16_t pinFg = screenLockEnabled ? (darkTheme ? 0x7FE0 : 0x2400) : uiFg();
      display.fillRoundRect(8, 38, 108, 54, 27, pinBg);
      if (!darkTheme && screenLockEnabled) display.drawRoundRect(8, 38, 108, 54, 27, pinFg);
      drawCustomIcon(display, 20, 53, pinFg, CustomIcon::lockIconLarge, 24, 24);
      drawToggleSwitch(54, 38 + 27, screenLockEnabled);

      // Right Pill: Screen Timeout Preset
      display.fillRoundRect(124, 38, 108, 54, 27, uiCard());
      static const char* kShortTimeouts[] = {"10S", "30S", "1M", "3M", "5M", "INF"};
      const char* tShort = "1M";
      for (int i = 0; i < NUM_TIMEOUT_PRESETS; i++) {
        if (TIMEOUT_PRESETS[i] == screenTimeoutSec) { tShort = kShortTimeouts[i]; break; }
      }
      drawCrispBrightnessIcon(151, 65, 0xFA40);
      label(170, 57, tShort, 2, uiFg());

      // Row 2 (y = 102, 224x54, R = 27): Dark Lockscreen Toggle
      display.fillRoundRect(8, 102, 224, 54, 27, uiCard());
      drawCrispThemeIcon(34, 129, uiFg());
      label(58, 121, "Dark Lock", 2, uiFg());
      drawToggleSwitch(168, 102 + 27, lockscreenDarkOnly);

      // Row 3 (y = 166, 224x54, R = 27): Change PIN
      display.fillRoundRect(8, 166, 224, 54, 27, uiCard());
      drawCustomIcon(display, 22, 181, uiFg(), CustomIcon::configureIconLarge, 24, 24);
      label(58, 185, "Change PIN", 2, uiFg());
      drawCustomIcon(display, 206, 185, uiMuted(), CustomIcon::goNextIcon, 16, 16);

      // Row 4 (y = 230, 224x54, R = 27): Lock Now
      uint16_t lkBg = darkTheme ? 0x3800 : 0xFDD0;
      display.fillRoundRect(8, 230, 224, 54, 27, lkBg);
      if (!darkTheme) display.drawRoundRect(8, 230, 224, 54, 27, 0xF800);
      int lw = 24 + 8 + textWidth("Lock Now", 2);
      int lx = 8 + (224 - lw) / 2;
      drawCustomIcon(display, lx, 245, 0xF800, CustomIcon::lockIconLarge, 24, 24);
      label(lx + 32, 249, "Lock Now", 2, 0xF800);
    }
  }
  else if (settingsPage == SET_RESET) {
    display.fillRect(0, 26, 240, 264, uiBg());
    if (settingFormatConfirm) {
      drawCustomIcon(display, 104, 56, 0xF800, CustomIcon::warningIcon, 32, 32);
      centeredLabel(0, 104, DISP_W, "FORMAT SD?", 3, 0xF800);
      centeredLabel(0, 138, DISP_W, "Erases all SD files", 1, uiMuted());

      // Cancel (Left) & Erase (Right) circular pills (y = 196, h = 54, R = 27)
      display.fillRoundRect(8, 196, 108, 54, 27, uiCard());
      centeredLabel(8, 215, 108, "Cancel", 2, uiFg());

      display.fillRoundRect(124, 196, 108, 54, 27, 0xA800);
      centeredLabel(124, 215, 108, "Erase", 2, 0xFFFF);
    } else {
      // 1. Restart Pill (y = 42, h = 64, R = 32 matching Power menu)
      display.fillRoundRect(8, 42, 224, 64, 32, uiCard());
      centeredLabel(8, 62, 224, "Restart", 3, uiFg());

      // 2. Format SD Pill (y = 118, h = 64, R = 32 matching Shut Down style)
      display.fillRoundRect(8, 118, 224, 64, 32, 0xA800);
      centeredLabel(8, 138, 224, "Format SD", 3, 0xFFFF);

      // 3. Minimal SD Status Capsule (y = 202, h = 54, R = 27)
      display.fillRoundRect(8, 202, 224, 54, 27, uiCard());
      drawCustomIcon(display, 22, 217, sdOk ? 0x2564 : 0xF800, CustomIcon::sdCardIcon, 24, 24);
      String sdLbl = resetMessage.length() ? resetMessage : (sdOk ? sdStatus : "No SD Card");
      label(58, 223, sdLbl, 1, uiMuted());
    }
  }
  else if (settingsPage == SET_BATTERY) {
    display.fillRect(0, 26, 240, 260, uiBg());

    // 1. Top Header & 18-segment bar (Figma Frame 402338)
    drawMinimalBatteryHeaderAndBar();

    // 2. Dual-column electrical metrics (Y=142..198)
    // Left column: VOLTAGE
    centeredLabel(8, 142, 112, "VOLTAGE", 1, uiMuted());
    String voltStr = batteryConnected ? (String(batteryVoltage, 2) + "V") : "--V";
    centeredLabel(8, 160, 112, voltStr, 3, uiFg());
    centeredLabel(8, 188, 112, "3.7-4.2V", 1, uiMuted());

    // Right column: CURRENT
    centeredLabel(120, 142, 112, "CURRENT", 1, uiMuted());
    float curMa = getEstimatedBatteryCurrentMa();
    String curStr = !batteryConnected ? "0mA" : (curMa > 0 ? ("+" + String((int)curMa) + "mA") : (String((int)curMa) + "mA"));
    centeredLabel(120, 160, 112, curStr, 3, uiFg());
    const char* curDesc = batteryCharging ? (batteryPercent >= 100 ? "FULL CHARGE" : "CHARGING") : "SYS LOAD";
    centeredLabel(120, 188, 112, curDesc, 1, uiMuted());

    // 3. Bottom Pill Card: Battery Life / Charge status (X=14..226, Y=214..278, H=64, R=32)
    display.fillRoundRect(14, 214, 212, 64, 32, uiCard());
    char estBuf[32];
    getEstimatedBatteryTimeStr(estBuf, sizeof(estBuf));
    centeredLabel(14, 234, 212, estBuf, 3, uiFg());
  }
  else if (settingsPage == SET_POWER) {
    drawPowerMenuScreen(true);
  }

  // Redraw fixed status bar and navigation bar for all settings pages
  statusBar(true, false);
  display.fillRect(0, 286, 240, 34, uiBg());
  drawGlobalNav();
}

static void tapSettings(int x, int y) {
  if (settingsPage == SET_MAIN) {
    if (x >= 8 && x <= 232 && y >= 26 && y < 286) {
      int yScrolled = y - 38 + settingsScroll;
      int item = yScrolled / 64;
      if (item >= 0 && item < 7 && (yScrolled % 64) < 54) {
        if (item == 0) { settingsPage = SET_THEME; uiRevision++; }
        else if (item == 1) { settingsPage = SET_LANGUAGE; uiRevision++; }
        else if (item == 2) { settingsPage = SET_TIME_REGION; uiRevision++; }
        else if (item == 3) { settingsPage = SET_SECURITY; secMessage = ""; uiRevision++; }
        else if (item == 4) { settingsPage = SET_BATTERY; uiRevision++; }
        else if (item == 5) { settingsPage = SET_POWER; uiRevision++; }
        else if (item == 6) { settingsPage = SET_RESET; resetMessage = ""; settingFormatConfirm = false; uiRevision++; }
      }
    }
  }
  else if (settingsPage == SET_THEME) {
    if (x >= 8 && x <= 232 && y >= 38 && y < 92) {
      setDarkTheme(!darkTheme);
      uiRevision++;
    } else if (x >= 8 && x <= 232 && y >= 102 && y < 156) {
      settingsScroll = 0;
      settingsPage = SET_FONT;
      uiRevision++;
    } else if (x >= 8 && x <= 232 && y >= 166 && y < 220) {
      settingsPage = SET_APPS_LAYOUT;
      uiRevision++;
    } else if (x >= 8 && x <= 232 && y >= 230 && y < 284) {
      settingsScroll = 0;
      settingsPage = SET_FONT;
      uiRevision++;
    }
  }
  else if (settingsPage == SET_APPS_LAYOUT) {
    if (x >= 8 && x <= 232) {
      for (int i = 0; i < 3; i++) {
        int iy = 42 + i * 76;
        if (y >= iy && y < iy + 64) {
          setAppsLayoutMode(i);
          uiRevision++;
          break;
        }
      }
    }
  }
  else if (settingsPage == SET_FONT) {
    if (x >= 8 && x <= 232 && y >= 26 && y < 286) {
      int yScrolled = y - 38 + settingsScroll;
      int item = yScrolled / 64;
      if (item >= 0 && item < 6 && (yScrolled % 64) < 54) {
        setActiveFont(item);
        uiRevision++;
      }
    }
  }
  else if (settingsPage == SET_SECURITY) {
    if (settingChangePin) {
      handleCircularPinKeypadTap(x, y, true);
    } else {
      // Row 1 (y = 38..94): Screen Lock (Left) | Screen Timeout (Right)
      if (y >= 38 && y < 94) {
        if (x >= 8 && x < 118) {
          screenLockEnabled = !screenLockEnabled;
          saveSecuritySettings();
          uiRevision++;
        } else if (x >= 122 && x <= 232) {
          int curIdx = 2;
          for (int i = 0; i < NUM_TIMEOUT_PRESETS; i++) {
            if (TIMEOUT_PRESETS[i] == screenTimeoutSec) { curIdx = i; break; }
          }
          curIdx = (curIdx + 1) % NUM_TIMEOUT_PRESETS;
          screenTimeoutSec = TIMEOUT_PRESETS[curIdx];
          saveSecuritySettings();
          uiRevision++;
        }
      }
      // Row 2 (y = 102..156): Dark Lock Toggle
      else if (x >= 8 && x <= 232 && y >= 102 && y < 156) {
        lockscreenDarkOnly = !lockscreenDarkOnly;
        saveSecuritySettings();
        uiRevision++;
      }
      // Row 3 (y = 166..220): Change PIN
      else if (x >= 8 && x <= 232 && y >= 166 && y < 220) {
        settingChangePin = true;
        pinInput = "";
        secMessage = "";
        uiRevision++;
      }
      // Row 4 (y = 230..284): Lock Now
      else if (x >= 8 && x <= 232 && y >= 230 && y < 284) {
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
      if (y >= 196 && y < 252) {
        if (x >= 8 && x < 118) { // Cancel
          settingFormatConfirm = false;
          uiRevision++;
        } else if (x >= 122 && x <= 232) { // Erase
          settingFormatConfirm = false;
          executeSdFormat();
          uiRevision++;
        }
      }
    } else {
      // Restart pill (y = 42..106)
      if (x >= 8 && x <= 232 && y >= 42 && y < 106) {
        executeSoftReset();
      }
      // Format SD pill (y = 118..182)
      else if (x >= 8 && x <= 232 && y >= 118 && y < 182) {
        settingFormatConfirm = true;
        uiRevision++;
      }
    }
  }
  else if (settingsPage == SET_POWER) {
    // Shut Down (Red pill: X=14..226, Y=142..206)
    if (x >= 14 && x <= 226 && y >= 142 && y <= 206) {
      drawLoadingScreen("Shutting down...", "Saving data", HOME_SETTINGS);
      delay(300);
      enterPowerOff();
    }
    // Restart (Dark grey pill: X=14..226, Y=214..278)
    else if (x >= 14 && x <= 226 && y >= 214 && y <= 278) {
      executeSoftReset();
    }
  }
  else if (settingsPage == SET_BATTERY) {
    // Tapping forces immediate ADC read & refresh
    if (x >= 8 && x <= 232 && y >= 36 && y <= 276) {
      updateBattery(true);
      uiRevision++;
    }
  }
}
