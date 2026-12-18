import sys

with open('firmware/src/quick_settings.h', 'r', encoding='utf-8', newline='') as f:
    text = f.read()

# 1. Update Compass App dial position to cx=120, cy=135, r=78
target_compass = 'const int cx = 120, cy = 145, r = 78;'
assert target_compass in text, 'target_compass not found'
replacement_compass = 'const int cx = 120, cy = 135, r = 78;'
text = text.replace(target_compass, replacement_compass, 1)

# 2. Update GPS Radar dial to cx=120, cy=135 - gpsScroll, r=78
target_gps_radar = '''  const int cx = 120;
  const int cy = 120 - gpsScroll;
  const uint32_t t = millis();

  // Theme-aware color palette
  uint16_t outerFill, middleFill, radarLineColor, centerDiscColor;
  if (darkTheme) {
    outerFill = 0x0040;        // subtle deep dark green (0, 8, 0)
    middleFill = 0x00A0;       // slightly lighter dark green (0, 20, 0)
    radarLineColor = 0x3620;   // vibrant neon green outline and sweep line (#34C200)
    centerDiscColor = 0x3620;  // solid neon green center disc
  } else {
    outerFill = 0xEFBD;        // soft pastel mint tint (238, 246, 238)
    middleFill = 0xD79A;       // deeper pastel mint (213, 242, 213)
    radarLineColor = 0x24C0;   // rich crisp green outline and sweep line (32, 153, 0)
    centerDiscColor = 0x24C0;  // rich green center disc
  }

  // Outer ring (R=88): fill + boundary outline
  display.fillCircle(cx, cy, 88, outerFill);
  display.drawCircle(cx, cy, 88, radarLineColor);

  // Middle ring (R=56): fill (no inner outline, matches Figma)
  display.fillCircle(cx, cy, 56, middleFill);

  // Single Rotating Radar Sweep Line (radius 26 to 88)
  int deg = (t / 8) % 360;
  float rad = radians((float)deg);
  int x1 = cx + (int)(26.0f * cosf(rad));
  int y1 = cy + (int)(26.0f * sinf(rad));
  int x2 = cx + (int)(88.0f * cosf(rad));
  int y2 = cy + (int)(88.0f * sinf(rad));
  display.drawLine(x1, y1, x2, y2, radarLineColor);'''

target_gps_radar_clean = target_gps_radar.replace('\r\n', '\n')
if '\r\n' in text:
    target_gps_radar_clean = target_gps_radar_clean.replace('\n', '\r\n')

new_gps_radar = '''  const int cx = 120;
  const int cy = 135 - gpsScroll;
  const uint32_t t = millis();

  // Theme-aware color palette
  uint16_t outerFill, middleFill, radarLineColor, centerDiscColor;
  if (darkTheme) {
    outerFill = 0x0040;        // subtle deep dark green (0, 8, 0)
    middleFill = 0x00A0;       // slightly lighter dark green (0, 20, 0)
    radarLineColor = 0x3620;   // vibrant neon green outline and sweep line (#34C200)
    centerDiscColor = 0x3620;  // solid neon green center disc
  } else {
    outerFill = 0xEFBD;        // soft pastel mint tint (238, 246, 238)
    middleFill = 0xD79A;       // deeper pastel mint (213, 242, 213)
    radarLineColor = 0x24C0;   // rich crisp green outline and sweep line (32, 153, 0)
    centerDiscColor = 0x24C0;  // rich green center disc
  }

  // Outer ring (R=78): unified size & position with Compass and Countdown dials
  display.fillCircle(cx, cy, 78, outerFill);
  display.drawCircle(cx, cy, 78, radarLineColor);

  // Middle ring (R=50): fill (no inner outline, matches Figma)
  display.fillCircle(cx, cy, 50, middleFill);

  // Single Rotating Radar Sweep Line (radius 22 to 78)
  int deg = (t / 8) % 360;
  float rad = radians((float)deg);
  int x1 = cx + (int)(22.0f * cosf(rad));
  int y1 = cy + (int)(22.0f * sinf(rad));
  int x2 = cx + (int)(78.0f * cosf(rad));
  int y2 = cy + (int)(78.0f * sinf(rad));
  display.drawLine(x1, y1, x2, y2, radarLineColor);'''
if '\r\n' in text:
    new_gps_radar = new_gps_radar.replace('\n', '\r\n')

assert target_gps_radar_clean in text, 'target_gps_radar not found'
text = text.replace(target_gps_radar_clean, new_gps_radar, 1)

