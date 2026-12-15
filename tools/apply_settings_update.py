import re

def update_settings_app(filepath):
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read()

    # 1. Update SET_MAIN buttons: remove subtext and center label
    old_set_main = re.compile(
        r'if \(settingsPage == SET_MAIN\) \{\s*const char\* titles\[\] = \{[^\}]*\};\s*String subtitles\[\] = \{[^\}]*\};\s*CustomIcon icons\[\] = \{[^\}]*\};.*?'
        r'for \(int i = 0; i < 6; i\+\+\) \{.*?'
        r'drawCustomIcon\(display, 212, y \+ 16, uiMuted\(\), CustomIcon::goNextIcon, 16, 16\);\s*\}',
        re.DOTALL
    )

    new_set_main = """if (settingsPage == SET_MAIN) {
    const char* titles[] = {"Theme & Font", "Language", "Time & Region", "Security", "Reset", "Power"};
    CustomIcon icons[] = {
      CustomIcon::themeSwitcherIcon,
      CustomIcon::languageIcon,
      CustomIcon::historyIcon,
      CustomIcon::lockIcon,
      CustomIcon::refreshIcon,
      CustomIcon::powerIcon
    };

    display.fillRect(0, 29, 240, 261, uiBg());
    for (int i = 0; i < 6; i++) {
      int y = 56 - settingsScroll + i * 54;
      if (y + 48 <= 56 || y >= 286) continue;
      display.fillRoundRect(6, y, 228, 48, 12, uiCard());
      drawCustomIcon(display, 16, y + 13, uiFg(), icons[i], 22, 22);
      label(46, y + 18, titles[i], 1, uiFg());
      drawCustomIcon(display, 212, y + 16, uiMuted(), CustomIcon::goNextIcon, 16, 16);
    }"""
    content = old_set_main.sub(new_set_main, content)

    # 2. Update SET_FONT rendering: 6 fonts
    old_set_font = re.compile(
        r'else if \(settingsPage == SET_FONT\) \{.*?'
        r'for \(int i = 0; i < 5; i\+\+\) \{.*?'
        r'label\(38, y \+ 21, fontDescs\[i\], 0, uiMuted\(\);\s*\}\s*\}',
        re.DOTALL
    )

    new_set_font = """else if (settingsPage == SET_FONT) {
    drawScreenHeader("SYSTEM FONT", CustomIcon::fontIcon, true);

    const char* fontDescs[] = {
      "Modern Geometric Sans",
      "Clean Balanced Sans",
      "Semi Bold Grotesque",
      "Semi Bold Dynamic Italic",
      "Modern Monospace Style",
      "Futuristic Tech Modular"
    };

    for (int i = 0; i < 6; i++) {
      int y = 58 + i * 38;
      bool sel = (activeFontId == i);
      display.fillRoundRect(6, y, 228, 34, 10, uiCard());
      if (sel) display.drawRoundRect(6, y, 228, 34, 10, 0x34C2);

      // Radio circle
      display.drawCircle(22, y + 17, 7, sel ? 0x34C2 : uiMuted());
      if (sel) display.fillCircle(22, y + 17, 3, 0x34C2);

      label(38, y + 4, SYSTEM_FONT_NAMES[i], 1, sel ? 0x34C2 : uiFg());
      label(38, y + 19, fontDescs[i], 0, uiMuted());
    }
  }"""
    content = old_set_font.sub(new_set_font, content)

    # 3. Update tap handler for SET_FONT
    old_tap_font = re.compile(
        r'else if \(settingsPage == SET_FONT\) \{\s*if \(x >= 6 && x < 234\) \{\s*for \(int i = 0; i < 5; i\+\+\) \{\s*int iy = 60 \+ i \* 43;\s*if \(y >= iy && y < iy \+ 39\) \{\s*setActiveFont\(i\);\s*uiRevision\+\+;\s*break;\s*\}\s*\}\s*\}\s*\}',
        re.DOTALL
    )

    new_tap_font = """else if (settingsPage == SET_FONT) {
    if (x >= 6 && x < 234) {
      for (int i = 0; i < 6; i++) {
        int iy = 58 + i * 38;
        if (y >= iy && y < iy + 34) {
          setActiveFont(i);
          uiRevision++;
          break;
        }
      }
    }
  }"""
    content = old_tap_font.sub(new_tap_font, content)

    with open(filepath, 'w', encoding='utf-8') as f:
        f.write(content)
    print(f"Updated {filepath}")

update_settings_app('firmware/src/settings_app.h')
update_settings_app('schematikIO-Export/src/settings_app.h')
