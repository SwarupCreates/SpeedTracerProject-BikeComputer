import os

def update_firmware_cpp(file_path):
    with open(file_path, 'r', encoding='utf-8') as f:
        content = f.read()

    # 1. State variables before statusBar
    old_status_bar = "static void statusBar(bool showStatusIcons = true, bool clearPage = true) {"
    new_status_bar = """// Live Battery State (Frame 27 Parity with Level & Charging Animations)
static int batteryPercent = 76;
static bool batteryCharging = true;
static bool batteryAlert = false;

static void statusBar(bool showStatusIcons = true, bool clearPage = true) {"""
    if "static int batteryPercent = 76;" not in content:
        content = content.replace(old_status_bar, new_status_bar)

    # 2. Battery drawing in statusBar
    old_bat_block = """  // Battery Status
  const String batteryText = "N/A";
  label(206 - 4 - textWidth(batteryText, 1), 9, batteryText, 1, uiMuted());
  drawBatteryIcon(display, 206, 7, 0, uiFg());
  display.drawLine(206, 6, 228, 19, uiMuted());
  display.drawLine(206, 19, 228, 6, uiMuted()); // Status unavailable, not proof of disconnection"""

    new_bat_block = """  // Battery Status (Frame 27 Parity with Animated & Level-Switched States)
  String batteryText;
  uint16_t batCol;
  if (batteryCharging) {
    batteryText = String(batteryPercent) + "%";
    batCol = 0x3CE0; // Charging green
  } else if (batteryAlert || batteryPercent < 10) {
    batteryText = String(batteryPercent) + "%";
    batCol = 0xF800; // Red alert
  } else if (batteryPercent < 25) {
    batteryText = String(batteryPercent) + "%";
    batCol = 0xF800; // Red low
  } else if (batteryPercent < 50) {
    batteryText = String(batteryPercent) + "%";
    batCol = 0xFA60; // Amber
  } else {
    batteryText = String(batteryPercent) + "%";
    batCol = uiFg(); // Crisp white in dark theme
  }

  int batX = 208;
  int batY = 8;
  label(batX - 4 - textWidth(batteryText, 1), 9, batteryText, 1, batCol);
  drawBatteryIcon(display, batX, batY, batteryPercent, batteryCharging, batteryAlert);"""

    if old_bat_block in content:
        content = content.replace(old_bat_block, new_bat_block)
    else:
        print(f"Warning: old_bat_block not found in {file_path}")

    # 3. Add CMD:BAT serial command
    old_cmd = '  if (line == "CMD:SYS_INFO") {'
    new_cmd = """  if (line.startsWith("CMD:BAT ") || line.startsWith("BAT:")) {
    String arg = line.startsWith("CMD:BAT ") ? line.substring(8) : line.substring(4);
    arg.trim();
    if (arg == "CHG" || arg == "CHARGE") {
      batteryCharging = true;
      batteryAlert = false;
      Serial.printf("OK:BAT_CHARGING\n");
    } else if (arg == "ALERT") {
      batteryCharging = false;
      batteryAlert = true;
      Serial.printf("OK:BAT_ALERT\n");
    } else {
      int val = arg.toInt();
      batteryPercent = constrain(val, 0, 100);
      batteryCharging = false;
      batteryAlert = (batteryPercent < 10);
      Serial.printf("OK:BAT_SET %d\n", batteryPercent);
    }
    uiRevision++;
    return;
  }
  if (line == "CMD:SYS_INFO") {"""

    if 'CMD:BAT' not in content:
        content = content.replace(old_cmd, new_cmd)

    with open(file_path, 'w', encoding='utf-8') as f:
        f.write(content)
    print(f"Updated {file_path}")

update_firmware_cpp('firmware/src/firmware.cpp')
update_firmware_cpp('schematikIO-Export/src/firmware.cpp')
