import os

def update_file(path, replacements):
    with open(path, 'r', encoding='utf-8') as f:
        content = f.read()
    
    for old, new in replacements:
        assert old in content, f"Target string not found in {path}:\n{old[:100]}..."
        content = content.replace(old, new)
        
    with open(path, 'w', encoding='utf-8') as f:
        f.write(content)
    print(f"Successfully updated {path}")

# 1. Update firmware.cpp
fw_targets = [
    'firmware/src/firmware.cpp',
    'schematikIO-Export/src/firmware.cpp'
]

fw_replacements = [
    (
        'static uint16_t uiCard() { return darkTheme ? 0x18C3 : 0xDEFB; }',
        'static uint16_t uiCard() { return darkTheme ? 0x1082 : 0xDEFB; }'
    ),
    (
        '''  card(6, hudY, 111, hudH, uiCard());
  display.drawRoundRect(6, hudY, 111, hudH, 10, darkTheme ? 0x2945 : 0xD6BA);''',
        '''  card(6, hudY, 111, hudH, uiCard());
  if (!darkTheme) display.drawRoundRect(6, hudY, 111, hudH, 10, 0xD6BA);'''
    ),
    (
        '''  card(123, hudY, 111, hudH, uiCard());
  display.drawRoundRect(123, hudY, 111, hudH, 10, darkTheme ? 0x2945 : 0xD6BA);''',
        '''  card(123, hudY, 111, hudH, uiCard());
  if (!darkTheme) display.drawRoundRect(123, hudY, 111, hudH, 10, 0xD6BA);'''
    )
]

for p in fw_targets:
    update_file(p, fw_replacements)

# 2. Update route_archive.h
ra_targets = [
    'firmware/src/route_archive.h',
    'schematikIO-Export/src/route_archive.h'
]

old_sq_map = '''static void drawActivitySquareMap(int x, int y, int w, int h) {
  if (y + h <= 68 || y >= 290) return;
  display.fillRoundRect(x, y, w, h, 10, uiCard());
  display.drawRoundRect(x, y, w, h, 10, darkTheme ? 0x2945 : 0xD69A);

  if (previewLen < 2) {
    drawCustomIcon(display, x + 6, y + 6, 0xFFFF, CustomIcon::routeMapIcon);
    centeredLabel(x, y + h / 2 - 4, w, "No GPX", 1, uiMuted());
    return;
  }'''

new_sq_map = '''static void drawActivitySquareMap(int x, int y, int w, int h) {
  if (y + h <= 68 || y >= 290) return;
  display.fillRoundRect(x, y, w, h, 10, uiCard());
  if (!darkTheme) display.drawRoundRect(x, y, w, h, 10, 0xD69A);

  if (previewLen < 2) {
    drawCustomIcon(display, x + 8, y + 8, uiFg(), CustomIcon::routeMapIcon, 20, 20);
    centeredLabel(x, y + h / 2 - 4, w, "No GPX", 1, uiMuted());
    return;
  }'''

old_map_icon = '''  // Floating map icon at top-left
  drawCustomIcon(display, x + 6, y + 6, 0xFFFF, CustomIcon::routeMapIcon);
  display.drawRoundRect(x, y, w, h, 10, darkTheme ? 0x2945 : 0xD69A);'''

new_map_icon = '''  // Floating map icon at top-left: square 20x20 with uiFg()
  drawCustomIcon(display, x + 8, y + 8, uiFg(), CustomIcon::routeMapIcon, 20, 20);
  if (!darkTheme) display.drawRoundRect(x, y, w, h, 10, 0xD69A);'''

