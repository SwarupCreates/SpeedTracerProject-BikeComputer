with open('firmware/src/firmware.cpp', 'r', encoding='utf-8') as f:
    text = f.read()

target = '  if (line == "CMD:COMPASS_DEBUG") {'
scan_code = '''  if (line == "CMD:I2C_SCAN") {
    Serial.println("I2C_SCAN_START");
    Serial.printf("Scanning Wire (SDA:%d, SCL:%d)...\\n", COMPASS_SDA, COMPASS_SCL);
    int wireCount = 0;
    for (uint8_t a = 1; a < 127; a++) {
      Wire.beginTransmission(a);
      uint8_t err = Wire.endTransmission();
      if (err == 0) {
        Serial.printf("  Wire FOUND: 0x%02X\\n", a);
        wireCount++;
      }
    }
    Serial.printf("Wire found %d devices\\n", wireCount);

    Serial.printf("Scanning touchBus (SDA:%d, SCL:%d)...\\n", 1, 3);
    int touchCount = 0;
    for (uint8_t a = 1; a < 127; a++) {
      touchBus.beginTransmission(a);
      uint8_t err = touchBus.endTransmission();
      if (err == 0) {
        Serial.printf("  touchBus FOUND: 0x%02X\\n", a);
        touchCount++;
      }
    }
    Serial.printf("touchBus found %d devices\\n", touchCount);
    Serial.printf("bmpOk: %d\\n", (int)bmpOk);
    Serial.println("I2C_SCAN_END");
    return;
  }
'''

assert target in text, 'target not found'
text = text.replace(target, scan_code + target, 1)

with open('firmware/src/firmware.cpp', 'w', encoding='utf-8') as f:
    f.write(text)

print('Added CMD:I2C_SCAN to firmware.cpp')
