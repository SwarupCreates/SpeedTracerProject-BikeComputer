import os

def update_icons_h(file_path):
    with open(file_path, 'r', encoding='utf-8') as f:
        content = f.read()

    old_func = """static inline void drawBatteryIcon(Adafruit_GFX &gfx,int x,int y,int pct,uint16_t fgColor) {
  gfx.drawRoundRect(x,y,22,11,2,fgColor); gfx.fillRect(x+22,y+3,2,5,fgColor);
  pct=constrain(pct,0,100); int w=pct*18/100;
  if(w>0) gfx.fillRect(x+2,y+2,w,7,pct>20?0x2564:0xF9A7);
}"""

    new_func = """static inline void drawBatteryIcon(Adafruit_GFX &gfx, int x, int y, int pct, bool isCharging, bool alert = false, uint16_t overrideColor = 0) {
  uint16_t col;
  CustomIcon icon;

  if (isCharging) {
    col = overrideColor ? overrideColor : 0x3CE0; // Bright charging green
    // Smooth 5-phase animation: 25% -> 50% -> 75% -> 100% -> Bolt
    int phase = (millis() / 350) % 5;
    if (phase == 0) icon = CustomIcon::battery25Icon;
    else if (phase == 1) icon = CustomIcon::battery50Icon;
    else if (phase == 2) icon = CustomIcon::battery75Icon;
    else if (phase == 3) icon = CustomIcon::batteryFullIcon;
    else icon = CustomIcon::batteryChargeIcon;
  } else if (alert || pct < 10) {
    bool blink = (millis() / 500) % 2;
    col = overrideColor ? overrideColor : (blink ? 0xF800 : 0x8000);
    icon = CustomIcon::batteryAlertIcon;
  } else {
    // Normal discharge: switch design based on level
    if (pct >= 80) {
      icon = CustomIcon::batteryFullIcon;
      col = overrideColor ? overrideColor : 0xFFFF;
    } else if (pct >= 50) {
      icon = CustomIcon::battery75Icon;
      col = overrideColor ? overrideColor : 0xFFFF;
    } else if (pct >= 25) {
      icon = CustomIcon::battery50Icon;
      col = overrideColor ? overrideColor : 0xFA60; // Amber
    } else {
      icon = CustomIcon::battery25Icon;
      col = overrideColor ? overrideColor : 0xF800; // Red
    }
  }

  drawCustomIcon(gfx, x, y, col, icon, 24, 12);
}

static inline void drawBatteryIcon(Adafruit_GFX &gfx, int x, int y, int pct, uint16_t fgColor) {
  drawBatteryIcon(gfx, x, y, pct, false, (pct < 10), fgColor);
}

static inline void drawBatteryIcon(Adafruit_GFX &gfx, int x, int y, int pct = 76) {
  drawBatteryIcon(gfx, x, y, pct, false, (pct < 10), 0);
}"""

    if old_func in content:
        content = content.replace(old_func, new_func)
        with open(file_path, 'w', encoding='utf-8') as f:
            f.write(content)
        print(f"Updated {file_path}")
    else:
        print(f"Could not find old_func in {file_path}")

update_icons_h('firmware/src/icons.h')
update_icons_h('schematikIO-Export/src/icons.h')
