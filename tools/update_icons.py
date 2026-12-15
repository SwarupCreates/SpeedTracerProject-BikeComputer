import os

# 1. Update quick_settings.h in both firmware and schematikIO-Export
files_qs = ['firmware/src/quick_settings.h', 'schematikIO-Export/src/quick_settings.h']
for filepath in files_qs:
    with open(filepath, 'r', encoding='utf-8') as f:
        lines = f.readlines()

    start_idx = -1
    end_idx = -1
    for i, line in enumerate(lines):
        if '// 2A. Speed Card' in line:
            start_idx = i
        if start_idx != -1 and '// --- ROW 4: Heart Rate Graph Card' in line:
            end_idx = i
            break

    assert start_idx != -1 and end_idx != -1, f"Indices not found in {filepath}: {start_idx}, {end_idx}"

    new_lines = [
        '    // 2A. Speed Card (108x68) - Exact uniform 24x24 icon size\n',
        '    if (row2Y + 68 >= 68 && row2Y < 290) {\n',
        '      display.fillRoundRect(8, row2Y, 108, 68, 10, uiCard());\n',
        '      if (!darkTheme) display.drawRoundRect(8, row2Y, 108, 68, 10, 0xD69A);\n',
        '      const uint16_t speedCol = darkTheme ? 0x475F : 0x03D4; // High-contrast deep cyan in light theme, neon cyan in dark theme\n',
        '      drawCustomIcon(display, 8 + (108 - 24) / 2, row2Y + 9, speedCol, CustomIcon::speedometerIcon, 24, 24);\n',
        '      float avgSpd = archiveSummary["avgSpeedKmh"].is<float>() ? archiveSummary["avgSpeedKmh"].as<float>() : ((sec > 0) ? (previewKm / (sec / 3600.0f)) : 0);\n',
        '      String spdStr = (avgSpd > 0) ? (String(avgSpd, 1) + "KMPH") : "--KMPH";\n',
        '      centeredLabel(8, row2Y + 44, 108, spdStr, 2, uiFg());\n',
        '    }\n',
        '\n',
        '    // 2B. Heart Rate Card (108x68) - Exact uniform 24x24 icon size\n',
        '    if (row2Y + 68 >= 68 && row2Y < 290) {\n',
        '      display.fillRoundRect(124, row2Y, 108, 68, 10, uiCard());\n',
        '      if (!darkTheme) display.drawRoundRect(124, row2Y, 108, 68, 10, 0xD69A);\n',
        '      float avgHr = archiveSummary["avgHeartRate"].is<float>() ? archiveSummary["avgHeartRate"].as<float>() : 0;\n',
        '      int hrVal = (int)round(avgHr);\n',
        '      int zone = 3;\n',
        '      if (hrVal > 0) {\n',
        '        if (hrVal < 120) zone = 1;\n',
        '        else if (hrVal < 140) zone = 2;\n',
        '        else if (hrVal < 160) zone = 3;\n',
        '        else if (hrVal < 180) zone = 4;\n',
        '        else zone = 5;\n',
        '      }\n',
        '      // Red heart icon (uniform 24x24) + Zone number (size 2), center aligned together\n',
        '      String zoneStr = String(zone);\n',
        '      int zw = textWidth(zoneStr, 2);\n',
        '      int totalTopW = 24 + 6 + zw;\n',
        '      int hrStartX = 124 + (108 - totalTopW) / 2;\n',
        '      drawCustomIcon(display, hrStartX, row2Y + 9, 0xF800, CustomIcon::heartRateIcon, 24, 24);\n',
        '      label(hrStartX + 24 + 6, row2Y + 12, zoneStr, 2, uiFg());\n',
        '      String hrStr = (hrVal > 0) ? (String(hrVal) + " BPM") : "-- BPM";\n',
        '      centeredLabel(124, row2Y + 44, 108, hrStr, 2, uiFg());\n',
        '    }\n',
        '\n',
        '    // --- ROW 3: Elevation Gain (Left) & Calories (Right) ---\n',
        '    int row3Y = topY + 188;\n',
        '    // 3A. Elevation Gain Card (108x68) - Exact uniform 24x24 icon size\n',
        '    if (row3Y + 68 >= 68 && row3Y < 290) {\n',
        '      display.fillRoundRect(8, row3Y, 108, 68, 10, uiCard());\n',
        '      if (!darkTheme) display.drawRoundRect(8, row3Y, 108, 68, 10, 0xD69A);\n',
        '      drawCustomIcon(display, 8 + (108 - 24) / 2, row3Y + 9, 0xFDC0, CustomIcon::elevationIcon, 24, 24);\n',
        '      String elevStr = previewElevation ? (String((int)previewGain) + "M") : "--M";\n',
        '      centeredLabel(8, row3Y + 44, 108, elevStr, 2, uiFg());\n',
        '    }\n',
        '\n',
        '    // 3B. Calories Card (108x68) - Exact uniform 24x24 icon size\n',
        '    if (row3Y + 68 >= 68 && row3Y < 290) {\n',
        '      display.fillRoundRect(124, row3Y, 108, 68, 10, uiCard());\n',
        '      if (!darkTheme) display.drawRoundRect(124, row3Y, 108, 68, 10, 0xD69A);\n',
        '      drawCustomIcon(display, 124 + (108 - 24) / 2, row3Y + 9, 0xFA80, CustomIcon::caloriesIcon, 24, 24);\n',
        '      float cal = archiveSummary["caloriesEstimate"].is<float>() ? archiveSummary["caloriesEstimate"].as<float>() : 0;\n',
        '      String calStr = (cal > 0) ? (String((int)cal) + " KCAL") : "-- KCAL";\n',
        '      centeredLabel(124, row3Y + 44, 108, calStr, 2, uiFg());\n',
        '    }\n',
        '\n',
    ]

    lines = lines[:start_idx] + new_lines + lines[end_idx:]
    with open(filepath, 'w', encoding='utf-8', newline='\r\n') as f:
        f.writelines(lines)
    print('Updated quick_settings.h in', filepath)

