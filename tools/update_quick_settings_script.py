with open('firmware/src/quick_settings.h', 'r', encoding='utf-8') as f:
    text = f.read()

new_weather_app = """static void drawWeatherApp() {
  statusBar(true, false);

  const WeatherData& wData = WeatherService::instance().getData();

  // If no valid data and Wi-Fi connected, attempt fetch or SD cache (non-blocking)
  if (!wData.valid && !WeatherService::instance().isFetching()) {
    if (WiFi.status() == WL_CONNECTED) {
      float curLat = (ride.gpsFixed && isfinite(ride.lat) && ride.lat != 0.0f) ? (float)ride.lat : 22.5726f;
      float curLon = (ride.gpsFixed && isfinite(ride.lon) && ride.lon != 0.0f) ? (float)ride.lon : 88.4258f;
      WeatherService::instance().fetchWeather(curLat, curLon);
    } else {
      WeatherService::instance().loadFromSdCache();
    }
  }

  display.fillRect(0, 26, 240, 260, uiBg());

  if (weatherSubpage == 0) {
    // =============================================================
    // PAGE 0: TODAY'S WEATHER (Figma Frame 402339)
    // =============================================================
    if (wData.valid) {
      // 1. Hero Line 1: Weather Condition Icon + Current Temperature
      String tStr = String((int)roundf(wData.curTemp)) + "\\xC2\\xB0" + "C";
      int tw = textWidth(tStr, 4);
      int iconW = 32;
      int gap = 10;
      int totalW = iconW + gap + tw;
      int startX = (DISP_W - totalW) / 2;
      WeatherService::drawConditionIcon(display, startX + iconW / 2, 54, iconW, wData.curWeatherCode, darkTheme);
      label(startX + iconW + gap, 38, tStr, 4, uiFg());

      // 2. Hero Line 2: "TODAY, LOCATION"
      String locStr = "TODAY, " + String(wData.locationName);
      locStr.toUpperCase();
      centeredLabel(0, 80, DISP_W, locStr, 1, uiMuted());

      // 3. Hero Line 3: "↑ 29°  ↓ 21°"
      String hlStr = "\\xE2\\x86\\x91 " + String((int)roundf(wData.todayTempMax)) + "\\xC2\\xB0  \\xE2\\x86\\x93 " + String((int)roundf(wData.todayTempMin)) + "\\xC2\\xB0";
      centeredLabel(0, 100, DISP_W, hlStr, 2, uiFg());

      // 4. 2x2 Metric Grid (Cards: 108x68, R=16)
      // 4A. Card 1: RAIN (Top-Left: X=8, Y=126)
      display.fillRoundRect(8, 126, 108, 68, 16, uiCard());
      label(22, 136, "RAIN", 1, uiMuted());
      label(22, 150, String(wData.todayRainProb) + "%", 3, uiFg());
      label(22, 175, String(wData.curPrecip, 1) + "mm", 1, uiMuted());

      // 4B. Card 2: HUMIDITY (Top-Right: X=124, Y=126)
      display.fillRoundRect(124, 126, 108, 68, 16, uiCard());
      label(138, 136, "HUMIDITY", 1, uiMuted());
      label(138, 150, String(wData.curHumidity) + "%", 3, uiFg());
      label(138, 175, String((int)roundf(wData.curPressure)) + "hPa", 1, uiMuted());

      // 4C. Card 3: WIND (Bottom-Left: X=8, Y=202)
      display.fillRoundRect(8, 202, 108, 68, 16, uiCard());
      label(22, 212, "WIND", 1, uiMuted());
      label(22, 226, String((int)roundf(wData.curWindSpeed)) + " km/h", 3, uiFg());
      const char* dirStr = WeatherService::getWindDirStr(wData.curWindDir);
      label(22, 251, String(dirStr) + " " + String(wData.curWindDir) + "\\xC2\\xB0", 1, uiMuted());

      // 4D. Card 4: UV INDEX (Bottom-Right: X=124, Y=202)
      display.fillRoundRect(124, 202, 108, 68, 16, uiCard());
      label(138, 212, "UV INDEX", 1, uiMuted());
      float uv = wData.todayUvIndex;
      label(138, 226, String(uv, 1), 3, uiFg());
      const char* uvDesc = (uv < 3.0f) ? "LOW" : (uv < 6.0f) ? "MOD" : (uv < 8.0f) ? "HIGH" : "V.HIGH";
      uint16_t uvCol = (uv < 3.0f) ? 0x07E0 : (uv < 6.0f) ? 0xFFE0 : (uv < 8.0f) ? 0xFA60 : 0xF800;
      label(138, 251, uvDesc, 1, uvCol);
    } else {
      // Offline / Syncing State
      WeatherService::drawConditionIcon(display, 120, 90, 48, 1, darkTheme);
      if (WeatherService::instance().isFetching()) {
        centeredLabel(0, 140, DISP_W, "Updating Weather...", 2, uiFg());
        centeredLabel(0, 166, DISP_W, "Connecting to Open-Meteo", 1, 0x05BF);
      } else {
        centeredLabel(0, 140, DISP_W, "Weather Offline", 2, uiFg());
        centeredLabel(0, 166, DISP_W, "Connect Wi-Fi to sync forecast", 1, uiMuted());
      }
      centeredLabel(0, 220, DISP_W, "Tap anywhere to refresh", 1, uiMuted());
    }
  } else {
    // =============================================================
    // PAGE 1: 5-DAY FORECAST (Figma Frame 402340)
    // =============================================================
    float allMin = 100.0f, allMax = -100.0f;
    int count = min(wData.dailyCount > 0 ? wData.dailyCount : 5, 5);
    for (int i = 0; i < count; i++) {
      if (wData.valid && i < wData.dailyCount) {
        if (wData.daily[i].tempMin < allMin) allMin = wData.daily[i].tempMin;
        if (wData.daily[i].tempMax > allMax) allMax = wData.daily[i].tempMax;
      }
    }
    if (allMax <= allMin) { allMin = 15.0f; allMax = 30.0f; }
    float span = allMax - allMin;
    if (span < 1.0f) span = 1.0f;

    static const char* mockDays[] = {"TOM", "SUN", "MON", "TUE", "WED"};

    for (int i = 0; i < 5; i++) {
      int y = 34 + i * 50;
      display.fillRoundRect(8, y, 224, 40, 20, uiCard());

      // 1. Day Name: "TOM" for next day, then day of week
      const char* dName = (i == 0) ? "TOM" : (wData.valid && i < wData.dailyCount ? wData.daily[i].dayName : mockDays[i]);
      label(22, y + 11, dName, 2, uiFg());

      // 2. Weather Condition Icon
      int wCode = (wData.valid && i < wData.dailyCount) ? wData.daily[i].weatherCode : 0;
      WeatherService::drawConditionIcon(display, 76, y + 20, 18, wCode, darkTheme);

      // 3. Min Temp
      float tMin = (wData.valid && i < wData.dailyCount) ? wData.daily[i].tempMin : (20.0f + i);
      float tMax = (wData.valid && i < wData.dailyCount) ? wData.daily[i].tempMax : (24.0f + i);
      String minStr = String((int)roundf(tMin)) + "\\xC2\\xB0" + "C";
      String maxStr = String((int)roundf(tMax)) + "\\xC2\\xB0" + "C";
      label(102, y + 11, minStr, 2, uiFg());

      // 4. Horizontal Temperature Range Bar
      int barX = 146, barW = 32;
      int segX = barX + constrain((int)(((tMin - allMin) / span) * barW), 0, barW - 6);
      int segW = max(6, (int)(((tMax - tMin) / span) * barW));
      if (segX + segW > barX + barW) segW = (barX + barW) - segX;
      display.fillRoundRect(barX, y + 18, barW, 4, 2, darkTheme ? 0x3186 : 0xCE79);
      display.fillRoundRect(segX, y + 18, segW, 4, 2, 0xFA60);

      // 5. Max Temp
      label(188, y + 11, maxStr, 2, uiFg());
    }
  }

  // Fixed Navigation Bar
  display.fillRect(0, 286, DISP_W, 34, uiBg());
  drawGlobalNav();
}

"""

