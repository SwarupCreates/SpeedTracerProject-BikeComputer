import os

def update_quick_settings(path):
    with open(path, "r", encoding="utf-8") as f:
        content = f.read()

    # 1. Add activityMapNorthUp declaration
    target_decl = "bool homeHeroClock = false;"
    repl_decl = "bool homeHeroClock = false;\nbool activityMapNorthUp = false;"
    if target_decl in content and "bool activityMapNorthUp = false;" not in content:
        content = content.replace(target_decl, repl_decl, 1)

    # 2. Add saveMapNorthUpPref()
    target_save = "static void saveHomeHeroPref() {"
    save_code = """static void saveMapNorthUpPref() {
  Preferences p;
  if (p.begin("cyclo", false)) {
    p.putBool("mapNorthUp", activityMapNorthUp);
    p.end();
  }
}

"""
    if target_save in content and "saveMapNorthUpPref" not in content:
        content = content.replace(target_save, save_code + target_save, 1)

    # 3. Add compass coin tap on SCR_MAP
    target_map_tap = """    if (currentScreen == SCR_MAP && y > 240) {
      mapZoom = constrain((int)mapZoom + (x >= 120 ? 1 : -1), 1, 5);
      uiRevision++;
    }"""
    repl_map_tap = """    if (currentScreen == SCR_MAP) {
      // Tap on Top-Right Compass Coin (cx = 202, cy = 54) to toggle North-Up vs Course-Up
      if (x >= 180 && x <= 226 && y >= 34 && y <= 76) {
        activityMapNorthUp = !activityMapNorthUp;
        saveMapNorthUpPref();
        uiRevision++;
        return;
      }
      if (y > 240) {
        mapZoom = constrain((int)mapZoom + (x >= 120 ? 1 : -1), 1, 5);
        uiRevision++;
        return;
      }
      return;
    }"""
    if target_map_tap in content:
        content = content.replace(target_map_tap, repl_map_tap, 1)

    with open(path, "w", encoding="utf-8") as f:
        f.write(content)
    print(f"Updated {path}")

