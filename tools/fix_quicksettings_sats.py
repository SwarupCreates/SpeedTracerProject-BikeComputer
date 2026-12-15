with open('firmware/src/quick_settings.h', 'r', encoding='utf-8') as f:
    text = f.read()

# Replace line 2490
target1 = 'label(16, 110, String(gps.satellites.value()) + " satellites reported");'
replacement1 = 'label(16, 110, String(startSatellites()) + " satellites reported");'
assert target1 in text, 'target1 not found in quick_settings.h'
text = text.replace(target1, replacement1, 1)

# Replace line 2571
target2 = 'label(x + 62, y + 12, gps.satellites.isValid() && gps.satellites.age()<3000 ? String(gps.satellites.value()) : "0", 2, fg);'
replacement2 = 'label(x + 62, y + 12, String(startSatellites()), 2, fg);'
assert target2 in text, 'target2 not found in quick_settings.h'
text = text.replace(target2, replacement2, 1)

with open('firmware/src/quick_settings.h', 'w', encoding='utf-8') as f:
    f.write(text)

print('Updated quick_settings.h to use startSatellites()!')

with open('firmware/src/firmware.cpp', 'r', encoding='utf-8') as f:
    text = f.read()

target_ui = 'uint8_t screen, zoom, theme, ble, wifiMode, wifiStatus, gpsFixed, gpsReady;'
replacement_ui = 'uint8_t screen, zoom, theme, ble, wifiMode, wifiStatus, gpsFixed, gpsReady, sats;'
assert target_ui in text, 'target_ui not found in firmware.cpp'
text = text.replace(target_ui, replacement_ui, 1)

target_cur = '(uint8_t)WiFi.getMode(), (uint8_t)WiFi.status(), (uint8_t)ride.gpsFixed, (uint8_t)gpsDataReady,'
replacement_cur = '(uint8_t)WiFi.getMode(), (uint8_t)WiFi.status(), (uint8_t)ride.gpsFixed, (uint8_t)gpsDataReady, (uint8_t)startSatellites(),'
assert target_cur in text, 'target_cur not found in firmware.cpp'
text = text.replace(target_cur, replacement_cur, 1)

with open('firmware/src/firmware.cpp', 'w', encoding='utf-8') as f:
    f.write(text)

print('Updated firmware.cpp UIState to include startSatellites()!')
