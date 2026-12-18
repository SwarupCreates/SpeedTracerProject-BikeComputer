def update_qs(filepath):
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read().replace('\r\n', '\n')
    
    old_target = """      int zone = 3;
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
      centeredLabel(124, row2Y + 44, 108, hrStr, 2, uiFg());"""
    
    new_target = """      if (hrVal > 0) {
        int zone = 1;
        if (hrVal < 120) zone = 1;
        else if (hrVal < 140) zone = 2;
        else if (hrVal < 160) zone = 3;
        else if (hrVal < 180) zone = 4;
        else zone = 5;
        // Red heart icon (uniform 24x24) + Zone number (size 2), center aligned together
        String zoneStr = String(zone);
        int zw = textWidth(zoneStr, 2);
        int totalTopW = 24 + 6 + zw;
        int hrStartX = 124 + (108 - totalTopW) / 2;
        drawCustomIcon(display, hrStartX, row2Y + 9, 0xF800, CustomIcon::heartRateIcon, 24, 24);
        label(hrStartX + 24 + 6, row2Y + 12, zoneStr, 2, uiFg());
        centeredLabel(124, row2Y + 44, 108, String(hrVal) + " BPM", 2, uiFg());
      } else {
        // Neutral fallback when no heart rate reading exists (stop showing zone 3)
        drawCustomIcon(display, 124 + (108 - 24) / 2, row2Y + 9, uiMuted(), CustomIcon::heartRateIcon, 24, 24);
        centeredLabel(124, row2Y + 44, 108, "-- BPM", 2, uiMuted());
      }"""

    if old_target in content:
        content = content.replace(old_target, new_target)
        with open(filepath, 'w', encoding='utf-8', newline='\r\n') as out:
            out.write(content)
        print(f'Successfully updated {filepath}')
    else:
        print(f'Failed to find old_target in {filepath}')

update_qs('firmware/src/quick_settings.h')
update_qs('schematikIO-Export/src/quick_settings.h')