idx1 = text.find('static void drawWeatherApp() {')
idx2 = text.find('static void drawHomeSubpage(){')
assert idx1 > 0 and idx2 > idx1, 'drawWeatherApp bounds error'
text = text[:idx1] + new_weather_app + text[idx2:]

# 2. Update pollPowerUi with 1-min 100% auto cutoff
old_pwr = """static void pollPowerUi() {
  static bool armed=false, fired=false;"""
new_pwr = """static void pollPowerUi() {
  // Auto cutoff / power off when battery reaches 100% while charging and no touch for 1 minute
  static uint32_t s_fullChargeStartMs = 0;
  if (batteryCharging && batteryPercent >= 100) {
    if (s_fullChargeStartMs == 0) s_fullChargeStartMs = millis();
    uint32_t idleRef = (lastTouchActivityMs > s_fullChargeStartMs) ? lastTouchActivityMs : s_fullChargeStartMs;
    if (millis() - idleRef >= 60000UL) {
      enterPowerOff();
      return;
    }
  } else {
    s_fullChargeStartMs = 0;
  }

  static bool armed=false, fired=false;"""
assert old_pwr in text, 'pollPowerUi not found'
text = text.replace(old_pwr, new_pwr, 1)

# 3. Update shutdownDialog in drawLifecycleScreen
old_sd = """  if(shutdownDialog) {
    display.fillScreen(uiBg());
    label(24,72,"SHUT DOWN?",2,0xFFFF);
    label(16,116,"Current activity will be saved",1,0xFFFF);
    label(16,140,"USB uses deep-sleep standby",1,0x8410);
    if(shutdownPending){label(16,185,"Release power button",1,0xFFFF);return true;}
    card(12,205,102,48,0x4208);label(30,222,"CANCEL",1,0xFFFF);
    card(126,205,102,48,0xF800);label(147,222,"CONFIRM",1,0xFFFF);
  }"""