old_graph = '''static void drawActivityGraph(int x, int y, int w, int h, int col) {
  if (y + h <= 68 || y >= 290) return;
  display.fillRoundRect(x, y, w, h, 10, uiCard());
  display.drawRoundRect(x, y, w, h, 10, darkTheme ? 0x2945 : 0xD69A);

  float *vals = (col == 1 ? archiveHrValues : archiveSpeedValues);
  float top = (col == 1 ? archiveHrTop : archiveSpeedTop);

  // Header: Icon on left, max metric on right
  if (col == 1) {
    drawCustomIcon(display, x + 10, y + 8, 0xF800, CustomIcon::heartRateIcon);
    String metricStr = (top > 0) ? (String((int)top) + " BPM") : "-- BPM";
    int tw = textWidth(metricStr, 2);
    label(x + w - 10 - tw, y + 8, metricStr, 2, 0xFFFF);
  } else {
    drawCustomIcon(display, x + 10, y + 8, 0x475F, CustomIcon::speedometerIcon, 20, 20);
    String metricStr = (top > 0) ? (String(top, 1) + " KMPH") : "-- KMPH";
    int tw = textWidth(metricStr, 2);
    label(x + w - 10 - tw, y + 8, metricStr, 2, 0xFFFF);
  }

  if (!archiveCsvLoaded || top <= 0) {
    centeredLabel(x, y + h / 2 + 6, w, col == 1 ? "No heart rate data" : "No speed data", 1, uiMuted());
    return;
  }

  const uint16_t fillColor   = (col == 1 ? 0x58E4 : 0x1229); // HR burgundy #5C1D24, Speed deep teal #16464D
  const uint16_t lineColor   = (col == 1 ? 0x8926 : 0x1B2E);
  const uint16_t peakDotCol  = (col == 1 ? 0xF800 : 0x475F);'''

new_graph = '''static void drawActivityGraph(int x, int y, int w, int h, int col) {
  if (y + h <= 68 || y >= 290) return;
  display.fillRoundRect(x, y, w, h, 10, uiCard());
  if (!darkTheme) display.drawRoundRect(x, y, w, h, 10, 0xD69A);

  float *vals = (col == 1 ? archiveHrValues : archiveSpeedValues);
  float top = (col == 1 ? archiveHrTop : archiveSpeedTop);

  // Header: Icon on left (square 20x20), max metric on right (size 2), center aligned vertically with each other
  if (col == 1) {
    drawCustomIcon(display, x + 10, y + 8, 0xF800, CustomIcon::heartRateIcon, 20, 20);
    String metricStr = (top > 0) ? (String((int)top) + " BPM") : "-- BPM";
    int tw = textWidth(metricStr, 2);
    label(x + w - 10 - tw, y + 10, metricStr, 2, uiFg());
  } else {
    drawCustomIcon(display, x + 10, y + 8, 0x475F, CustomIcon::speedometerIcon, 20, 20);
    String metricStr = (top > 0) ? (String(top, 1) + " KMPH") : "-- KMPH";
    int tw = textWidth(metricStr, 2);
    label(x + w - 10 - tw, y + 10, metricStr, 2, uiFg());
  }

  if (!archiveCsvLoaded || top <= 0) {
    centeredLabel(x, y + h / 2 + 6, w, col == 1 ? "No heart rate data" : "No speed data", 1, uiMuted());
    return;
  }

  const uint16_t fillColor   = (col == 1 ? (darkTheme ? 0x58E4 : 0xFCCF) : (darkTheme ? 0x1229 : 0xCFBF)); // HR burgundy / rose, Speed deep teal / soft sea
  const uint16_t lineColor   = (col == 1 ? (darkTheme ? 0x8926 : 0xE8A6) : (darkTheme ? 0x1B2E : 0x2475));
  const uint16_t peakDotCol  = (col == 1 ? 0xF800 : 0x475F);'''

old_graph_end = '''    if (px >= x + 6 && px <= x + w - 6 && py >= clipY1 + 3 && py <= clipY2 - 3) {
      display.fillCircle(px, py, 3, peakDotCol);
    }
  }

  display.drawRoundRect(x, y, w, h, 10, darkTheme ? 0x2945 : 0xD69A);
}'''

new_graph_end = '''    if (px >= x + 6 && px <= x + w - 6 && py >= clipY1 + 3 && py <= clipY2 - 3) {
      display.fillCircle(px, py, 3, peakDotCol);
    }
  }

  if (!darkTheme) display.drawRoundRect(x, y, w, h, 10, 0xD69A);
}'''

old_strava = '''static void drawStravaSyncButton(int x, int y, int w, int h) {
  if (y + h <= 68 || y >= 290) return;
  const uint16_t stravaOrange = 0xFA80; // Vibrant Strava #FC5200
  display.fillRoundRect(x, y, w, h, 10, stravaOrange);
  // White Strava Logo
  drawCustomIcon(display, x + 24, y + (h - 24) / 2, 0xFFFF, CustomIcon::stravaIcon, 16, 24);
  // White text "Sync to Strava"
  label(x + 50, y + (h - 18) / 2, "Sync to Strava", 2, 0xFFFF);
}'''

