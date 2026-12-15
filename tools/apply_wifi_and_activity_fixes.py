import re

# 1. Update firmware/src/quick_settings.h
with open("firmware/src/quick_settings.h", "r", encoding="utf-8") as f:
    qs = f.read()

# Extract the Wi-Fi Manager block (lines 3807-4222)
wifi_block_start = "// ─── Wi-Fi Connection Manager & Interactive Virtual Keyboard ────────────────"
wifi_block_end = "static void drawQuickSettings() {"

start_idx = qs.find(wifi_block_start)
end_idx = qs.find(wifi_block_end)

if start_idx != -1 and end_idx != -1:
    wifi_code = qs[start_idx:end_idx].strip()
    # Remove from current position
    qs = qs[:start_idx] + qs[end_idx:]

    # Place wifi_code right before quickTap
    quick_tap_target = "static void quickTap(int x, int y) {"
    qt_idx = qs.find(quick_tap_target)
    if qt_idx != -1:
        qs = qs[:qt_idx] + wifi_code + "\n\n" + qs[qt_idx:]
    else:
        print("ERROR: quickTap target not found")
else:
    print("WARNING: Wi-Fi block not found between markers, maybe already moved?")

# Wire tapWifiManager in quickTap:
old_qdetail1 = """  if (quickDetail == 1) {
    if (y >= 180 && y < 220) {
      if (AsyncNavRouting::instance().isConnected()) {
        AsyncNavRouting::instance().requestDisconnectHotspot();
      } else {
        AsyncNavRouting::instance().requestConnectHotspot();
      }
      uiRevision++;
      return;
    }
    if (y >= 230 && y < 270) {
      AsyncNavRouting::instance().requestScanWifi();
      uiRevision++;
      return;
    }
  }"""

new_qdetail1 = """  if (quickDetail == 1) {
    if (tapWifiManager(x, y)) {
      uiRevision++;
      return;
    }
    if (y < 32 || y > 286 || x < 6 || x > 234) {
      quickDetail = 0;
      uiRevision++;
      return;
    }
    uiRevision++;
    return;
  }"""

if old_qdetail1 in qs:
    qs = qs.replace(old_qdetail1, new_qdetail1)
    print("Replaced quickDetail == 1 in quickTap")
else:
    print("Warning: old_qdetail1 not found in quickTap")

# Update tile 0 tap in quickTap:
old_tile_target = """  if (tile == 4) {
    setDarkTheme(!darkTheme);
  } else if (tile == 2) {
    openGpsInspector();
  } else if (tile == 3) {
    quickDetail = 4;
  } else if (tile == 5) {
    quickDetail = 5;
  } else if (tile == 6) {
    quickOpen = false;
    quickDetail = 0;
    screenLocked = true;
    lockScreenMode = LOCK_HERO;
    uiRevision++;
    return;
  } else if (tile == 7) {
    quickOpen = false;
    quickDetail = 0;
    shutdownDialog = true;
    shutdownPending = false;
    uiRevision++;
    return;
  } else {
    quickDetail = tile + 1;
  }"""

new_tile_target = """  if (tile == 4) {
    setDarkTheme(!darkTheme);
  } else if (tile == 2) {
    openGpsInspector();
  } else if (tile == 3) {
    quickDetail = 4;
  } else if (tile == 5) {
    quickDetail = 5;
  } else if (tile == 6) {
    quickOpen = false;
    quickDetail = 0;
    screenLocked = true;
    lockScreenMode = LOCK_HERO;
    uiRevision++;
    return;
  } else if (tile == 7) {
    quickOpen = false;
    quickDetail = 0;
    shutdownDialog = true;
    shutdownPending = false;
    uiRevision++;
    return;
  } else if (tile == 0) {
    quickDetail = 1;
    wifiView = (WiFi.status() == WL_CONNECTED) ? WIFI_VIEW_DETAILS : WIFI_VIEW_LIST;
    if (AsyncNavRouting::instance().getScannedCount() == 0) {
      AsyncNavRouting::instance().requestScanWifi();
    }
  } else {
    quickDetail = tile + 1;
  }"""

if old_tile_target in qs:
    qs = qs.replace(old_tile_target, new_tile_target)
    print("Updated tile == 0 in quickTap")
else:
    print("Warning: old_tile_target not found")

with open("firmware/src/quick_settings.h", "w", encoding="utf-8") as f:
    f.write(qs)

# Copy to schematikIO-Export/src/quick_settings.h
with open("schematikIO-Export/src/quick_settings.h", "w", encoding="utf-8") as f:
    f.write(qs)
print("Updated quick_settings.h in both folders")
