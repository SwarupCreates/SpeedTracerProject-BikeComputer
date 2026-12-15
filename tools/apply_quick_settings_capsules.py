import re

def update_quick_settings(filepath):
    with open(filepath, 'r', encoding='utf-8') as f:
        c = f.read()

    # 1. Update setBrightnessFromTouch
    old_bright = """static void setBrightnessFromTouch(int x){
  brightnessPercent=constrain(5+(x-46)*95/160,5,100);
  // GPIO5 is the board's active-high backlight; PWM keeps power controls untouched.
  analogWrite(5,(brightnessPercent*255+50)/100);
}"""

    new_bright = """static void setBrightnessFromTouch(int x){
  brightnessPercent=constrain(5+(x-56)*95/146,5,100);
  // GPIO5 is the board's active-high backlight; PWM keeps power controls untouched.
  analogWrite(5,(brightnessPercent*255+50)/100);
}"""

    if old_bright in c:
        c = c.replace(old_bright, new_bright)
    else:
        # Check CRLF
        old_bright_crlf = old_bright.replace('\n', '\r\n')
        new_bright_crlf = new_bright.replace('\n', '\r\n')
        if old_bright_crlf in c:
            c = c.replace(old_bright_crlf, new_bright_crlf)
        else:
            print("Warning: old_bright not found in", filepath)

    # 2. Update touch handling in quickTap
    old_tap = """  y+=quickScroll;
  if(y>=107 && y<155 && x>=20 && x<234){setBrightnessFromTouch(x);return;}
  if (x>=6 && x<234 && y>=32 && y<101) {
    if (x >= 174) {
      if(!rideStarted) requestRideStart();
      else toggleRide();
      uiRevision++;
      return;
    }
    if (rideStarted) {
      quickOpen = false;
      quickDetail = 0;
      welcomeOpen = false;
      currentScreen = (nav.hasDestination && routeLen > 1) ? SCR_MAP : SCR_DASH;
      uiRevision++;
      return;
    } else {
      quickDetail = 7;
      uiRevision++;
      return;
    }
  }
  // Hit-test the actual card rectangles; gutters do not activate neighbours.
  int col = x>=123 && x<234 ? 1 : (x>=6 && x<117 ? 0 : -1);
  int row = y>=161 && y<223 ? 0 : (y>=229 && y<291 ? 1 :
            (y>=297 && y<359 ? 2 : (y>=365 && y<427 ? 3 : -1)));"""

    new_tap = """  y+=quickScroll;
  if(y>=106 && y<160 && x>=8 && x<232){setBrightnessFromTouch(x);return;}
  if (x>=8 && x<232 && y>=30 && y<98) {
    if (x >= 174) {
      if(!rideStarted) requestRideStart();
      else toggleRide();
      uiRevision++;
      return;
    }
    if (rideStarted) {
      quickOpen = false;
      quickDetail = 0;
      welcomeOpen = false;
      currentScreen = (nav.hasDestination && routeLen > 1) ? SCR_MAP : SCR_DASH;
      uiRevision++;
      return;
    } else {
      quickDetail = 7;
      uiRevision++;
      return;
    }
  }
  // Hit-test the capsule pill rectangles; gutters do not activate neighbours.
  int col = (x>=124 && x<232) ? 1 : ((x>=8 && x<116) ? 0 : -1);
  int row = (y>=168 && y<222) ? 0 :
            ((y>=232 && y<286) ? 1 :
            ((y>=296 && y<350) ? 2 :
            ((y>=360 && y<414) ? 3 : -1)));"""

    if old_tap in c:
        c = c.replace(old_tap, new_tap)
    else:
        old_tap_crlf = old_tap.replace('\n', '\r\n')
        new_tap_crlf = new_tap.replace('\n', '\r\n')
        if old_tap_crlf in c:
            c = c.replace(old_tap_crlf, new_tap_crlf)
        else:
            print("Warning: old_tap not found in", filepath)

    # 3. Update slider gesture check
    old_gesture = "sliderGesture=y+quickScroll>=107 && y+quickScroll<155 && x>=36 && x<225;"
    new_gesture = "sliderGesture=y+quickScroll>=106 && y+quickScroll<160 && x>=36 && x<225;"
    c = c.replace(old_gesture, new_gesture)

    # 4. Update drawQuickSettings() implementation
    old_draw_qs = """  const int offset=quickScroll;
  // Activity mode follows the shared home-page selection.
  card(6, 32-offset, 228, 69, 0xF800); // Vibrant Coral Red
  drawCustomIcon(display, 16, 40-offset, 0xFFFF, runningMode ? CustomIcon::runIcon : CustomIcon::bikeIcon, 20, 20);
  label(42, 46-offset, runningMode ? "OUTDOOR RUNNING" : "OUTDOOR CYCLING", 1, 0xFFFF);
  label(16, 68-offset, durationText(), 3, 0xFFFF);

  // Big White Pause/Play Button on right of banner (shifted inward towards left)
  display.fillCircle(196, 66-offset, 18, 0xFFFF);
  if (rideStarted && !ridePaused) {
    display.fillRect(191, 58-offset, 4, 16, 0xF800);
    display.fillRect(198, 58-offset, 4, 16, 0xF800);
  } else {
    display.fillTriangle(192, 58-offset, 192, 74-offset, 205, 66-offset, 0xF800);
  }

  // Brightness slider: shifted towards brightness icon to left, larger right gutter for visual centering
  card(6, 107-offset, 228, 48, uiCard());
  drawCustomIcon(display, 18, 122-offset, uiFg(), CustomIcon::brightnessIcon, 18, 18);
  display.fillRoundRect(46, 128-offset, 160, 6, 3, uiMuted());
  int thumb = 46 + (brightnessPercent - 5) * 160 / 95;
  display.fillRoundRect(46, 128-offset, max(4, thumb - 46), 6, 3, TEAL);
  display.fillCircle(thumb, 131-offset, 7, uiFg());

  // 2x4 Grid of Tiles with consistent 6px horizontal & vertical gutters
  // Tile 0: Wi-Fi
  {
    int x = 6, y = 161-offset;
    card(x, y, 111, 62, uiCard());
    drawCustomIcon(display, x + 45, y + 14, uiFg(), CustomIcon::hotSpotIcon, 20, 20);
    bool wifiOn = (WiFi.getMode() != WIFI_OFF);
    centeredLabel(x, y + 42, 111, wifiOn ? "HOTSPOT ACTIVE" : "NOT CONNECTED", 1, wifiOn ? 0x2564 : 0xFA08);
  }

  // Tile 1: Bluetooth
  {
    int x = 123, y = 161-offset;
    int bCount = bleCount() + (blePhoneConnected() ? 1 : 0);
    bool active = (bCount > 0);
    card(x, y, 111, 62, active ? (darkTheme ? 0x0940 : 0xD753) : uiCard());
    uint16_t fg = active ? (darkTheme ? 0x7FE0 : 0x2400) : uiFg();
    drawBluetoothStateIcon(display, x + 36, y + 14, fg, active, 20, 20);
    label(x + 62, y + 16, String(bCount), 2, fg);
    centeredLabel(x, y + 42, 111, String(bCount) + " CONNECTED", 1, fg);
  }

  // Tile 2: GPS
  {
    int x = 6, y = 229-offset;
    bool locked = ride.gpsFixed;
    card(x, y, 111, 62, locked ? (darkTheme ? 0x0940 : 0xD753) : uiCard());
    uint16_t fg = locked ? (darkTheme ? 0x7FE0 : 0x2400) : uiFg();
    drawSatelliteIcon(display, x + 36, y + 14, fg, 20, 20);
    label(x + 62, y + 16, String(startSatellites()), 2, fg);
    centeredLabel(x, y + 42, 111, locked ? "SAT LOCKED" : "SEARCHING", 1, fg);
  }

  // Tile 3: Theme Toggle
  {
    int x = 123, y = 229-offset;
    card(x, y, 111, 62, uiCard());
    drawCustomIcon(display, x + 45, y + 14, uiFg(), CustomIcon::themeSwitcherIcon, 20, 20);
    centeredLabel(x, y + 42, 111, darkTheme ? "DARK MODE" : "LIGHT MODE", 1, uiFg());
  }

  // Tile 4: System Diagnostics
  {
    int x = 6, y = 297-offset;
    card(x, y, 111, 62, uiCard());
    drawCustomIcon(display, x + 45, y + 14, uiFg(), CustomIcon::systemIcon, 20, 20);
    centeredLabel(x, y + 42, 111, "SYSTEM", 1, uiFg());
  }

  // Tile 5: Configuration
  {
    int x = 123, y = 297-offset;
    card(x, y, 111, 62, uiCard());
    drawCustomIcon(display, x + 45, y + 14, uiFg(), CustomIcon::configureIcon, 20, 20);
    centeredLabel(x, y + 42, 111, "CONFIGURE", 1, uiFg());
  }

  // Tile 6: Lock Screen
  {
    int x = 6, y = 365-offset;
    card(x, y, 111, 62, uiCard());
    drawCustomIcon(display, x + 45, y + 14, uiFg(), CustomIcon::lockIcon, 20, 20);
    centeredLabel(x, y + 42, 111, "LOCK SCREEN", 1, uiFg());
  }

  // Tile 7: Power Off
  {
    int x = 123, y = 365-offset;
    card(x, y, 111, 62, uiCard());
    drawCustomIcon(display, x + 45, y + 14, 0xF800, CustomIcon::powerIcon, 20, 20);
    centeredLabel(x, y + 42, 111, "POWER OFF", 1, 0xF800);
  }"""

    new_draw_qs = """  const int offset=quickScroll;
  uint16_t cardBg = darkTheme ? 0x18C3 : 0xEF5D;

  // 1. Live Activity Banner Tile (Top, rounded card)
  display.fillRoundRect(8, 30-offset, 224, 68, 20, 0xF800); // Vibrant Coral Red
  drawCustomIcon(display, 18, 38-offset, 0xFFFF, runningMode ? CustomIcon::runIconLarge : CustomIcon::bikeIconLarge, 24, 24);
  label(48, 44-offset, runningMode ? "OUTDOOR RUNNING" : "OUTDOOR CYCLING", 1, 0xFFFF);
  label(18, 68-offset, durationText(), 3, 0xFFFF);

  // Play/Pause circular white button on right of banner
  display.fillCircle(196, 64-offset, 18, 0xFFFF);
  if (rideStarted && !ridePaused) {
    display.fillRect(191, 56-offset, 4, 16, 0xF800);
    display.fillRect(198, 56-offset, 4, 16, 0xF800);
  } else {
    display.fillTriangle(192, 56-offset, 192, 72-offset, 205, 64-offset, 0xF800);
  }

  // 2. Brightness Slider Capsule (224x54, R=27, matching homepage/activity pills)
  int brightY = 106 - offset;
  display.fillRoundRect(8, brightY, 224, 54, 27, cardBg);
  if (!darkTheme) display.drawRoundRect(8, brightY, 224, 54, 27, 0xD69A);
  drawCustomIcon(display, 22, brightY + 15, uiFg(), CustomIcon::brightnessIcon, 24, 24);
  display.fillRoundRect(56, brightY + 24, 146, 6, 3, darkTheme ? 0x31A6 : 0xD69A);
  int thumb = 56 + (brightnessPercent - 5) * 146 / 95;
  display.fillRoundRect(56, brightY + 24, max(4, thumb - 56), 6, 3, TEAL);
  display.fillCircle(thumb, brightY + 27, 8, uiFg());

  // 3. 2x4 Grid of Symmetrical Capsule Tiles (108x54, R=27, 8px col gap, 10px row gap)
  // Showing ONLY icons and numericals (no text labels!)
  
  // Row 0: Wi-Fi & Bluetooth (y = 168 - offset)
  int r0Y = 168 - offset;
  // Tile 0: Wi-Fi Hotspot
  {
    int x = 8, y = r0Y;
    bool wifiOn = (WiFi.getMode() != WIFI_OFF);
    uint16_t bg = wifiOn ? (darkTheme ? 0x09A5 : 0xCFF7) : cardBg;
    uint16_t fg = wifiOn ? (darkTheme ? 0x475F : 0x0395) : uiFg();
    display.fillRoundRect(x, y, 108, 54, 27, bg);
    if (!darkTheme) display.drawRoundRect(x, y, 108, 54, 27, 0xD69A);
    drawCustomIcon(display, x + (108 - 28) / 2, y + (54 - 28) / 2, fg, CustomIcon::hotSpotIcon, 28, 28);
    if (wifiOn) display.fillCircle(x + 108 - 20, y + 16, 3, 0x07E0);
  }

  // Tile 1: Bluetooth (Icon + Connected Count)
  {
    int x = 124, y = r0Y;
    int bCount = bleCount() + (blePhoneConnected() ? 1 : 0);
    bool active = (bCount > 0);
    uint16_t bg = active ? (darkTheme ? 0x0940 : 0xD753) : cardBg;
    uint16_t fg = active ? (darkTheme ? 0x7FE0 : 0x2400) : uiFg();
    display.fillRoundRect(x, y, 108, 54, 27, bg);
    if (!darkTheme) display.drawRoundRect(x, y, 108, 54, 27, 0xD69A);
    String bStr = String(bCount);
    int numW = textWidth(bStr, 3);
    int blockW = 26 + 10 + numW;
    int startX = x + (108 - blockW) / 2;
    drawBluetoothStateIcon(display, startX, y + (54 - 26) / 2, fg, active, 26, 26);
    label(startX + 36, y + 18, bStr, 3, fg);
  }

  // Row 1: GPS & Theme Toggle (y = 232 - offset)
  int r1Y = 232 - offset;
  // Tile 2: GPS (Icon + Satellite Count)
  {
    int x = 8, y = r1Y;
    bool locked = ride.gpsFixed;
    int sats = startSatellites();
    uint16_t bg = locked ? (darkTheme ? 0x0940 : 0xD753) : cardBg;
    uint16_t fg = locked ? (darkTheme ? 0x7FE0 : 0x2400) : uiFg();
    display.fillRoundRect(x, y, 108, 54, 27, bg);
    if (!darkTheme) display.drawRoundRect(x, y, 108, 54, 27, 0xD69A);
    String satStr = String(sats);
    int numW = textWidth(satStr, 3);
    int blockW = 26 + 10 + numW;
    int startX = x + (108 - blockW) / 2;
    drawSatelliteIcon(display, startX, y + (54 - 26) / 2, fg, 26, 26);
    label(startX + 36, y + 18, satStr, 3, fg);
  }

  // Tile 3: Theme Toggle (Icon Only)
  {
    int x = 124, y = r1Y;
    display.fillRoundRect(x, y, 108, 54, 27, cardBg);
    if (!darkTheme) display.drawRoundRect(x, y, 108, 54, 27, 0xD69A);
    drawCustomIcon(display, x + (108 - 28) / 2, y + (54 - 28) / 2, uiFg(), CustomIcon::themeSwitcherIcon, 28, 28);
  }

  // Row 2: System Diagnostics & Configuration (y = 296 - offset)
  int r2Y = 296 - offset;
  // Tile 4: System Diagnostics (Icon Only)
  {
    int x = 8, y = r2Y;
    display.fillRoundRect(x, y, 108, 54, 27, cardBg);
    if (!darkTheme) display.drawRoundRect(x, y, 108, 54, 27, 0xD69A);
    drawCustomIcon(display, x + (108 - 28) / 2, y + (54 - 28) / 2, uiFg(), CustomIcon::systemIcon, 28, 28);
  }

  // Tile 5: Configuration (Icon Only)
  {
    int x = 124, y = r2Y;
    display.fillRoundRect(x, y, 108, 54, 27, cardBg);
    if (!darkTheme) display.drawRoundRect(x, y, 108, 54, 27, 0xD69A);
    drawCustomIcon(display, x + (108 - 28) / 2, y + (54 - 28) / 2, uiFg(), CustomIcon::configureIcon, 28, 28);
  }

  // Row 3: Lock Screen & Power Off (y = 360 - offset)
  int r3Y = 360 - offset;
  // Tile 6: Lock Screen (Icon Only)
  {
    int x = 8, y = r3Y;
    display.fillRoundRect(x, y, 108, 54, 27, cardBg);
    if (!darkTheme) display.drawRoundRect(x, y, 108, 54, 27, 0xD69A);
    drawCustomIcon(display, x + (108 - 28) / 2, y + (54 - 28) / 2, uiFg(), CustomIcon::lockIcon, 28, 28);
  }

  // Tile 7: Power Off (Icon Only, Red Accent)
  {
    int x = 124, y = r3Y;
    uint16_t pwrBg = darkTheme ? 0x3800 : 0xFDD0;
    display.fillRoundRect(x, y, 108, 54, 27, pwrBg);
    if (!darkTheme) display.drawRoundRect(x, y, 108, 54, 27, 0xF800);
    drawCustomIcon(display, x + (108 - 28) / 2, y + (54 - 28) / 2, 0xF800, CustomIcon::powerIcon, 28, 28);
  }"""

    if old_draw_qs in c:
        c = c.replace(old_draw_qs, new_draw_qs)
    else:
        old_draw_qs_crlf = old_draw_qs.replace('\n', '\r\n')
        new_draw_qs_crlf = new_draw_qs.replace('\n', '\r\n')
        if old_draw_qs_crlf in c:
            c = c.replace(old_draw_qs_crlf, new_draw_qs_crlf)
        else:
            print("Warning: old_draw_qs not found in", filepath)

    with open(filepath, 'w', encoding='utf-8') as f:
        f.write(c)
    print("Updated", filepath)

if __name__ == "__main__":
    update_quick_settings("firmware/src/quick_settings.h")
    update_quick_settings("schematikIO-Export/src/quick_settings.h")