new_strava = '''static void drawStravaSyncButton(int x, int y, int w, int h) {
  if (y + h <= 68 || y >= 290) return;
  const uint16_t stravaOrange = 0xFA80; // Vibrant Strava #FC5200
  display.fillRoundRect(x, y, w, h, 10, stravaOrange);
  // Center-aligned Strava Logo + "Sync to Strava" content
  const char* labelText = "Sync to Strava";
  int iconW = 18;
  int iconH = 26;
  int gap = 8;
  int tw = textWidth(labelText, 2);
  int totalW = iconW + gap + tw;
  int startX = x + (w - totalW) / 2;
  int iconY = y + (h - iconH) / 2;
  int textY = y + (h - 14) / 2;
  // White Strava Logo
  drawCustomIcon(display, startX, iconY, 0xFFFF, CustomIcon::stravaIcon, iconW, iconH);
  // White text "Sync to Strava"
  label(startX + iconW + gap, textY, labelText, 2, 0xFFFF);
}'''

ra_replacements = [
    (old_sq_map, new_sq_map),
    (old_map_icon, new_map_icon),
    (old_graph, new_graph),
    (old_graph_end, new_graph_end),
    (old_strava, new_strava),
    ('display.drawRoundRect(cardX, y, cardW, h, 8, darkTheme ? 0x2945 : 0xD69A);', 'if (!darkTheme) display.drawRoundRect(cardX, y, cardW, h, 8, 0xD69A);'),
]

for p in ra_targets:
    update_file(p, ra_replacements)

# 3. Update quick_settings.h
qs_targets = [
    'firmware/src/quick_settings.h',
    'schematikIO-Export/src/quick_settings.h'
]

old_loading_border = 'display.drawRoundRect(cardX, cardY, cardW, cardH, cardR, darkTheme ? 0x2945 : 0xD6BA);'
new_loading_border = 'if (!darkTheme) display.drawRoundRect(cardX, cardY, cardW, cardH, cardR, 0xD6BA);'