new_sd = """  if(shutdownDialog) {
    drawPowerMenuScreen(false);
    return true;
  }"""
assert old_sd in text, 'shutdownDialog in lifecycle not found'
text = text.replace(old_sd, new_sd, 1)

# 4. Update shutdownDialog touch in pollQuickTouch
old_sd_touch = """  if(shutdownDialog) {
    if(!shutdownPending && y>=205 && y<253) {
      if(x<120){shutdownDialog=false;uiRevision++;}
      else {shutdownPending=true;uiRevision++;}
    }
    return;
  }"""
new_sd_touch = """  if(shutdownDialog) {
    if(!shutdownPending && y>=142 && y<=206 && x>=14 && x<=226) {
      drawLoadingScreen("Shutting down...", "Saving data", HOME_SETTINGS);
      delay(300);
      enterPowerOff();
      return;
    } else if(!shutdownPending && y>=214 && y<=278 && x>=14 && x<=226) {
      ESP.restart();
      return;
    } else if(y >= 286 || (x < 14 || x > 226 || (y > 206 && y < 214))) {
      shutdownDialog = false;
      uiRevision++;
      return;
    }
    return;
  }"""
assert old_sd_touch in text, 'shutdownDialog touch not found'
text = text.replace(old_sd_touch, new_sd_touch, 1)

# 5. Update HOME_WEATHER quickTap
old_wtap = """    if (homePage == HOME_WEATHER) {
      if (y < 28 || y >= 290) return;
      int relY = y + weatherScroll;
      // Refresh / Wi-Fi Card: relY around 468..530
      if (relY >= 468 && relY <= 530 && x >= 8 && x <= 232) {
        if (WiFi.status() == WL_CONNECTED) {
          float curLat = (ride.gpsFixed && isfinite(ride.lat) && ride.lat != 0.0f) ? (float)ride.lat : 22.5726f;
          float curLon = (ride.gpsFixed && isfinite(ride.lon) && ride.lon != 0.0f) ? (float)ride.lon : 88.4258f;
          WeatherService::instance().fetchWeather(curLat, curLon, true);
        } else {
          quickOpen = true;
          quickDetail = 1; // Wi-Fi settings
        }
        uiRevision++;
        return;
      }
      return;
    }"""
