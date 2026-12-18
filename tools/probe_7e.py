with open('firmware/src/firmware.cpp', 'r', encoding='utf-8') as f:
    text = f.read()

target = '    Serial.printf("touchBus found %d devices\\n", touchCount);'
replacement = '''    Serial.printf("touchBus found %d devices\\n", touchCount);
    // Probe 0x7E registers:
    Wire.beginTransmission(0x7E);
    Wire.write(0x00);
    uint8_t err7e = Wire.endTransmission();
    Serial.printf("0x7E write reg 0 err: %u\\n", err7e);
    if (err7e == 0 && Wire.requestFrom(uint8_t(0x7E), uint8_t(1)) == 1) {
      Serial.printf("0x7E reg 0x00: 0x%02X\\n", Wire.read());
    }
'''

assert target in text, 'target not found'
text = text.replace(target, replacement, 1)

with open('firmware/src/firmware.cpp', 'w', encoding='utf-8') as f:
    f.write(text)

print('Updated 0x7E probe in firmware.cpp')