old_activity_detail = '''    // --- ROW 1: Square Map (Left) + Stacked Distance & Duration (Right) ---
    // 1A. Square Map Card (108x104)
    drawActivitySquareMap(8, topY, 108, 104);

    // 1B. Distance Card (108x48)
    if (topY + 48 >= 68 && topY < 290) {
      display.fillRoundRect(124, topY, 108, 48, 10, uiCard());
      display.drawRoundRect(124, topY, 108, 48, 10, darkTheme ? 0x2945 : 0xD69A);
      String distStr = (previewKm > 0.001f) ? (String(previewKm, 2) + "KM") : "--KM";
      centeredLabel(124, topY + 15, 108, distStr, 2, 0xFFFF);
    }

    // 1C. Duration Card (108x48)
    int durY = topY + 56;
    if (durY + 48 >= 68 && durY < 290) {
      display.fillRoundRect(124, durY, 108, 48, 10, uiCard());
      display.drawRoundRect(124, durY, 108, 48, 10, darkTheme ? 0x2945 : 0xD69A);
      String timeStr;
      if (sec >= 3600) timeStr = String(sec / 3600) + "hr " + String((sec % 3600) / 60) + "m";
      else if (sec > 0) timeStr = String(sec / 60) + "m " + String(sec % 60) + "s";
      else timeStr = "--";
      centeredLabel(124, durY + 15, 108, timeStr, 2, 0xFFFF);
    }

    // --- ROW 2: Speed (Left) & Heart Rate (Right) ---
    int row2Y = topY + 112;
    // 2A. Speed Card (108x68)
    if (row2Y + 68 >= 68 && row2Y < 290) {
      display.fillRoundRect(8, row2Y, 108, 68, 10, uiCard());
      display.drawRoundRect(8, row2Y, 108, 68, 10, darkTheme ? 0x2945 : 0xD69A);
      // Cyan speedometer icon (20x20)
      drawCustomIcon(display, 8 + (108 - 20) / 2, row2Y + 10, 0x475F, CustomIcon::speedometerIcon, 20, 20);
      float avgSpd = archiveSummary["avgSpeedKmh"].is<float>() ? archiveSummary["avgSpeedKmh"].as<float>() : ((sec > 0) ? (previewKm / (sec / 3600.0f)) : 0);
      String spdStr = (avgSpd > 0) ? (String(avgSpd, 1) + "KMPH") : "--KMPH";
      centeredLabel(8, row2Y + 38, 108, spdStr, 2, 0xFFFF);
    }

    // 2B. Heart Rate Card (108x68)
    if (row2Y + 68 >= 68 && row2Y < 290) {
      display.fillRoundRect(124, row2Y, 108, 68, 10, uiCard());
      display.drawRoundRect(124, row2Y, 108, 68, 10, darkTheme ? 0x2945 : 0xD69A);
      float avgHr = archiveSummary["avgHeartRate"].is<float>() ? archiveSummary["avgHeartRate"].as<float>() : 0;
      int hrVal = (int)round(avgHr);
      int zone = 3;
      if (hrVal > 0) {
        if (hrVal < 120) zone = 1;
        else if (hrVal < 140) zone = 2;
        else if (hrVal < 160) zone = 3;
        else if (hrVal < 180) zone = 4;
        else zone = 5;
      }
      // Red heart icon (16x16) + Zone number (size 2)
      int hrIconX = 124 + (108 - 32) / 2;
      drawCustomIcon(display, hrIconX, row2Y + 12, 0xF800, CustomIcon::heartRateIcon);
      label(hrIconX + 20, row2Y + 10, String(zone), 2, 0xFFFF);
      String hrStr = (hrVal > 0) ? (String(hrVal) + " BPM") : "-- BPM";
      centeredLabel(124, row2Y + 38, 108, hrStr, 2, 0xFFFF);
    }

    // --- ROW 3: Elevation Gain (Left) & Calories (Right) ---
    int row3Y = topY + 188;
    // 3A. Elevation Gain Card (108x68)
    if (row3Y + 68 >= 68 && row3Y < 290) {
      display.fillRoundRect(8, row3Y, 108, 68, 10, uiCard());
      display.drawRoundRect(8, row3Y, 108, 68, 10, darkTheme ? 0x2945 : 0xD69A);
      drawCustomIcon(display, 8 + (108 - 16) / 2, row3Y + 12, 0xFDC0, CustomIcon::elevationIcon);
      String elevStr = previewElevation ? (String((int)previewGain) + "M") : "--M";
      centeredLabel(8, row3Y + 38, 108, elevStr, 2, 0xFFFF);
    }

    // 3B. Calories Card (108x68)
    if (row3Y + 68 >= 68 && row3Y < 290) {
      display.fillRoundRect(124, row3Y, 108, 68, 10, uiCard());
      display.drawRoundRect(124, row3Y, 108, 68, 10, darkTheme ? 0x2945 : 0xD69A);
      drawCustomIcon(display, 124 + (108 - 16) / 2, row3Y + 12, 0xFA80, CustomIcon::caloriesIcon);
      float cal = archiveSummary["caloriesEstimate"].is<float>() ? archiveSummary["caloriesEstimate"].as<float>() : 0;
      String calStr = (cal > 0) ? (String((int)cal) + " KCAL") : "-- KCAL";
      centeredLabel(124, row3Y + 38, 108, calStr, 2, 0xFFFF);
    }

    // --- ROW 4: Heart Rate Graph Card (224x82) ---
    int hrY = topY + 264;
    drawActivityGraph(8, hrY, 224, 82, 1);

    // --- ROW 5: Speed Graph Card (224x82) ---
    int spdY = topY + 354;
    drawActivityGraph(8, spdY, 224, 82, 2);

    // --- ROW 6: Sync to Strava Button (224x48) ---
    int btnY = topY + 444;
    drawStravaSyncButton(8, btnY, 224, 48);

    // Fixed Top Header & Status Bar (repainted so scrolled cards never overlap)
    display.fillRect(0, 0, 240, 68, uiBg());
    statusBar(true, false);
    drawCustomIcon(display, 14, 36, 0xFFFF, isRun ? CustomIcon::runIcon : CustomIcon::bikeIcon, 24, 20);
    label(44, 34, titleStr, 2, 0xFFFF);
    label(44, 52, completedText, 1, uiMuted());'''