# Update center disc of radar
target_radar_disc = '''  // Center Disc: solid vibrant green disc (R=26)
  display.fillCircle(cx, cy, 26, centerDiscColor);
  // Center White Satellite Icon (native 32x32 high resolution)
  drawCustomIcon(display, cx - 16, cy - 16, 0xFFFF, CustomIcon::satelliteIconLarge);'''

target_radar_disc_clean = target_radar_disc.replace('\r\n', '\n')
if '\r\n' in text:
    target_radar_disc_clean = target_radar_disc_clean.replace('\n', '\r\n')

new_radar_disc = '''  // Center Disc: solid vibrant green disc (R=22)
  display.fillCircle(cx, cy, 22, centerDiscColor);
  // Center White Satellite Icon
  drawCustomIcon(display, cx - 14, cy - 14, 0xFFFF, CustomIcon::satelliteIconLarge, 28, 28);'''
if '\r\n' in text:
    new_radar_disc = new_radar_disc.replace('\n', '\r\n')

assert target_radar_disc_clean in text, 'target_radar_disc not found'
text = text.replace(target_radar_disc_clean, new_radar_disc, 1)

# 3. Add drawCenteredBigNumber, drawColoredArc, and drawCountdownScreen before drawLifecycleScreen
countdown_screen_code = '''static void drawCenteredBigNumber(int cx, int cy, int value, uint16_t fg = 0xFFFF) {
  String s = String(value);
  int totalAdvance = 0;
  for (unsigned int k = 0; k < s.length(); k++) {
    char ch = s[k];
    if (ch >= '0' && ch <= '9') {
      totalAdvance += smoothDigitGlyphs48[ch - '0'].advance;
    }
  }
  int totalW = (totalAdvance + 8) / 16;
  int startX = cx - totalW / 2;
  int pen = startX * 16;
  int startY = cy - 17; // vertical center around cy for 34px glyph height
  for (unsigned int k = 0; k < s.length(); k++) {
    char ch = s[k];
    if (ch < '0' || ch > '9') continue;
    const auto& g = smoothDigitGlyphs48[ch - '0'];
    int gx = (pen + 8) / 16 + g.x;
    int gy = startY + g.y;
    for (int row = 0; row < g.h; row++) {
      for (int col = 0; col < g.w; col++) {
        int i = row * g.w + col;
        uint8_t bits = pgm_read_byte(&smoothDigitBits48[g.offset + i / 2]);
        int a = (bits >> ((i & 1) ? 0 : 4)) & 15;
        if (a) {
          uint16_t bg = display.backgroundPixel(gx + col, gy + row);
          display.drawPixel(gx + col, gy + row, blendText(fg, bg, a));
        }
      }
    }
    pen += g.advance;
  }
}

static void drawColoredArc(int cx, int cy, int r, float startDeg, float spanDeg, int thickness, uint16_t color) {
  if (spanDeg <= 0) return;
  if (spanDeg > 360.0f) spanDeg = 360.0f;
  float step = 0.5f;
  int steps = (int)(spanDeg / step);
  for (int i = 0; i <= steps; i++) {
    float deg = startDeg + (float)i * step;
    float rad = radians(deg);
    float c = cosf(rad);
    float s = sinf(rad);
    for (int t = 0; t < thickness; t++) {
      int px = cx + (int)lroundf((r - t) * c);
      int py = cy + (int)lroundf((r - t) * s);
      if (px >= 0 && px < DISP_W && py >= 0 && py < DISP_H) {
        display.drawPixel(px, py, color);
      }
    }
  }
}

static void drawCountdownScreen() {
  statusBar(true, false);

  const int cx = 120, cy = 135, r = 78, thicc = 5;
  const uint16_t orangeCol = 0xFA40; // Vibrant Strava Orange (#FC5200)
  const uint16_t trackBg   = darkTheme ? 0x2104 : 0xCE79; // Dark/muted base ring

  // 1. Base Ring (Full circle, thickness 5px)
  for (int t = 0; t < thicc; t++) {
    display.drawCircle(cx, cy, r - t, trackBg);
  }

  if (countdownGoStart) {
    // "GO" PHASE: Full circle in orange, big GO text!
    for (int t = 0; t < thicc; t++) {
      display.drawCircle(cx, cy, r - t, orangeCol);
    }
    centeredLabel(0, cy - 14, DISP_W, "GO!", 3, uiFg());

    int iconW = 28, iconH = runningMode ? 28 : 24, gap = 8;
    int textW = textWidth("Go!", 3);
    int totalW = iconW + gap + textW;
    int startX = (DISP_W - totalW) / 2;
    int yBottom = 238;

    if (runningMode) drawCustomIcon(display, startX, yBottom - 2, 0xFFFF, CustomIcon::runIcon, 28, 28);
    else drawCustomIcon(display, startX, yBottom, 0xFFFF, CustomIcon::bikeIcon, 28, 24);
    label(startX + iconW + gap, yBottom + 1, "Go!", 3, uiFg());

  } else {
    // COUNTDOWN PHASE
    uint32_t totalMs = (uint32_t)cfg.countdownSec * 1000UL;
    uint32_t elapsedMs = millis() - countdownStart;
    if (elapsedMs > totalMs) elapsedMs = totalMs;

    int remainingSec = (int)ceil((float)(totalMs - elapsedMs) / 1000.0f);
    if (remainingSec < 1) remainingSec = 1;

    float frac = (float)elapsedMs / (float)totalMs;
    float spanDeg = frac * 360.0f;

    // Active animated orange progress arc starting at 12 o'clock (-90 deg)
    drawColoredArc(cx, cy, r, -90.0f, spanDeg, thicc, orangeCol);

    // Big central number (Montserrat 48px anti-aliased digits)
    drawCenteredBigNumber(cx, cy, remainingSec, uiFg());

    // Below dial (Frame 18): White activity icon + "Ready" text
    int iconW = 28, iconH = runningMode ? 28 : 24, gap = 8;
    int textW = textWidth("Ready", 3);
    int totalW = iconW + gap + textW;
    int startX = (DISP_W - totalW) / 2;
    int yBottom = 238;

    if (runningMode) drawCustomIcon(display, startX, yBottom - 2, 0xFFFF, CustomIcon::runIcon, 28, 28);
    else drawCustomIcon(display, startX, yBottom, 0xFFFF, CustomIcon::bikeIcon, 28, 24);
    label(startX + iconW + gap, yBottom + 1, "Ready", 3, uiFg());
  }

  drawGlobalNav();
}

'''