def update_firmware_cpp(path):
    with open(path, "r", encoding="utf-8") as f:
        content = f.read()

    # 1. Load activityMapNorthUp in setup()
    target_pref = 'homeHeroClock        = prefs.getBool("heroClock", false);'
    repl_pref = """homeHeroClock        = prefs.getBool("heroClock", false);
    activityMapNorthUp   = prefs.getBool("mapNorthUp", false);"""
    if target_pref in content and 'prefs.getBool("mapNorthUp"' not in content:
        content = content.replace(target_pref, repl_pref, 1)

    # 2. Update drawMapScreen projection and rotation
    old_proj_block = """  double latRad = centerLat * (PI / 180.0);
  float metersPerUnit = (float)((40075016.686 * cos(latRad) / 16384.0) / 4096.0);
  float pxPerUnit = metersPerUnit * scale;

  int maxDxU = (int)(130.0f / pxPerUnit) + 120;
  int maxDyU = (int)(120.0f / pxPerUnit) + 120;"""

    new_proj_block = """  double latRad = centerLat * (PI / 180.0);
  float metersPerUnit = (float)((40075016.686 * cos(latRad) / 16384.0) / 4096.0);
  float pxPerUnit = metersPerUnit * scale;

  // Course-Up (default): counter-rotate map by -s_fusedHeading so travel direction is straight UP.
  // North-Up: rotHeading = 0 (map locked to North at top).
  float rotHeading = activityMapNorthUp ? 0.0f : s_fusedHeading;
  float rad = radians(rotHeading);
  float cosA = cosf(rad);
  float sinA = sinf(rad);
  float cosP = cosA * pxPerUnit;
  float sinP = sinA * pxPerUnit;

  // Rotation-invariant radial bound for culling
  int maxDistU = (int)(160.0f / pxPerUnit) + 120;

  auto projectTilePoint = [&](int du, int dv, int &outX, int &outY) {
    outX = cardCenterX + (int)lroundf(du * cosP + dv * sinP);
    outY = cardCenterY + (int)lroundf(-du * sinP + dv * cosP);
  };"""

    if old_proj_block in content:
        content = content.replace(old_proj_block, new_proj_block, 1)

    # 3. Update Pass 1 polygon points
    old_pass1_cull = "if ((p0X > maxDxU && pEndX > maxDxU) || (p0X < -maxDxU && pEndX < -maxDxU) ||\n          (p0Y > maxDyU && pEndY > maxDyU) || (p0Y < -maxDyU && pEndY < -maxDyU)) continue;"
    new_pass1_cull = "if ((p0X > maxDistU && pEndX > maxDistU) || (p0X < -maxDistU && pEndX < -maxDistU) ||\n          (p0Y > maxDistU && pEndY > maxDistU) || (p0Y < -maxDistU && pEndY < -maxDistU)) continue;"
    if old_pass1_cull in content:
        content = content.replace(old_pass1_cull, new_pass1_cull, 1)

    old_pass1_pts = """      for (uint8_t k = 0; k < cnt; k++) {
        s_mapPolyX[k] = cardCenterX + (int)((tileDeltaX + pts[off + k].u) * pxPerUnit);
        s_mapPolyY[k] = cardCenterY + (int)((tileDeltaY + pts[off + k].v) * pxPerUnit);
      }"""
    new_pass1_pts = """      for (uint8_t k = 0; k < cnt; k++) {
        projectTilePoint(tileDeltaX + pts[off + k].u, tileDeltaY + pts[off + k].v, s_mapPolyX[k], s_mapPolyY[k]);
      }"""
    if old_pass1_pts in content:
        content = content.replace(old_pass1_pts, new_pass1_pts, 1)

    # 4. Update Pass 2 road casings
    old_pass2_cull = "if ((p0X > maxDxU && pEndX > maxDxU) || (p0X < -maxDxU && pEndX < -maxDxU) ||\n          (p0Y > maxDyU && pEndY > maxDyU) || (p0Y < -maxDyU && pEndY < -maxDyU)) continue;"
    new_pass2_cull = "if ((p0X > maxDistU && pEndX > maxDistU) || (p0X < -maxDistU && pEndX < -maxDistU) ||\n          (p0Y > maxDistU && pEndY > maxDistU) || (p0Y < -maxDistU && pEndY < -maxDistU)) continue;"
    if old_pass2_cull in content:
        content = content.replace(old_pass2_cull, new_pass2_cull, 1)

    old_pass2_body = """      int sx0 = cardCenterX + (int)(p0X * pxPerUnit);
      int sy0 = cardCenterY + (int)(p0Y * pxPerUnit);
      for (uint8_t k = 1; k < cnt; k++) {
        if (abs(pts[off + k].u - pts[off + k - 1].u) > 500 || abs(pts[off + k].v - pts[off + k - 1].v) > 500) {
          sx0 = cardCenterX + (int)((tileDeltaX + pts[off + k].u) * pxPerUnit);
          sy0 = cardCenterY + (int)((tileDeltaY + pts[off + k].v) * pxPerUnit);
          continue;
        }
        int pkX = tileDeltaX + pts[off + k].u;
        int pkY = tileDeltaY + pts[off + k].v;
        int sx1 = cardCenterX + (int)(pkX * pxPerUnit);
        int sy1 = cardCenterY + (int)(pkY * pxPerUnit);
        clipAndDrawLine(sx0, sy0, sx1, sy1, roadCasing, w);
        sx0 = sx1;
        sy0 = sy1;
      }"""

    new_pass2_body = """      int sx0, sy0;
      projectTilePoint(p0X, p0Y, sx0, sy0);
      for (uint8_t k = 1; k < cnt; k++) {
        if (abs(pts[off + k].u - pts[off + k - 1].u) > 500 || abs(pts[off + k].v - pts[off + k - 1].v) > 500) {
          projectTilePoint(tileDeltaX + pts[off + k].u, tileDeltaY + pts[off + k].v, sx0, sy0);
          continue;
        }
        int pkX = tileDeltaX + pts[off + k].u;
        int pkY = tileDeltaY + pts[off + k].v;
        int sx1, sy1;
        projectTilePoint(pkX, pkY, sx1, sy1);
        clipAndDrawLine(sx0, sy0, sx1, sy1, roadCasing, w);
        sx0 = sx1;
        sy0 = sy1;
      }"""
    if old_pass2_body in content:
        content = content.replace(old_pass2_body, new_pass2_body, 1)

    # 5. Update Pass 3 road fills
    old_pass3_cull = "if ((p0X > maxDxU && pEndX > maxDxU) || (p0X < -maxDxU && pEndX < -maxDxU) ||\n          (p0Y > maxDyU && pEndY > maxDyU) || (p0Y < -maxDyU && pEndY < -maxDyU)) continue;"
    new_pass3_cull = "if ((p0X > maxDistU && pEndX > maxDistU) || (p0X < -maxDistU && pEndX < -maxDistU) ||\n          (p0Y > maxDistU && pEndY > maxDistU) || (p0Y < -maxDistU && pEndY < -maxDistU)) continue;"
    if old_pass3_cull in content:
        content = content.replace(old_pass3_cull, new_pass3_cull, 1)

    old_pass3_body = """      int sx0 = cardCenterX + (int)(p0X * pxPerUnit);
      int sy0 = cardCenterY + (int)(p0Y * pxPerUnit);
      for (uint8_t k = 1; k < cnt; k++) {
        if (abs(pts[off + k].u - pts[off + k - 1].u) > 500 || abs(pts[off + k].v - pts[off + k - 1].v) > 500) {
          sx0 = cardCenterX + (int)((tileDeltaX + pts[off + k].u) * pxPerUnit);
          sy0 = cardCenterY + (int)((tileDeltaY + pts[off + k].v) * pxPerUnit);
          continue;
        }
        int pkX = tileDeltaX + pts[off + k].u;
        int pkY = tileDeltaY + pts[off + k].v;
        int sx1 = cardCenterX + (int)(pkX * pxPerUnit);
        int sy1 = cardCenterY + (int)(pkY * pxPerUnit);
        clipAndDrawLine(sx0, sy0, sx1, sy1, roadFill, w);
        sx0 = sx1;
        sy0 = sy1;
      }"""

    new_pass3_body = """      int sx0, sy0;
      projectTilePoint(p0X, p0Y, sx0, sy0);
      for (uint8_t k = 1; k < cnt; k++) {
        if (abs(pts[off + k].u - pts[off + k - 1].u) > 500 || abs(pts[off + k].v - pts[off + k - 1].v) > 500) {
          projectTilePoint(tileDeltaX + pts[off + k].u, tileDeltaY + pts[off + k].v, sx0, sy0);
          continue;
        }
        int pkX = tileDeltaX + pts[off + k].u;
        int pkY = tileDeltaY + pts[off + k].v;
        int sx1, sy1;
        projectTilePoint(pkX, pkY, sx1, sy1);
        clipAndDrawLine(sx0, sy0, sx1, sy1, roadFill, w);
        sx0 = sx1;
        sy0 = sy1;
      }"""
    if old_pass3_body in content:
        content = content.replace(old_pass3_body, new_pass3_body, 1)

    # 6. Update projectLatLon
    old_proj_latlon = """  // Fast Lat/Lon to pixel projection helper
  auto projectLatLon = [&](double pLat, double pLon, int &outX, int &outY) {
    int pTX, pTY;
    float pfx, pfy;
    MapTileCache::latLonToTile(pLat, pLon, pTX, pTY, pfx, pfy);
    int pU = (int)lround(pfx * 4096.0f);
    int pV = (int)lround(pfy * 4096.0f);
    int dX = (pTX - centerTX) * 4096 + (pU - centerU);
    int dY = (pTY - centerTY) * 4096 + (pV - centerV);
    outX = cardCenterX + (int)(dX * pxPerUnit);
    outY = cardCenterY + (int)(dY * pxPerUnit);
  };"""

    new_proj_latlon = """  // Fast Lat/Lon to pixel projection helper (with dynamic map counter-rotation)
  auto projectLatLon = [&](double pLat, double pLon, int &outX, int &outY) {
    int pTX, pTY;
    float pfx, pfy;
    MapTileCache::latLonToTile(pLat, pLon, pTX, pTY, pfx, pfy);
    int pU = (int)lround(pfx * 4096.0f);
    int pV = (int)lround(pfy * 4096.0f);
    int dX = (pTX - centerTX) * 4096 + (pU - centerU);
    int dY = (pTY - centerTY) * 4096 + (pV - centerV);
    projectTilePoint(dX, dY, outX, outY);
  };"""
    if old_proj_latlon in content:
        content = content.replace(old_proj_latlon, new_proj_latlon, 1)

    # 7. Update heading marker & compass coin
    old_markers = """  // Center Navigation Marker (Frame 8 & SVG: 36x36 Blue Circle with Crisp White Heading Chevron)
  drawMapHeadingMarker(display, cardCenterX, cardCenterY, s_fusedHeading);

  // Top-Right Floating Compass Coin (Frame 8)
  float compassH = (compass.ready && isfinite(compass.heading)) ? compass.heading : (ride.gpsFixed ? (float)ride.heading : 0.0f);
  drawCompassCoin(display, 202, 54, compassH);"""

    new_markers = """  // Center Navigation Marker (Frame 8 & SVG: 36x36 Blue Circle with Crisp White Heading Chevron)
  // In Course-Up mode (default): marker always renders straight UP (0.0f), while map below counter-rotates.
  // In North-Up mode: map is locked to North (rotHeading = 0.0f), and marker rotates to s_fusedHeading.
  float markerHeading = activityMapNorthUp ? s_fusedHeading : 0.0f;
  drawMapHeadingMarker(display, cardCenterX, cardCenterY, markerHeading);

  // Top-Right Floating Compass Coin (Frame 8)
  // In Course-Up mode: needle points to real Earth North (360 - s_fusedHeading).
  // In North-Up mode: compass needle locks straight UP to North (0.0f).
  float compassH = activityMapNorthUp ? 0.0f : fmodf(360.0f - s_fusedHeading + 360.0f, 360.0f);
  drawCompassCoin(display, 202, 54, compassH);"""

    if old_markers in content:
        content = content.replace(old_markers, new_markers, 1)

    with open(path, "w", encoding="utf-8") as f:
        f.write(content)
    print(f"Updated {path}")

if __name__ == "__main__":
    update_quick_settings("firmware/src/quick_settings.h")
    update_quick_settings("schematikIO-Export/src/quick_settings.h")
    update_firmware_cpp("firmware/src/firmware.cpp")
    update_firmware_cpp("schematikIO-Export/src/firmware.cpp")