new_activity_detail = '''    // --- ROW 1: Square Map (Left) + Stacked Distance & Duration (Right) ---
    // 1A. Square Map Card (108x104)
    drawActivitySquareMap(8, topY, 108, 104);

    // 1B. Distance Card (108x48)
    if (topY + 48 >= 68 && topY < 290) {
      display.fillRoundRect(124, topY, 108, 48, 10, uiCard());
      if (!darkTheme) display.drawRoundRect(124, topY, 108, 48, 10, 0xD69A);
      String distStr = (previewKm > 0.001f) ? (String(previewKm, 2) + "KM") : "--KM";
      centeredLabel(124, topY + 16, 108, distStr, 2, uiFg());
    }

    // 1C. Duration Card (108x48)
    int durY = topY + 56;
    if (durY + 48 >= 68 && durY < 290) {
      display.fillRoundRect(124, durY, 108, 48, 10, uiCard());
      if (!darkTheme) display.drawRoundRect(124, durY, 108, 48, 10, 0xD69A);
      String timeStr;
      if (sec >= 3600) timeStr = String(sec / 3600) + "hr " + String((sec % 3600) / 60) + "m";
      else if (sec > 0) timeStr = String(sec / 60) + "m " + String(sec % 60) + "s";
      else timeStr = "--";
      centeredLabel(124, durY + 16, 108, timeStr, 2, uiFg());
    }

    // --- ROW 2: Speed (Left) & Heart Rate (Right) ---
    int row2Y = topY + 112;
    // 2A. Speed Card (108x68)
    if (row2Y + 68 >= 68 && row2Y < 290) {
      display.fillRoundRect(8, row2Y, 108, 68, 10, uiCard());
      if (!darkTheme) display.drawRoundRect(8, row2Y, 108, 68, 10, 0xD69A);
      // Cyan speedometer icon: Square 32x32 per user spec
      drawCustomIcon(display, 8 + (108 - 32) / 2, row2Y + 8, 0x475F, CustomIcon::speedometerIcon, 32, 32);
      float avgSpd = archiveSummary["avgSpeedKmh"].is<float>() ? archiveSummary["avgSpeedKmh"].as<float>() : ((sec > 0) ? (previewKm / (sec / 3600.0f)) : 0);
      String spdStr = (avgSpd > 0) ? (String(avgSpd, 1) + "KMPH") : "--KMPH";
      centeredLabel(8, row2Y + 44, 108, spdStr, 2, uiFg());
    }

    // 2B. Heart Rate Card (108x68)
    if (row2Y + 68 >= 68 && row2Y < 290) {
      display.fillRoundRect(124, row2Y, 108, 68, 10, uiCard());
      if (!darkTheme) display.drawRoundRect(124, row2Y, 108, 68, 10, 0xD69A);
      float avgHr = archiveSummary["avgHeartRate"].is<float>() ? archiveSummary["avgHeartRate"].as<float>() : 0;
      int hrVal = (int)round(avgHr);
      int zone = 3;
      if (hrVal > 0) {
        if (hrVal < 120) zone = 1;
        else if (hrVal < 140) zone = 2;
        else if (hrVal < 160) zone = 3;
        else if (hrVal < 180) zone = 4;
        else zone = 5;
      }
      // Red heart icon (square 20x20) + Zone number (size 2), center aligned with each other
      String zoneStr = String(zone);
      int zw = textWidth(zoneStr, 2);
      int totalTopW = 20 + 6 + zw;
      int hrStartX = 124 + (108 - totalTopW) / 2;
      drawCustomIcon(display, hrStartX, row2Y + 10, 0xF800, CustomIcon::heartRateIcon, 20, 20);
      label(hrStartX + 20 + 6, row2Y + 12, zoneStr, 2, uiFg());
      String hrStr = (hrVal > 0) ? (String(hrVal) + " BPM") : "-- BPM";
      centeredLabel(124, row2Y + 44, 108, hrStr, 2, uiFg());
    }

    // --- ROW 3: Elevation Gain (Left) & Calories (Right) ---
    int row3Y = topY + 188;
    // 3A. Elevation Gain Card (108x68)
    if (row3Y + 68 >= 68 && row3Y < 290) {
      display.fillRoundRect(8, row3Y, 108, 68, 10, uiCard());
      if (!darkTheme) display.drawRoundRect(8, row3Y, 108, 68, 10, 0xD69A);
      drawCustomIcon(display, 8 + (108 - 24) / 2, row3Y + 10, 0xFDC0, CustomIcon::elevationIcon, 24, 24);
      String elevStr = previewElevation ? (String((int)previewGain) + "M") : "--M";
      centeredLabel(8, row3Y + 44, 108, elevStr, 2, uiFg());
    }

    // 3B. Calories Card (108x68)
    if (row3Y + 68 >= 68 && row3Y < 290) {
      display.fillRoundRect(124, row3Y, 108, 68, 10, uiCard());
      if (!darkTheme) display.drawRoundRect(124, row3Y, 108, 68, 10, 0xD69A);
      drawCustomIcon(display, 124 + (108 - 24) / 2, row3Y + 10, 0xFA80, CustomIcon::caloriesIcon, 24, 24);
      float cal = archiveSummary["caloriesEstimate"].is<float>() ? archiveSummary["caloriesEstimate"].as<float>() : 0;
      String calStr = (cal > 0) ? (String((int)cal) + " KCAL") : "-- KCAL";
      centeredLabel(124, row3Y + 44, 108, calStr, 2, uiFg());
    }

    // --- ROW 4: Heart Rate Graph Card (224x82) ---
    int hrY = topY + 264;
    drawActivityGraph(8, hrY, 224, 82, 1);

    // --- ROW 5: Speed Graph Card (224x82) ---
    int spdY = topY + 354;
    drawActivityGraph(8, spdY, 224, 82, 2);

    // --- ROW 6: Sync to Strava Button (224x48) ---
    int btnY = topY + 444;
    drawStravaSyncButton(8, btnY, 224, 48);

    // Fixed Top Header & Status Bar (repainted so scrolled cards never overlap)
    display.fillRect(0, 0, 240, 68, uiBg());
    statusBar(true, false);
    // Square 32x32 icon, center aligned with the 2-line title & date text beside it
    drawCustomIcon(display, 14, 32, uiFg(), isRun ? CustomIcon::runIconLarge : CustomIcon::bikeIconLarge, 32, 32);
    label(52, 32, titleStr, 2, uiFg());
    label(52, 49, completedText, 0, uiMuted());'''