target_lifecycle = 'static bool drawLifecycleScreen() {'
assert target_lifecycle in text, 'target_lifecycle not found'
if '\r\n' in text:
    countdown_screen_code = countdown_screen_code.replace('\n', '\r\n')
text = text.replace(target_lifecycle, countdown_screen_code + target_lifecycle, 1)

# 4. Update drawLifecycleScreen state & branch
target_state_count = 'else if(countdownStart) state="count"+String(3-min(2UL,(millis()-countdownStart)/1000));'
assert target_state_count in text, 'target_state_count not found'
replacement_state_count = 'else if(countdownGoStart) state="countGo:"+String((millis()-countdownGoStart)/40);\n  else if(countdownStart) state="count:"+String((millis()-countdownStart)/40);'
if '\r\n' in text:
    replacement_state_count = replacement_state_count.replace('\n', '\r\n')
text = text.replace(target_state_count, replacement_state_count, 1)

# Update quickOpen check to include countdownGoStart
target_qo = '!countdownStart)'
replacement_qo = '!countdownStart && !countdownGoStart)'
text = text.replace(target_qo, replacement_qo, 1)

# Update branch in drawLifecycleScreen:
target_draw_count = '''  } else if(countdownStart) {
    int n=3-min(2UL,(millis()-countdownStart)/1000);
    label(96,124,String(n),8,0xFFFF);
    label(54,240,"Tap to cancel",1,0x8410);
  }'''

target_draw_count_clean = target_draw_count.replace('\r\n', '\n')
if '\r\n' in text:
    target_draw_count_clean = target_draw_count_clean.replace('\n', '\r\n')

new_draw_count = '''  } else if(countdownStart || countdownGoStart) {
    drawCountdownScreen();
  }'''
if '\r\n' in text:
    new_draw_count = new_draw_count.replace('\n', '\r\n')

assert target_draw_count_clean in text, 'target_draw_count not found'
text = text.replace(target_draw_count_clean, new_draw_count, 1)

# Update touch cancellation
target_touch_count = 'if(countdownStart){countdownStart=0;uiRevision++;return;}'
assert target_touch_count in text, 'target_touch_count not found'
replacement_touch_count = 'if(gpsWaiting && !gpsRadarInspector){gpsWaiting=false;uiRevision++;return;}\n  if(countdownStart || countdownGoStart){countdownStart=0;countdownGoStart=0;uiRevision++;return;}'
if '\r\n' in text:
    replacement_touch_count = replacement_touch_count.replace('\n', '\r\n')
text = text.replace(target_touch_count, replacement_touch_count, 1)

with open('firmware/src/quick_settings.h', 'w', encoding='utf-8', newline='') as f:
    f.write(text)

print('Applied all countdown and dial alignment updates to quick_settings.h!')
