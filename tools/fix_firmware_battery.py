import os

def fix_firmware_cpp(file_path):
    with open(file_path, 'r', encoding='utf-8') as f:
        content = f.read()

    bad_block = """  if (line.startsWith("CMD:BAT ") || line.startsWith("BAT:")) {
    String arg = line.startsWith("CMD:BAT ") ? line.substring(8) : line.substring(4);
    arg.trim();
    if (arg == "CHG" || arg == "CHARGE") {
      batteryCharging = true;
      batteryAlert = false;
      Serial.printf("OK:BAT_CHARGING
");
    } else if (arg == "ALERT") {
      batteryCharging = false;
      batteryAlert = true;
      Serial.printf("OK:BAT_ALERT
");
    } else {
      int val = arg.toInt();
      batteryPercent = constrain(val, 0, 100);
      batteryCharging = false;
      batteryAlert = (batteryPercent < 10);
      Serial.printf("OK:BAT_SET %d
", batteryPercent);
    }
    uiRevision++;
    return;
  }"""

    good_block = """  if (line.startsWith("CMD:BAT ") || line.startsWith("BAT:")) {
    String arg = line.startsWith("CMD:BAT ") ? line.substring(8) : line.substring(4);
    arg.trim();
    if (arg == "CHG" || arg == "CHARGE") {
      batteryCharging = true;
      batteryAlert = false;
      Serial.println("OK:BAT_CHARGING");
    } else if (arg == "ALERT") {
      batteryCharging = false;
      batteryAlert = true;
      Serial.println("OK:BAT_ALERT");
    } else {
      int val = arg.toInt();
      batteryPercent = constrain(val, 0, 100);
      batteryCharging = false;
      batteryAlert = (batteryPercent < 10);
      Serial.printf("OK:BAT_SET %d\\n", batteryPercent);
    }
    uiRevision++;
    return;
  }"""

    if bad_block in content:
        content = content.replace(bad_block, good_block)
        with open(file_path, 'w', encoding='utf-8') as f:
            f.write(content)
        print(f"Fixed {file_path}")
    else:
        print(f"bad_block not found in {file_path}")

fix_firmware_cpp('firmware/src/firmware.cpp')
fix_firmware_cpp('schematikIO-Export/src/firmware.cpp')
