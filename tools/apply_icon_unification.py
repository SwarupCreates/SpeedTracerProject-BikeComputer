import os

# 1. Update quick_settings.h in both directories
for path in ['firmware/src/quick_settings.h', 'schematikIO-Export/src/quick_settings.h']:
    with open(path, 'r', encoding='utf-8') as f:
        content = f.read()

    # Target block for Row 2 & Row 3 metric cards
    old_block = """    // 2A. Average Speed Card (108x68)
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
    }"""

    new_block = """    // 2A. Average Speed Card (108x68) - Exact uniform 24x24 icon size
    if (row2Y + 68 >= 68 && row2Y < 290) {
      display.fillRoundRect(8, row2Y, 108, 68, 10, uiCard());
      if (!darkTheme) display.drawRoundRect(8, row2Y, 108, 68, 10, 0xD69A);
      const uint16_t speedCol = darkTheme ? 0x475F : 0x03D4; // Vibrant cyan in dark theme, high-contrast deep cyan in light theme
      drawCustomIcon(display, 8 + (108 - 24) / 2, row2Y + 9, speedCol, CustomIcon::speedometerIcon, 24, 24);
      float avgSpd = archiveSummary["avgSpeedKmh"].is<float>() ? archiveSummary["avgSpeedKmh"].as<float>() : ((sec > 0) ? (previewKm / (sec / 3600.0f)) : 0);
      String spdStr = (avgSpd > 0) ? (String(avgSpd, 1) + "KMPH") : "--KMPH";
      centeredLabel(8, row2Y + 44, 108, spdStr, 2, uiFg());
    }

    // 2B. Heart Rate Card (108x68) - Exact uniform 24x24 icon size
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
      // Red heart icon (uniform 24x24) + Zone number (size 2), center aligned together
      String zoneStr = String(zone);
      int zw = textWidth(zoneStr, 2);
      int totalTopW = 24 + 6 + zw;
      int hrStartX = 124 + (108 - totalTopW) / 2;
      drawCustomIcon(display, hrStartX, row2Y + 9, 0xF800, CustomIcon::heartRateIcon, 24, 24);
      label(hrStartX + 24 + 6, row2Y + 12, zoneStr, 2, uiFg());
      String hrStr = (hrVal > 0) ? (String(hrVal) + " BPM") : "-- BPM";
      centeredLabel(124, row2Y + 44, 108, hrStr, 2, uiFg());
    }

    // --- ROW 3: Elevation Gain (Left) & Calories (Right) ---
    int row3Y = topY + 188;
    // 3A. Elevation Gain Card (108x68) - Exact uniform 24x24 icon size
    if (row3Y + 68 >= 68 && row3Y < 290) {
      display.fillRoundRect(8, row3Y, 108, 68, 10, uiCard());
      if (!darkTheme) display.drawRoundRect(8, row3Y, 108, 68, 10, 0xD69A);
      drawCustomIcon(display, 8 + (108 - 24) / 2, row3Y + 9, 0xFDC0, CustomIcon::elevationIcon, 24, 24);
      String elevStr = previewElevation ? (String((int)previewGain) + "M") : "--M";
      centeredLabel(8, row3Y + 44, 108, elevStr, 2, uiFg());
    }

    // 3B. Calories Card (108x68) - Exact uniform 24x24 icon size
    if (row3Y + 68 >= 68 && row3Y < 290) {
      display.fillRoundRect(124, row3Y, 108, 68, 10, uiCard());
      if (!darkTheme) display.drawRoundRect(124, row3Y, 108, 68, 10, 0xD69A);
      drawCustomIcon(display, 124 + (108 - 24) / 2, row3Y + 9, 0xFA80, CustomIcon::caloriesIcon, 24, 24);
      float cal = archiveSummary["caloriesEstimate"].is<float>() ? archiveSummary["caloriesEstimate"].as<float>() : 0;
      String calStr = (cal > 0) ? (String((int)cal) + " KCAL") : "-- KCAL";
      centeredLabel(124, row3Y + 44, 108, calStr, 2, uiFg());
    }"""

    assert old_block in content, f'old_block not found in {path}'
    content = content.replace(old_block, new_block)

    with open(path, 'w', encoding='utf-8') as f:
        f.write(content)
    print('Updated', path)

# 2. Update route_archive.h in both directories
for path in ['firmware/src/route_archive.h', 'schematikIO-Export/src/route_archive.h']:
    with open(path, 'r', encoding='utf-8') as f:
        content = f.read()

    # In drawActivityGraph:
    graph_old = """  // Header: Icon on left (square 20x20), max metric on right (size 2), center aligned vertically with each other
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
  const uint16_t peakDotCol  = (col == 1 ? 0xF800 : 0x475F);"""

    graph_new = """  // Header: Icon on left (uniform 24x24), max metric on right (size 2), center aligned vertically with each other
  if (col == 1) {
    drawCustomIcon(display, x + 10, y + 8, 0xF800, CustomIcon::heartRateIcon, 24, 24);
    String metricStr = (top > 0) ? (String((int)top) + " BPM") : "-- BPM";
    int tw = textWidth(metricStr, 2);
    label(x + w - 10 - tw, y + 11, metricStr, 2, uiFg());
  } else {
    const uint16_t speedCol = darkTheme ? 0x475F : 0x03D4; // High-contrast deep cyan in light theme, neon cyan in dark theme
    drawCustomIcon(display, x + 10, y + 8, speedCol, CustomIcon::speedometerIcon, 24, 24);
    String metricStr = (top > 0) ? (String(top, 1) + " KMPH") : "-- KMPH";
    int tw = textWidth(metricStr, 2);
    label(x + w - 10 - tw, y + 11, metricStr, 2, uiFg());
  }

  if (!archiveCsvLoaded || top <= 0) {
    centeredLabel(x, y + h / 2 + 6, w, col == 1 ? "No heart rate data" : "No speed data", 1, uiMuted());
    return;
  }

  const uint16_t fillColor   = (col == 1 ? (darkTheme ? 0x58E4 : 0xFCCF) : (darkTheme ? 0x1229 : 0xCFBF)); // HR burgundy / rose, Speed deep teal / soft sea
  const uint16_t lineColor   = (col == 1 ? (darkTheme ? 0x8926 : 0xE8A6) : (darkTheme ? 0x1B2E : 0x2475));
  const uint16_t peakDotCol  = (col == 1 ? 0xF800 : (darkTheme ? 0x475F : 0x03D4));"""

    assert graph_old in content, f'graph_old not found in {path}'
    content = content.replace(graph_old, graph_new)

    with open(path, 'w', encoding='utf-8') as f:
        f.write(content)
    print('Updated', path)

print('All icon sizes and speed colors updated successfully!')