new_wtap = """    if (homePage == HOME_WEATHER) {
      if (y < 28 || y >= 286) return;
      if (weatherSubpage == 0) {
        if (WiFi.status() == WL_CONNECTED) {
          float curLat = (ride.gpsFixed && isfinite(ride.lat) && ride.lat != 0.0f) ? (float)ride.lat : 22.5726f;
          float curLon = (ride.gpsFixed && isfinite(ride.lon) && ride.lon != 0.0f) ? (float)ride.lon : 88.4258f;
          WeatherService::instance().fetchWeather(curLat, curLon, true);
        } else {
          quickOpen = true;
          quickDetail = 1; // Wi-Fi settings
        }
        uiRevision++;
      }
      return;
    }"""
assert old_wtap in text, 'wtap not found'
text = text.replace(old_wtap, new_wtap, 1)

# 6. Update release() swipe handling for HOME_WEATHER
old_wrel = """      if (welcomeOpen && !quickOpen && homePage == HOME_MAIN) {
        int dx = endX - startX;
        int dy = endY - startY;
        if (startY < 124) {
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
      }"""
new_wrel = """      if (welcomeOpen && !quickOpen && homePage == HOME_MAIN) {
        int dx = endX - startX;
        int dy = endY - startY;
        if (startY < 124) {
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
      } else if (welcomeOpen && !quickOpen && homePage == HOME_WEATHER) {
        int dx = endX - startX;
        if (dx < -30 && weatherSubpage == 0) {
          weatherSubpage = 1;
          uiRevision++;
        } else if (dx > 30 && weatherSubpage == 1) {
          weatherSubpage = 0;
          uiRevision++;
        } else if (!moved) {
          quickTap(endX, endY);
        }
      } else if (!moved) {
        quickTap(endX, endY);
      }"""
assert old_wrel in text, 'wrel not found'
text = text.replace(old_wrel, new_wrel, 1)

# 7. Update weatherScroll in drag / touch scroll
old_wscroll1 = """    } else if (welcomeOpen && !quickOpen && homePage == HOME_WEATHER) {
      int next = constrain((int)roundf(weatherScroll + scrollVelocity), 0, WEATHER_MAX_SCROLL);
      if (next == weatherScroll || next == 0 || next == WEATHER_MAX_SCROLL) scrollVelocity = 0.0f;
      weatherScroll = next;"""
new_wscroll1 = """    } else if (welcomeOpen && !quickOpen && homePage == HOME_WEATHER) {
      scrollVelocity = 0.0f;"""
assert old_wscroll1 in text, 'wscroll1 not found'
text = text.replace(old_wscroll1, new_wscroll1, 1)

old_wscroll2 = """      } else if(welcomeOpen && !quickOpen && homePage == HOME_WEATHER){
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
        int offset=constrain(startScroll+startY-y,0,WEATHER_MAX_SCROLL);
        if(offset!=weatherScroll){weatherScroll=offset;uiRevision++;}"""
new_wscroll2 = """      } else if(welcomeOpen && !quickOpen && homePage == HOME_WEATHER){
        // Fixed 2-page weather app: no vertical scrolling"""
assert old_wscroll2 in text, 'wscroll2 not found'
text = text.replace(old_wscroll2, new_wscroll2, 1)

with open('firmware/src/quick_settings.h', 'w', encoding='utf-8') as f:
    f.write(text)

with open('schematikIO-Export/src/quick_settings.h', 'w', encoding='utf-8') as f:
    f.write(text)

print('Successfully applied all quick_settings.h updates and mirrored to schematikIO-Export!')
