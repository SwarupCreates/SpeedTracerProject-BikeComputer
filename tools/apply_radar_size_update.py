import os

def update_quick_settings(path):
    with open(path, "r", encoding="utf-8") as f:
        content = f.read()

    # 1. Update Compass dial size and position
    old_compass_dial = "const int cx = 120, cy = 135, r = 78;\n\n  // Outer circular dial"
    new_compass_dial = "const int cx = 120, cy = 120, r = 88;\n\n  // Outer circular dial"
    if old_compass_dial in content:
        content = content.replace(old_compass_dial, new_compass_dial, 1)

    old_compass_needle = "float L = 58.0f;\n  float hw = 6.0f;"
    new_compass_needle = "float L = 66.0f;\n  float hw = 6.0f;"
    if old_compass_needle in content:
        content = content.replace(old_compass_needle, new_compass_needle, 1)

    # 2. Update GPS Radar screen dial size, position, rings, sweep line and sat points
    old_radar_block = """static void drawGpsRadarScreen() {
  const int cx = 120;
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
  display.drawLine(x1, y1, x2, y2, radarLineColor);

  // Satellite Dots
  struct SatPoint { uint8_t r; uint16_t deg; };
  static const SatPoint satPoints[24] = {
    {42, 60},   {74, 25},   {82, 0},    {46, 160},
    {68, 235},  {76, 120},  {50, 310},  {78, 280},
    {40, 85},   {72, 195},  {62, 345},  {48, 215},
    {70, 30},   {52, 140},  {82, 95},   {44, 275},
    {75, 160},  {60, 45},   {78, 220},  {45, 15},
    {70, 180},  {55, 105},  {80, 320},  {72, 240}
  };"""

    new_radar_block = """static void drawGpsRadarScreen() {
  const int cx = 120;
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

  // Outer ring (R=88): increased dial size shifted upward to comfortably fit all satellite dots
  display.fillCircle(cx, cy, 88, outerFill);
  display.drawCircle(cx, cy, 88, radarLineColor);

  // Middle ring (R=55): proportional concentric division
  display.fillCircle(cx, cy, 55, middleFill);

  // Single Rotating Radar Sweep Line (radius 22 to 88)
  int deg = (t / 8) % 360;
  float rad = radians((float)deg);
  int x1 = cx + (int)(22.0f * cosf(rad));
  int y1 = cy + (int)(22.0f * sinf(rad));
  int x2 = cx + (int)(88.0f * cosf(rad));
  int y2 = cy + (int)(88.0f * sinf(rad));
  display.drawLine(x1, y1, x2, y2, radarLineColor);

  // Satellite Dots (calibrated radii 36..76 to stay comfortably within the R=88 boundary)
  struct SatPoint { uint8_t r; uint16_t deg; };
  static const SatPoint satPoints[24] = {
    {38, 60},   {66, 25},   {76, 0},    {42, 160},
    {62, 235},  {72, 120},  {46, 310},  {74, 280},
    {36, 85},   {68, 195},  {58, 345},  {44, 215},
    {65, 30},   {48, 140},  {75, 95},   {40, 275},
    {70, 160},  {54, 45},   {74, 220},  {42, 15},
    {65, 180},  {50, 105},  {76, 320},  {68, 240}
  };"""

    if old_radar_block in content:
        content = content.replace(old_radar_block, new_radar_block, 1)

    # 3. Update Countdown screen dial size and position
    old_countdown_dial = "const int cx = 120, cy = 135, r = 78, thicc = 5;"
    new_countdown_dial = "const int cx = 120, cy = 120, r = 88, thicc = 5;"
    if old_countdown_dial in content:
        content = content.replace(old_countdown_dial, new_countdown_dial, 1)

    with open(path, "w", encoding="utf-8") as f:
        f.write(content)
    print(f"Updated {path}")

if __name__ == "__main__":
    update_quick_settings("firmware/src/quick_settings.h")
    update_quick_settings("schematikIO-Export/src/quick_settings.h")