old_countdown = '''    int iconW = 28, iconH = runningMode ? 28 : 24, gap = 8;
    int textW = textWidth("GO", 3);
    int totalW = iconW + gap + textW;
    int startX = (DISP_W - totalW) / 2;
    int yBottom = 238;

    if (runningMode) drawCustomIcon(display, startX, yBottom - 2, 0xFFFF, CustomIcon::runIcon, 28, 28);
    else drawCustomIcon(display, startX, yBottom, 0xFFFF, CustomIcon::bikeIcon, 28, 24);
    label(startX + iconW + gap, yBottom + 1, "GO", 3, uiFg());'''

new_countdown = '''    int iconSize = 28, gap = 8;
    int textW = textWidth("GO", 3);
    int totalW = iconSize + gap + textW;
    int startX = (DISP_W - totalW) / 2;
    int yBottom = 238;

    drawCustomIcon(display, startX, yBottom - 2, 0xFFFF, runningMode ? CustomIcon::runIconLarge : CustomIcon::bikeIconLarge, iconSize, iconSize);
    label(startX + iconSize + gap, yBottom + 1, "GO", 3, uiFg());'''

old_ready = '''    int iconW = 28, iconH = runningMode ? 28 : 24, gap = 8;
    int textW = textWidth("Ready", 3);
    int totalW = iconW + gap + textW;
    int startX = (DISP_W - totalW) / 2;
    int yBottom = 238;

    if (runningMode) drawCustomIcon(display, startX, yBottom - 2, 0xFFFF, CustomIcon::runIcon, 28, 28);
    else drawCustomIcon(display, startX, yBottom, 0xFFFF, CustomIcon::bikeIcon, 28, 24);
    label(startX + iconW + gap, yBottom + 1, "Ready", 3, uiFg());'''

new_ready = '''    int iconSize = 28, gap = 8;
    int textW = textWidth("Ready", 3);
    int totalW = iconSize + gap + textW;
    int startX = (DISP_W - totalW) / 2;
    int yBottom = 238;

    drawCustomIcon(display, startX, yBottom - 2, 0xFFFF, runningMode ? CustomIcon::runIconLarge : CustomIcon::bikeIconLarge, iconSize, iconSize);
    label(startX + iconSize + gap, yBottom + 1, "Ready", 3, uiFg());'''

qs_replacements = [
    (old_loading_border, new_loading_border),
    (old_activity_detail, new_activity_detail),
    (old_countdown, new_countdown),
    (old_ready, new_ready),
]

for p in qs_targets:
    update_file(p, qs_replacements)

print("All updates applied cleanly!")
