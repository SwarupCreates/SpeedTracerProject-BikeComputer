import re

def update_icons_h(path):
    with open(path, 'r', encoding='utf-8') as f:
        c = f.read()

    reticle_func = """// Crisp vector reticle for Snap-to-location button (anti-aliased geometry, mathematically centered)
static inline void drawVectorReticle(Adafruit_GFX &gfx, int cx, int cy, uint16_t color = 0xFFFF) {
  gfx.fillCircle(cx, cy, 2, color);
  gfx.drawCircle(cx, cy, 6, color);
  gfx.drawCircle(cx, cy, 7, color);
  gfx.drawFastVLine(cx, cy - 11, 4, color);
  gfx.drawFastVLine(cx, cy + 8,  4, color);
  gfx.drawFastHLine(cx - 11, cy, 4, color);
  gfx.drawFastHLine(cx + 8,  cy, 4, color);
}
"""
    if 'drawVectorReticle' not in c:
        target = 'static const uint8_t snapReticleMask18x18[] PROGMEM = {\n  0x00, 0xC0, 0x00, 0x03, 0xE0, 0x00, 0x0F, 0xF8, 0x00, 0x1C, 0xDC, 0x00,\n  0x38, 0x0E, 0x00, 0x30, 0x06, 0x00, 0x61, 0xC3, 0x00, 0x63, 0xE3, 0x00,\n  0xF3, 0xE3, 0xC0, 0xF3, 0xE3, 0xC0, 0x61, 0xC3, 0x00, 0x30, 0x06, 0x00,\n  0x38, 0x0E, 0x00, 0x1C, 0x1C, 0x00, 0x0F, 0xF8, 0x00, 0x03, 0xE0, 0x00,\n  0x00, 0xC0, 0x00, 0x00, 0xC0, 0x00,\n};\n'
        assert target in c, 'snapReticleMask18x18 target not found'
        c = c.replace(target, target + '\n' + reticle_func + '\n')

    # Update default scale in drawMapHeadingMarker and drawSelfLocPuck to 0.75f
    c = c.replace('drawMapHeadingMarker(Adafruit_GFX &gfx, int cx, int cy, float headingDeg, float scale = 0.55f)',
                  'drawMapHeadingMarker(Adafruit_GFX &gfx, int cx, int cy, float headingDeg, float scale = 0.75f)')
    c = c.replace('drawSelfLocPuck(Adafruit_GFX &gfx, int cx, int cy, float headingDeg, float scale = 0.55f)',
                  'drawSelfLocPuck(Adafruit_GFX &gfx, int cx, int cy, float headingDeg, float scale = 0.75f)')

    with open(path, 'w', encoding='utf-8') as f:
        f.write(c)
    print('Updated icons:', path)

for p in ['firmware/src/icons.h', 'schematikIO-Export/src/icons.h']:
    update_icons_h(p)
