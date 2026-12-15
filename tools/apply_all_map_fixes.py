import os

def update_map_corners():
    target = """  // Re-stroke map border around viewport card
  display.drawRoundRect(cardX, cardY, cardW, cardH, cardR, mapBorder);"""

    replacement = """  // Erase any vector bleeding at the 4 rounded card corners (R=20)
  for (int dy = 0; dy < 20; dy++) {
    for (int dx = 0; dx < 20; dx++) {
      if ((19 - dx) * (19 - dx) + (19 - dy) * (19 - dy) > 400) {
        display.drawPixel(cardX + dx, cardY + dy, uiBg());
        display.drawPixel(cardX + cardW - 1 - dx, cardY + dy, uiBg());
        display.drawPixel(cardX + dx, cardY + cardH - 1 - dy, uiBg());
        display.drawPixel(cardX + cardW - 1 - dx, cardY + cardH - 1 - dy, uiBg());
      }
    }
  }

  // Re-stroke map border around viewport card
  display.drawRoundRect(cardX, cardY, cardW, cardH, cardR, mapBorder);"""

    for fpath in ['firmware/src/firmware.cpp', 'schematikIO-Export/src/firmware.cpp']:
        with open(fpath, 'r', encoding='utf-8') as f:
            code = f.read()
        if target in code:
            code = code.replace(target, replacement)
            with open(fpath, 'w', encoding='utf-8') as f:
                f.write(code)
            print(f"Added corner masking to {fpath}")
        else:
            print(f"Target not found in {fpath}")

update_map_corners()
