def update_font_screen(filepath):
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read()

    old_font_block = """  else if (settingsPage == SET_FONT) {
    drawScreenHeader("SYSTEM FONT", CustomIcon::fontIcon, true);

    const char* fontDescs[] = {
      "Modern Geometric Sans",
      "Clean Balanced Sans",
      "Tech Racing Display",
      "Modern Monospace Style",
      "Futuristic Tech Modular"
    };

    for (int i = 0; i < 5; i++) {
      int y = 60 + i * 43;
      bool sel = (activeFontId == i);
      display.fillRoundRect(6, y, 228, 39, 10, uiCard());
      if (sel) display.drawRoundRect(6, y, 228, 39, 10, 0x34C2);

      // Radio circle
      display.drawCircle(22, y + 19, 7, sel ? 0x34C2 : uiMuted());
      if (sel) display.fillCircle(22, y + 19, 3, 0x34C2);

      label(38, y + 6, SYSTEM_FONT_NAMES[i], 1, sel ? 0x34C2 : uiFg());
      label(38, y + 21, fontDescs[i], 0, uiMuted());
    }
  }"""

    new_font_block = """  else if (settingsPage == SET_FONT) {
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

    if old_font_block in content:
        content = content.replace(old_font_block, new_font_block)
        with open(filepath, 'w', encoding='utf-8') as f:
            f.write(content)
        print(f"Updated font screen in {filepath}")
    else:
        print(f"old_font_block not found in {filepath}")

update_font_screen('firmware/src/settings_app.h')
update_font_screen('schematikIO-Export/src/settings_app.h')