# 2. Update route_archive.h in both firmware and schematikIO-Export
files_ra = ['firmware/src/route_archive.h', 'schematikIO-Export/src/route_archive.h']
for filepath in files_ra:
    with open(filepath, 'r', encoding='utf-8') as f:
        lines = f.readlines()

    header_start = -1
    dot_idx = -1
    for i, line in enumerate(lines):
        if 'drawActivityGraph(' in line:
            # Look for Header: Icon on left
            for j in range(i, i + 30):
                if 'drawCustomIcon(display, x + 10, y + 8, 0xF800' in lines[j]:
                    header_start = j
                    break
        if 'const uint16_t peakDotCol' in line:
            dot_idx = i

    assert header_start != -1, f"header_start not found in {filepath}"
    assert dot_idx != -1, f"dot_idx not found in {filepath}"

    # Replace header block (typically 12 lines from header_start)
    new_header = [
        '    drawCustomIcon(display, x + 10, y + 8, 0xF800, CustomIcon::heartRateIcon, 24, 24);\n',
        '    String metricStr = (top > 0) ? (String((int)top) + " BPM") : "-- BPM";\n',
        '    int tw = textWidth(metricStr, 2);\n',
        '    label(x + w - 10 - tw, y + 11, metricStr, 2, uiFg());\n',
        '  } else {\n',
        '    const uint16_t speedCol = darkTheme ? 0x475F : 0x03D4; // High-contrast deep cyan in light theme, neon cyan in dark theme\n',
        '    drawCustomIcon(display, x + 10, y + 8, speedCol, CustomIcon::speedometerIcon, 24, 24);\n',
        '    String metricStr = (top > 0) ? (String(top, 1) + " KMPH") : "-- KMPH";\n',
        '    int tw = textWidth(metricStr, 2);\n',
        '    label(x + w - 10 - tw, y + 11, metricStr, 2, uiFg());\n',
        '  }\n',
    ]

    # Find the end of the header block (the closing brace of else)
    header_end = -1
    for j in range(header_start, header_start + 20):
        if lines[j].strip() == '}':
            header_end = j + 1
            break

    assert header_end != -1, f"header_end not found in {filepath}"

    lines = lines[:header_start] + new_header + lines[header_end:]

    # Recalculate dot_idx
    for i, line in enumerate(lines):
        if 'const uint16_t peakDotCol' in line:
            lines[i] = '  const uint16_t peakDotCol  = (col == 1 ? 0xF800 : (darkTheme ? 0x475F : 0x03D4));\n'
            break

    with open(filepath, 'w', encoding='utf-8', newline='\r\n') as f:
        f.writelines(lines)
    print('Updated route_archive.h in', filepath)

print('SUCCESSFUL APPLICATION!')
