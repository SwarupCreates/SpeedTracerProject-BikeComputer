#pragma once
static void drawGlobalNav();
RTC_DATA_ATTR static uint32_t rtc_last_epoch = 0;
RTC_DATA_ATTR static uint32_t rtc_last_millis = 0;

static void persistSystemTime(bool force = false) {
  time_t now = time(nullptr);
  if (now >= 1704067200) {
    rtc_last_epoch = (uint32_t)now;
    rtc_last_millis = millis();
    static uint32_t lastBackupMs = 0;
    auto& clock = RtcClock::instance();
    if (!force && ((clock.chipPresent && !clock.oscStopped) ||
        (lastBackupMs && millis() - lastBackupMs < 1800000UL))) return;
    lastBackupMs = millis();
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
  SET_LOCK_METRIC,
  SET_STRAVA_AUTH,
  SET_STRAVA_AUTH_KB,
  SET_RESET,
  SET_POWER,
  SET_BATTERY,
  SET_LOGS, SET_PORTAL
};

static SettingsSubpage settingsPage = SET_MAIN;
static uint8_t logsTab = 0; // 0 = Events, 1 = Battery Graph, 2 = CPU/RAM Live


static int logsMaxScroll() {
  int cnt = SystemLogs::instance().getLogCount();
  return max(0, cnt * 50 - 186);
}
static uint8_t stravaAuthField = 0; // 0 = Client ID, 1 = Client Secret, 2 = Refresh Token
static String stravaAuthEdit = "";
static bool stravaAuthReturnToSync = false;

enum LockScreenMode {
  LOCK_HERO,
  LOCK_KEYPAD
};

static LockScreenMode lockScreenMode = LOCK_HERO;

enum LockMetric3 : uint8_t {
  LOCK_M3_TIME = 0,
  LOCK_M3_SPEED,
  LOCK_M3_AVG_SPD,
  LOCK_M3_HR,
  LOCK_M3_ELEV,
  LOCK_M3_GAIN,
  LOCK_M3_CADENCE,
  LOCK_M3_STEPS,
  LOCK_M3_CALORIES,
  LOCK_M3_GRADE,
  LOCK_M3_POWER,
  LOCK_M3_STRIDE,
  NUM_LOCK_METRICS
};

static uint8_t lockMetric3 = LOCK_M3_TIME;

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
static bool doubleTapWake = true;
static bool screenBlanked = false;
static uint32_t lastTouchActivityMs = 0;

// Reset State
static bool settingFormatConfirm = false;
static String resetMessage = "";

// Forward declarations of core quick_settings functions
static void enterPowerOff();
static void drawStravaAuthSettingsPage();
static void tapStravaAuthSettingsPage(int x, int y);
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
      doubleTapWake = p.getBool("tap2_wake", true);
      lockMetric3 = p.getUChar("lock_m3", LOCK_M3_TIME);
      if (lockMetric3 >= NUM_LOCK_METRICS) lockMetric3 = LOCK_M3_TIME;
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
    p.putBool("tap2_wake", doubleTapWake);
    p.putUChar("lock_m3", lockMetric3);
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
  SystemLogs::instance().logShutdown(true);
  delay(600);
  persistSystemTime(true);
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

static const char* getLockMetricOptionName(uint8_t m) {
  switch (m) {
    case LOCK_M3_TIME:     return "Time Elapsed";
    case LOCK_M3_SPEED:    return "Live Speed / Pace";
    case LOCK_M3_AVG_SPD:  return "Avg Speed / Pace";
    case LOCK_M3_HR:       return "Heart Rate";
    case LOCK_M3_ELEV:     return "Elevation";
    case LOCK_M3_GAIN:     return "Elevation Gain";
    case LOCK_M3_CADENCE:  return "Cadence / SPM";
    case LOCK_M3_STEPS:    return "Steps";
    case LOCK_M3_CALORIES: return "Calories";
    case LOCK_M3_GRADE:    return "Slope Grade";
    case LOCK_M3_POWER:    return "Power";
    case LOCK_M3_STRIDE:   return "Stride Length";
    default:               return "Time Elapsed";
  }
}

static const char* getLockMetricShortName(uint8_t m) {
  switch (m) {
    case LOCK_M3_TIME:     return "TIME";
    case LOCK_M3_SPEED:    return "SPD";
    case LOCK_M3_AVG_SPD:  return "AVG";
    case LOCK_M3_HR:       return "HR";
    case LOCK_M3_ELEV:     return "ELEV";
    case LOCK_M3_GAIN:     return "GAIN";
    case LOCK_M3_CADENCE:  return "CAD";
    case LOCK_M3_STEPS:    return "STEPS";
    case LOCK_M3_CALORIES: return "KCAL";
    case LOCK_M3_GRADE:    return "GRADE";
    case LOCK_M3_POWER:    return "PWR";
    case LOCK_M3_STRIDE:   return "STRIDE";
    default:               return "TIME";
  }
}

static void getLockMetric3Display(uint8_t m, String& outLbl, String& outVal, uint16_t& outCol) {
  outCol = uiFg();
  switch (m) {
    case LOCK_M3_SPEED:
      outLbl = isFootSport() ? "LIVE PACE (MIN/KM)" : "LIVE SPEED (KM/H)";
      outVal = speedAvailable() ? (isFootSport() ? paceText(ride.speedKmh) : String(ride.speedKmh, 1)) : "--";
      outCol = darkTheme ? 0x475F : 0x0395;
      break;
    case LOCK_M3_AVG_SPD:
      outLbl = isFootSport() ? "AVG PACE (MIN/KM)" : "AVG SPEED (KM/H)";
      outVal = (ride.elapsedSec > 0) ? (isFootSport() ? paceText(ride.avgSpeedKmh) : String(ride.avgSpeedKmh, 1)) : "--";
      break;
    case LOCK_M3_HR: {
      outLbl = "HEART RATE (BPM)";
      bool hrOk = (bleHRReady && bleHR > 0);
      if (hrOk) {
        int z = calcHrZone(bleHR);
        const HrZoneColors &zc = HR_ZONE_PALETTES[z - 1];
        outVal = String(bleHR);
        outCol = darkTheme ? zc.textDark : zc.textLight;
      } else {
        outVal = "--";
        outCol = uiMuted();
      }
      break;
    }
    case LOCK_M3_ELEV:
      outLbl = "ELEVATION";
      outVal = altitudeAvailable() ? (String((int)lroundf(ride.altM)) + " M") : "--";
      outCol = TEAL;
      break;
    case LOCK_M3_GAIN:
      outLbl = "ELEVATION GAIN";
      outVal = altHadValid ? (String((int)lroundf(ride.elevationGainM)) + " M") : "--";
      outCol = 0xFDC0;
      break;
    case LOCK_M3_CADENCE:
      outLbl = isFootSport() ? "CADENCE (SPM)" : "CADENCE (RPM)";
      if (isFootSport()) {
        outVal = (imu.isReady() && ride.stepCadenceSpm > 0) ? String(ride.stepCadenceSpm) : "--";
      } else {
        bool cadOk = (bleCadReady || (sensors.cadencePhysical && millis() - externalSensorMs < 5000)) && ride.cadenceRpm > 0;
        outVal = cadOk ? String(ride.cadenceRpm) : "--";
      }
      break;
    case LOCK_M3_STEPS:
      outLbl = "TOTAL STEPS";
      outVal = imu.isReady() ? formatCompactSteps(ride.stepCount) : "--";
      outCol = imu.isReady() ? 0x2EC8 : uiMuted();
      break;
    case LOCK_M3_CALORIES:
      outLbl = "CALORIES (KCAL)";
      outVal = (calorieSeconds > 0) ? String((int)calorieEstimate) : "--";
      outCol = (calorieSeconds > 0) ? ORANGE : uiMuted();
      break;
    case LOCK_M3_GRADE:
      outLbl = "SLOPE GRADE";
      outVal = gradeAvailableForRecord() ? (String((int)lroundf(ride.gradePercent)) + "%") : "--";
      break;
    case LOCK_M3_POWER:
      outLbl = "POWER (WATTS)";
      outVal = (!isFootSport() && blePowerReady) ? String(ride.powerW) : "--";
      outCol = (!isFootSport() && blePowerReady) ? 0xFEE0 : uiMuted();
      break;
    case LOCK_M3_STRIDE:
      outLbl = "STRIDE LENGTH";
      outVal = (imu.isReady() && ride.strideLengthM > 0.1f) ? (String(ride.strideLengthM, 2) + "m") : "--";
      outCol = imu.isReady() ? 0x2EC8 : uiMuted();
      break;
    case LOCK_M3_TIME:
    default:
      outLbl = "TIME ELAPSED";
      outVal = durationText();
      break;
  }
}

// Frame 14: Lock Screen Hero (Shifts clock up during live activity to display 3 live metrics cleanly)
static void drawLockHeroScreen() {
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

  int clockY = rideStarted ? 38 : 60;
  int dateY = rideStarted ? 88 : 112;

  if (timeValid) {
    drawSmoothClock56(clockY, h12, local.tm_min, fg);
  } else {
    centeredLabel(0, clockY + 6, 240, "--:--", 4, muted);
  }
  centeredLabel(0, dateY, 240, dateStr.c_str(), 0, fg);

  if (rideStarted) {
    bool isPausedState = (ridePaused || autoPaused);
    uint16_t sportCol = isPausedState ? 0xFA60 : ((sportMode == SPORT_WALK) ? 0x2EC8 : ((sportMode == SPORT_RUN) ? ORANGE : TEAL));
    const char* statusLbl = isPausedState ? "PAUSED" : ((sportMode == SPORT_WALK) ? "WALKING" : ((sportMode == SPORT_RUN) ? "RUNNING" : "CYCLING"));
    int lw = textWidth(statusLbl, 1);
    int badgeW = 16 + 6 + lw;
    int bx = (240 - badgeW) / 2;
    drawCustomIcon(display, bx, 110, sportCol, currentSportSmallIcon(), 16, 16);
    label(bx + 22, 113, statusLbl, 1, sportCol);

    // Slot 1 (Top-Left Card): SPEED (Ride) / PACE (Run) / STEPS (Walk)
    display.fillRoundRect(8, 138, 108, 72, 22, cardBg);
    const char* m1Lbl = (sportMode == SPORT_WALK) ? "STEPS" : ((sportMode == SPORT_RUN) ? "PACE" : "SPEED");
    String m1Val;
    uint16_t m1Col = fg;
    if (sportMode == SPORT_WALK) {
      m1Val = imu.isReady() ? formatCompactSteps(ride.stepCount) : "--";
      m1Col = imu.isReady() ? 0x2EC8 : muted;
    } else if (sportMode == SPORT_RUN) {
      m1Val = speedAvailable() ? paceText(ride.speedKmh) : "--:--";
      m1Col = speedAvailable() ? fg : muted;
    } else {
      m1Val = speedAvailable() ? String(ride.speedKmh, 1) : "--";
      m1Col = speedAvailable() ? fg : muted;
    }
    centeredLabel(8, 150, 108, m1Lbl, 1, muted);
    int m1Sz = (textWidth(m1Val, 4) <= 94) ? 4 : ((textWidth(m1Val, 3) <= 94) ? 3 : 2);
    centeredLabel(8, 138 + 34 + (28 - textFont(m1Sz).cap) / 2, 108, m1Val, m1Sz, m1Col);

    // Slot 2 (Top-Right Card): DISTANCE
    display.fillRoundRect(124, 138, 108, 72, 22, cardBg);
    centeredLabel(124, 150, 108, "DIST (KM)", 1, muted);
    String distVal = String(ride.distanceKm, 2);
    int dSz = (textWidth(distVal, 4) <= 94) ? 4 : 3;
    centeredLabel(124, 138 + 34 + (28 - textFont(dSz).cap) / 2, 108, distVal, dSz, fg);

    // Slot 3 (Bottom Full-Width Customisable Card)
    display.fillRoundRect(8, 220, 224, 78, 24, cardBg);
    String m3Lbl, m3Val;
    uint16_t m3Col = fg;
    getLockMetric3Display(lockMetric3, m3Lbl, m3Val, m3Col);
    centeredLabel(8, 234, 224, m3Lbl, 1, muted);
    int m3Sz = (textWidth(m3Val, 4) <= 198) ? 4 : 3;
    centeredLabel(8, 220 + 36 + (30 - textFont(m3Sz).cap) / 2, 224, m3Val, m3Sz, m3Col);
    return;
  }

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
    if (!rideStarted) {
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

static void drawLogsResourceRow(int x, int y, const char* title, const char* detail, uint8_t pct, bool highAlert) {
  uint16_t cardBg = uiCard();
  uint16_t fillCol = highAlert ? 0xF800 : (pct >= 65 ? 0xFA60 : (darkTheme ? 0x3DF7 : 0x0395));
  uint16_t badgeBg = highAlert ? (darkTheme ? 0x3800 : 0xFDD0) : (darkTheme ? 0x0940 : 0xD753);
  uint16_t badgeFg = highAlert ? 0xF800 : (darkTheme ? 0x7FE0 : 0x2400);

  display.fillRoundRect(x, y, 224, 46, 16, cardBg);
  if (highAlert) display.drawRoundRect(x, y, 224, 46, 16, 0xF800);
  label(x + 12, y + 8, title, 1, uiFg());
  label(x + 12, y + 23, detail, 0, uiMuted());

  char pctStr[10];
  snprintf(pctStr, sizeof(pctStr), "%u%%", (unsigned)pct);
  int pw = textWidth(pctStr, 1);
  display.fillRoundRect(x + 212 - max(pw + 12, 34), y + 6, max(pw + 12, 34), 16, 8, badgeBg);
  centeredLabel(x + 212 - max(pw + 12, 34), y + 9, max(pw + 12, 34), pctStr, 0, badgeFg);

  // Progress bar
  int barX = x + 12, barY = y + 36, barW = 200;
  display.fillRoundRect(barX, barY, barW, 5, 2, darkTheme ? 0x2945 : 0xD6BA);
  int fw = constrain((barW * (int)pct) / 100, 3, barW);
  if (pct > 0) display.fillRoundRect(barX, barY, fw, 5, 2, fillCol);
}

static void drawLogsSettingsPage() {
  SystemLogs& sys = SystemLogs::instance();
  display.fillRect(0, 26, 240, 260, uiBg());

  // 3 Top Tabs (y = 34, h = 28)
  const char* tabLbls[3] = {"EVENTS", "BATTERY", "SYSTEM"};
  for (int t = 0; t < 3; t++) {
    int tx = 8 + t * 76;
    bool sel = (logsTab == t);
    uint16_t tBg = sel ? (darkTheme ? 0x09A5 : 0xCFF7) : uiCard();
    uint16_t tFg = sel ? (darkTheme ? 0x475F : 0x0395) : uiMuted();
    display.fillRoundRect(tx, 34, 72, 28, 14, tBg);
    if (!darkTheme && !sel) display.drawRoundRect(tx, 34, 72, 28, 14, 0xD6BA);
    centeredLabel(tx, 42, 72, tabLbls[t], 0, tFg);
  }

  if (logsTab == 0) {
    int cnt = sys.getLogCount();
    char hdr[32];
    snprintf(hdr, sizeof(hdr), "%d recent events", cnt);
    label(12, 70, hdr, 0, uiMuted());

    // Clear pill
    display.fillRoundRect(178, 67, 54, 18, 9, darkTheme ? 0x3800 : 0xFDD0);
    centeredLabel(178, 70, 54, "CLEAR", 0, 0xF800);

    if (cnt == 0) {
      display.fillRoundRect(8, 118, 224, 96, 20, uiCard());
      centeredLabel(16, 158, 208, "No logged events yet", 1, uiMuted());
      return;
    }

    int maxS = logsMaxScroll();
    if (settingsScroll > maxS) settingsScroll = maxS;
    if (settingsScroll < 0) settingsScroll = 0;

    for (int i = 0; i < cnt; i++) {
      int y = 90 - settingsScroll + i * 50;
      if (y < 62 || y >= 286) continue;
      const SysLogEntry& e = sys.getLogNewest(i);

      uint16_t dotCol = darkTheme ? 0x475F : 0x0395;
      if (e.kind == LOG_ACT_START) dotCol = darkTheme ? 0x07E0 : 0x2400;
      else if (e.kind == LOG_ACT_CLOSE) dotCol = darkTheme ? 0x3DF7 : 0x0395;
      else if (e.kind == LOG_SHUTDOWN) dotCol = 0xFA60;
      else if (e.kind == LOG_ALERT || (e.kind == LOG_BOOT && (strstr(e.msg, "WDT") || strstr(e.msg, "PANIC") || strstr(e.msg, "BROWNOUT")))) {
        dotCol = 0xF800;
      }

      display.fillRoundRect(8, y, 224, 44, 14, uiCard());
      if (!darkTheme) display.drawRoundRect(8, y, 224, 44, 14, 0xD6BA);
      display.fillCircle(20, y + 14, 4, dotCol);

      char tBuf[24];
      if (e.epoch >= 1704067200UL) {
        time_t tt = (time_t)e.epoch;
        struct tm tmL;
        localtime_r(&tt, &tmL);
        snprintf(tBuf, sizeof(tBuf), "%02d/%02d %02d:%02d:%02d",
                 tmL.tm_mday, tmL.tm_mon + 1, tmL.tm_hour, tmL.tm_min, tmL.tm_sec);
      } else {
        uint32_t m = e.uptimeSec / 60UL;
        uint32_t s = e.uptimeSec % 60UL;
        snprintf(tBuf, sizeof(tBuf), "UP %02lu:%02lu", (unsigned long)m, (unsigned long)s);
      }
      label(30, y + 8, tBuf, 0, uiMuted());

      String msgStr = String(e.msg);
      while (msgStr.length() && textWidth(msgStr, 0) > 208) msgStr.remove(msgStr.length() - 1);
      label(16, y + 24, msgStr, 0, uiFg());
    }
    // Mask header overlap while keeping nav/status clean
    display.fillRect(0, 62, 240, 26, uiBg());
    label(12, 70, hdr, 0, uiMuted());
    display.fillRoundRect(178, 67, 54, 18, 9, darkTheme ? 0x3800 : 0xFDD0);
    centeredLabel(178, 70, 54, "CLEAR", 0, 0xF800);
  }
  else if (logsTab == 1) {
    // Android-style Battery Usage Graph Since Last Full Charge
    display.fillRoundRect(8, 68, 224, 44, 16, uiCard());
    uint16_t batCol = batteryCharging ? (darkTheme ? 0x07E0 : 0x2400) : (batteryPercent <= 20 ? 0xF800 : uiFg());
    String curPct = batteryConnected ? (String(batteryPercent) + "%") : "--%";
    label(18, 76, curPct, 2, batCol);
    String vStr = batteryConnected ? (String(batteryVoltage, 2) + "V") : "";
    label(18, 96, vStr, 0, uiMuted());

    int bCnt = sys.getBatCount();
    uint32_t cycStart = sys.getBatCycleStartEpoch();
    time_t nowEp = time(nullptr);
    String spanStr = batteryCharging ? "Charging" : "Tracking";
    if (!batteryCharging && cycStart >= 1704067200UL && nowEp >= (time_t)cycStart) {
      uint32_t mins = (uint32_t)((nowEp - (time_t)cycStart) / 60L);
      char sb[28];
      if (mins >= 60) snprintf(sb, sizeof(sb), "Since full %luh%02lum", (unsigned long)(mins / 60), (unsigned long)(mins % 60));
      else snprintf(sb, sizeof(sb), "Since full %lum", (unsigned long)mins);
      spanStr = String(sb);
    } else if (!batteryCharging && bCnt >= 2) {
      const BatHistPoint& first = sys.getBatPoint(0);
      const BatHistPoint& last = sys.getBatPoint(bCnt - 1);
      int drop = (int)first.pct - (int)last.pct;
      if (drop >= 0) spanStr = "Used " + String(drop) + "% in log";
    }
    int sw = textWidth(spanStr, 0);
    label(222 - sw, 82, spanStr, 0, uiMuted());

    // Graph Container (x=8, y=118, w=224, h=162)
    display.fillRoundRect(8, 118, 224, 162, 18, uiCard());
    if (!darkTheme) display.drawRoundRect(8, 118, 224, 162, 18, 0xD6BA);

    const int gx = 40, gy = 132, gw = 180, gh = 114;
    uint16_t gridCol = darkTheme ? 0x2945 : 0xD6BA;
    for (int p = 0; p <= 100; p += 25) {
      int yy = gy + gh - (gh * p) / 100;
      display.drawFastHLine(gx, yy, gw, gridCol);
    }
    label(12, gy - 4, "100", 0, uiMuted());
    label(18, gy + gh / 2 - 4, "50", 0, uiMuted());
    label(24, gy + gh - 6, "0", 0, uiMuted());

    uint16_t* fb = display.getBuffer();
    if (bCnt >= 2) {
      bool useEpoch = sys.getBatPoint(0).epoch >= 1704067200UL;
      for (int i = 1; i < bCnt; ++i)
        if (sys.getBatPoint(i).epoch < sys.getBatPoint(i - 1).epoch) useEpoch = false;
      uint32_t tMin = useEpoch ? sys.getBatPoint(0).epoch : 0;
      uint32_t tMax = useEpoch ? sys.getBatPoint(bCnt - 1).epoch : bCnt - 1;
      if (tMax <= tMin) tMax = tMin + 1;

      int prevPx = gx;
      int prevPy = gy + gh - (gh * sys.getBatPoint(0).pct) / 100;
      for (int i = 1; i < bCnt; i++) {
        const BatHistPoint& bp = sys.getBatPoint(i);
        uint32_t tv = useEpoch ? bp.epoch : i;
        if (tv < tMin) tv = tMin;
        int px = gx + (int)(((uint64_t)(tv - tMin) * (uint64_t)gw) / (uint64_t)(tMax - tMin));
        px = constrain(px, gx, gx + gw);
        int py = gy + gh - (gh * bp.pct) / 100;
        py = constrain(py, gy, gy + gh);

        uint16_t lineCol = bp.chg ? (darkTheme ? 0x07E0 : 0x2400) : (bp.pct <= 20 ? 0xF800 : (darkTheme ? 0x3DF7 : 0x0395));
        uint16_t fillShade = blendText(lineCol, uiCard(), 5);
        int spanX = max(1, px - prevPx);
        for (int xx = prevPx; xx <= px; xx++) {
          int yy = prevPy + ((py - prevPy) * (xx - prevPx)) / spanX;
          if (yy < gy + gh) display.drawFastVLine(xx, yy, (gy + gh) - yy, fillShade);
        }
        mapRenderLineAA((float)prevPx, (float)prevPy, (float)px, (float)py, lineCol, 2, gx - 1, gy - 1, gx + gw + 1, gy + gh + 1, fb);
        prevPx = px;
        prevPy = py;
      }
      display.fillCircle(prevPx, prevPy, 3, batCol);

      // X-axis time labels
      char leftT[12] = "Start", rightT[12] = "Now";
      if (useEpoch) {
        time_t t0 = (time_t)sys.getBatPoint(0).epoch;
        struct tm l0; localtime_r(&t0, &l0);
        snprintf(leftT, sizeof(leftT), "%02d:%02d", l0.tm_hour, l0.tm_min);
        time_t t1 = (time_t)sys.getBatPoint(bCnt - 1).epoch;
        struct tm l1; localtime_r(&t1, &l1);
        snprintf(rightT, sizeof(rightT), "%02d:%02d", l1.tm_hour, l1.tm_min);
      }
      label(gx, gy + gh + 8, leftT, 0, uiMuted());
      int rw = textWidth(rightT, 0);
      label(gx + gw - rw, gy + gh + 8, rightT, 0, uiMuted());
    } else {
      int curY = gy + gh - (gh * constrain(batteryPercent, 0, 100)) / 100;
      display.drawFastHLine(gx, curY, gw, darkTheme ? 0x3DF7 : 0x0395);
      centeredLabel(gx, gy + gh / 2 - 6, gw, "Sampling battery...", 0, uiMuted());
    }
  }
  else {
    // LIVE CPU & RAM Telemetry + High-Threshold Warnings
    uint8_t c0 = sys.getCpu0Pct();
    uint8_t c1 = sys.getCpu1Pct();
    uint8_t hp = sys.getHeapUsedPct();
    uint8_t pp = sys.getPsramUsedPct();

    char b0[32], b1[32], b2[32], b3[32];
    snprintf(b0, sizeof(b0), "Radio / WiFi  (Alert >=%u%%)", (unsigned)SystemLogs::CPU_HIGH_PCT);
    snprintf(b1, sizeof(b1), "UI / GPS / SD (Alert >=%u%%)", (unsigned)SystemLogs::CPU_HIGH_PCT);
    snprintf(b2, sizeof(b2), "%u/%u KB free (Alert >=%u%%)", (unsigned)sys.getFreeHeapKb(), (unsigned)sys.getTotalHeapKb(), (unsigned)SystemLogs::RAM_HIGH_PCT);
    snprintf(b3, sizeof(b3), "%u/%u KB free (Alert >=%u%%)", (unsigned)sys.getFreePsramKb(), (unsigned)sys.getTotalPsramKb(), (unsigned)SystemLogs::PSRAM_HIGH_PCT);

    drawLogsResourceRow(8, 68,  "CPU Core 0", b0, c0, c0 >= SystemLogs::CPU_HIGH_PCT);
    drawLogsResourceRow(8, 120, "CPU Core 1", b1, c1, c1 >= SystemLogs::CPU_HIGH_PCT);
    drawLogsResourceRow(8, 172, "Internal RAM", b2, hp, hp >= SystemLogs::RAM_HIGH_PCT || sys.getFreeHeapKb() < 56);
    drawLogsResourceRow(8, 224, "PSRAM (8MB)", b3, pp, pp >= SystemLogs::PSRAM_HIGH_PCT);
  }
}

static void tapLogsSettingsPage(int x, int y) {
  if (y >= 32 && y <= 64) {
    for (int t = 0; t < 3; t++) {
      int tx = 8 + t * 76;
      if (x >= tx && x <= tx + 72) {
        logsTab = (uint8_t)t;
        settingsScroll = 0;
        uiRevision++;
        return;
      }
    }
  }
  if (logsTab == 0 && x >= 170 && x <= 236 && y >= 64 && y <= 90) {
    SystemLogs::instance().clearLogs();
    settingsScroll = 0;
    uiRevision++;
    return;
  }
}

static void drawSettingsApp() {
  initSecuritySettings();

  if (settingsPage == SET_MAIN) {
    const char* titles[] = {"Theme & Font", "Language", "Time & Region", "Security", "Strava Auth", "Battery", "Logs", "Power", "Reset", "Portal"};
    CustomIcon icons[] = {
      CustomIcon::themeSwitcherIcon,
      CustomIcon::languageIcon,
      CustomIcon::historyIcon,
      CustomIcon::lockIconLarge,
      CustomIcon::stravaIcon,
      CustomIcon::batteryFullIcon,
      CustomIcon::systemIconLarge,
      CustomIcon::powerIcon,
      CustomIcon::refreshIcon, CustomIcon::systemIconLarge
    };

    display.fillRect(0, 26, 240, 264, uiBg());
    for (int i = 0; i < 10; i++) {
      int y = 38 - settingsScroll + i * 64;
      if (y + 54 <= 26 || y >= 286) continue;
      display.fillRoundRect(8, y, 224, 54, 27, uiCard());
      if (icons[i] == CustomIcon::batteryFullIcon) {
        drawCustomIcon(display, 22, y + 21, uiFg(), icons[i], 24, 12);
      } else if (icons[i] == CustomIcon::stravaIcon) {
        drawCustomIcon(display, 25, y + 14, 0xFA80, icons[i], 18, 26);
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

      // Row 2 (y = 102): Two 108x54 pills: Dark Lock (Left) | Wake Mode 1-TAP/2-TAP (Right)
      uint16_t dlBg = lockscreenDarkOnly ? (darkTheme ? 0x0940 : 0xD753) : uiCard();
      uint16_t dlFg = lockscreenDarkOnly ? (darkTheme ? 0x7FE0 : 0x2400) : uiFg();
      display.fillRoundRect(8, 102, 108, 54, 27, dlBg);
      if (!darkTheme && lockscreenDarkOnly) display.drawRoundRect(8, 102, 108, 54, 27, dlFg);
      drawCrispThemeIcon(30, 129, dlFg);
      drawToggleSwitch(54, 102 + 27, lockscreenDarkOnly);

      uint16_t wkBg = doubleTapWake ? (darkTheme ? 0x09A5 : 0xCFF7) : uiCard();
      uint16_t wkFg = doubleTapWake ? (darkTheme ? 0x475F : 0x0395) : uiFg();
      display.fillRoundRect(124, 102, 108, 54, 27, wkBg);
      if (!darkTheme && doubleTapWake) display.drawRoundRect(124, 102, 108, 54, 27, wkFg);
      centeredLabel(124, 121, 108, doubleTapWake ? "2-TAP" : "1-TAP", 2, wkFg);

      // Row 3 (y = 166, 224x54, R = 27): Customisable 3rd Lock Metric Picker
      display.fillRoundRect(8, 166, 224, 54, 27, uiCard());
      drawCustomIcon(display, 22, 181, TEAL, CustomIcon::speedometerIcon, 24, 24);
      label(58, 185, "3rd Metric", 2, uiFg());
      const char* m3Short = getLockMetricShortName(lockMetric3);
      int m3W = textWidth(m3Short, 1);
      label(200 - m3W, 188, m3Short, 1, TEAL);
      drawCustomIcon(display, 208, 185, uiMuted(), CustomIcon::goNextIcon, 16, 16);

      // Row 4 (y = 230): Two 108x54 pills: Change PIN (Left) | Lock Now (Right)
      display.fillRoundRect(8, 230, 108, 54, 27, uiCard());
      drawCustomIcon(display, 24, 245, uiFg(), CustomIcon::configureIconLarge, 24, 24);
      label(58, 249, "PIN", 2, uiFg());

      uint16_t lkBg = darkTheme ? 0x3800 : 0xFDD0;
      display.fillRoundRect(124, 230, 108, 54, 27, lkBg);
      if (!darkTheme) display.drawRoundRect(124, 230, 108, 54, 27, 0xF800);
      drawCustomIcon(display, 140, 245, 0xF800, CustomIcon::lockIconLarge, 24, 24);
      label(172, 249, "Lock", 2, 0xF800);
    }
  }
  else if (settingsPage == SET_LOCK_METRIC) {
    display.fillRect(0, 26, 240, 264, uiBg());
    for (int i = 0; i < NUM_LOCK_METRICS; i++) {
      int y = 38 - settingsScroll + i * 64;
      if (y + 54 <= 26 || y >= 286) continue;
      bool sel = (lockMetric3 == i);
      uint16_t bg = sel ? (darkTheme ? 0x0940 : 0xD753) : uiCard();
      uint16_t fg = sel ? (darkTheme ? 0x7FE0 : 0x2400) : uiFg();
      display.fillRoundRect(8, y, 224, 54, 27, bg);
      if (!darkTheme && sel) display.drawRoundRect(8, y, 224, 54, 27, fg);
      label(24, y + 19, getLockMetricOptionName(i), 2, fg);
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
  else if (settingsPage == SET_STRAVA_AUTH || settingsPage == SET_STRAVA_AUTH_KB) {
    drawStravaAuthSettingsPage();
    return;
  }
  else if (settingsPage == SET_POWER) {
    drawPowerMenuScreen(true);
  }
  else if (settingsPage == SET_PORTAL) {
    display.fillRect(0, 26, 240, 260, uiBg());
    centeredLabel(0, 48, 240, "Ride portal", 2, uiFg());
    centeredLabel(0, 90, 240, "Wi-Fi: CycloComp", 1, uiFg());
    centeredLabel(0, 122, 240, "http://192.168.4.1", 1, uiFg());
    centeredLabel(0, 154, 240, "Login: bike", 1, uiFg());
    centeredLabel(0, 181, 240, "Wi-Fi and login password", 0, uiMuted());
    centeredLabel(0, 205, 240, portalKey, 2, uiFg());
    centeredLabel(0, 249, 240, "Closes after 3 min idle", 0, uiMuted());
  }
  else if (settingsPage == SET_LOGS) {
    drawLogsSettingsPage();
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
      if (item >= 0 && item < 10 && (yScrolled % 64) < 54) {
        if (item == 0) { settingsPage = SET_THEME; uiRevision++; }
        else if (item == 1) { settingsPage = SET_LANGUAGE; uiRevision++; }
        else if (item == 2) { settingsPage = SET_TIME_REGION; uiRevision++; }
        else if (item == 3) { settingsPage = SET_SECURITY; secMessage = ""; uiRevision++; }
        else if (item == 4) { settingsPage = SET_STRAVA_AUTH; stravaAuthReturnToSync = false; uiRevision++; }
        else if (item == 5) { settingsPage = SET_BATTERY; uiRevision++; }
        else if (item == 6) { settingsPage = SET_LOGS; logsTab = 0; settingsScroll = 0; uiRevision++; }
        else if (item == 7) { settingsPage = SET_POWER; uiRevision++; }
        else if (item == 9) { settingsPage = SET_PORTAL; openPortal(); uiRevision++; }
        else if (item == 8) { settingsPage = SET_RESET; resetMessage = ""; settingFormatConfirm = false; uiRevision++; }
      }
    }
  }
  else if (settingsPage == SET_LOGS) {
    tapLogsSettingsPage(x, y);
  }
  else if (settingsPage == SET_STRAVA_AUTH || settingsPage == SET_STRAVA_AUTH_KB) {
    tapStravaAuthSettingsPage(x, y);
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
      // Row 2 (y = 102..156): Dark Lock (Left) | Wake 1-TAP/2-TAP (Right)
      else if (y >= 102 && y < 156) {
        if (x >= 8 && x < 118) {
          lockscreenDarkOnly = !lockscreenDarkOnly;
          saveSecuritySettings();
          uiRevision++;
        } else if (x >= 122 && x <= 232) {
          doubleTapWake = !doubleTapWake;
          saveSecuritySettings();
          uiRevision++;
        }
      }
      // Row 3 (y = 166..220): Customisable 3rd Lockscreen Metric Picker
      else if (x >= 8 && x <= 232 && y >= 166 && y < 220) {
        settingsPage = SET_LOCK_METRIC;
        settingsScroll = 0;
        uiRevision++;
      }
      // Row 4 (y = 230..284): Change PIN (Left) | Lock Now (Right)
      else if (y >= 230 && y < 284) {
        if (x >= 8 && x < 118) {
          settingChangePin = true;
          pinInput = "";
          secMessage = "";
          uiRevision++;
        } else if (x >= 122 && x <= 232) {
          screenLocked = true;
          lockScreenMode = LOCK_HERO;
          pinInput = "";
          pinError = false;
          uiRevision++;
        }
      }
    }
  }
  else if (settingsPage == SET_LOCK_METRIC) {
    if (x >= 8 && x <= 232 && y >= 26 && y < 286) {
      int yScrolled = y - 38 + settingsScroll;
      int item = yScrolled / 64;
      if (item >= 0 && item < NUM_LOCK_METRICS && (yScrolled % 64) < 54) {
        lockMetric3 = (uint8_t)item;
        saveSecuritySettings();
        settingsPage = SET_SECURITY;
        settingsScroll = 0;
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
  else if (settingsPage == SET_STRAVA_AUTH || settingsPage == SET_STRAVA_AUTH_KB) {
    drawStravaAuthSettingsPage();
    return;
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
