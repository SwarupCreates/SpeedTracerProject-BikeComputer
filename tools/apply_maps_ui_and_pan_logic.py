import re

def update_quick_settings(path):
    with open(path, 'r', encoding='utf-8') as f:
        c = f.read()

    # 1. Add mapDetailsTarget
    old_self_loc_def = 'static bool mapSelfLocOpen = false;'
    new_self_loc_def = 'static bool mapSelfLocOpen = false;\nstatic int mapDetailsTarget = 0; // 0 = Self Loc Details, 1 = Dropped Pin Details'
    if 'mapDetailsTarget' not in c:
        assert old_self_loc_def in c, f"Could not find {old_self_loc_def}"
        c = c.replace(old_self_loc_def, new_self_loc_def)

    # 2. Add extern float s_fusedHeading and update renderMapTiles signature and implementation
    # Let's inspect where renderMapTiles starts and ends
    render_start = 'static void renderMapTiles(int clipX1, int clipY1, int clipX2, int clipY2, int cardCenterX, int cardCenterY, double centerLat, double centerLon, float scale) {'
    assert render_start in c, "Could not find renderMapTiles start"

    # Find the end of renderMapTiles (it ends right before drawMapViewerApp)
    draw_viewer_start = 'static void drawMapViewerApp() {'
    assert draw_viewer_start in c, "Could not find drawMapViewerApp start"

    idx_start = c.find(render_start)
    idx_end = c.find(draw_viewer_start)

    new_render_map_tiles = """extern float s_fusedHeading;

static void renderMapTiles(int clipX1, int clipY1, int clipX2, int clipY2, int cardCenterX, int cardCenterY, double centerLat, double centerLon, float scale, float rotHeading = 0.0f) {
  // Align PSRAM sliding window around current position
  g_mapCache.updatePosition(centerLat, centerLon);

  int centerTX, centerTY;
  float cfx, cfy;
  MapTileCache::latLonToTile(centerLat, centerLon, centerTX, centerTY, cfx, cfy);
  int centerU = (int)lround(cfx * 4096.0f);
  int centerV = (int)lround(cfy * 4096.0f);

  double latRad = centerLat * (PI / 180.0);
  float metersPerUnit = (float)((40075016.686 * cos(latRad) / 16384.0) / 4096.0);
  float pxPerUnit = metersPerUnit * scale;

  float rad = radians(rotHeading);
  float cosA = cosf(rad);
  float sinA = sinf(rad);
  float cosP = cosA * pxPerUnit;
  float sinP = sinA * pxPerUnit;

  int maxDistU = (int)(180.0f / pxPerUnit) + 120;

  auto projectTilePoint = [&](int du, int dv, int &outX, int &outY) {
    outX = cardCenterX + (int)lroundf(du * cosP + dv * sinP);
    outY = cardCenterY + (int)lroundf(-du * sinP + dv * cosP);
  };

  static int s_viewerPolyX[256];
  static int s_viewerPolyY[256];

  const uint16_t parkFill    = darkTheme ? 0x1A44 : 0xC673;
  const uint16_t parkBorder  = darkTheme ? 0x1222 : 0xAE30;
  const uint16_t waterFill   = darkTheme ? 0x1A36 : 0x9E5F;
  const uint16_t waterBorder = darkTheme ? 0x1171 : 0x7CD8;
  const uint16_t roadCasing  = darkTheme ? 0x3186 : 0xD69A;
  const uint16_t roadFill    = darkTheme ? 0x52AA : 0xFFFF;

  auto clipAndDrawLine = [&](int x0, int y0, int x1, int y1, uint16_t color, int width) {
    if ((x0 < clipX1 && x1 < clipX1) || (x0 > clipX2 && x1 > clipX2) ||
        (y0 < clipY1 && y1 < clipY1) || (y0 > clipY2 && y1 > clipY2)) return;

    auto getCode = [&](int x, int y) -> uint8_t {
      uint8_t code = 0;
      if (x < clipX1) code |= 1;
      else if (x > clipX2) code |= 2;
      if (y < clipY1) code |= 4;
      else if (y > clipY2) code |= 8;
      return code;
    };
    uint8_t c0 = getCode(x0, y0), c1 = getCode(x1, y1);
    while (true) {
      if (!(c0 | c1)) {
        x0 = constrain(x0, clipX1, clipX2);
        x1 = constrain(x1, clipX1, clipX2);
        y0 = constrain(y0, clipY1, clipY2);
        y1 = constrain(y1, clipY1, clipY2);
        if (width <= 1) {
          display.drawLine(x0, y0, x1, y1, color);
        } else {
          int dx = abs(x1 - x0);
          int dy = abs(y1 - y0);
          int h = width / 2;
          if (dx >= dy) {
            for (int k = -h; k <= width - 1 - h; k++) {
              int ly0 = constrain(y0 + k, clipY1, clipY2);
              int ly1 = constrain(y1 + k, clipY1, clipY2);
              display.drawLine(x0, ly0, x1, ly1, color);
            }
          } else {
            for (int k = -h; k <= width - 1 - h; k++) {
              int lx0 = constrain(x0 + k, clipX1, clipX2);
              int lx1 = constrain(x1 + k, clipX1, clipX2);
              display.drawLine(lx0, y0, lx1, y1, color);
            }
          }
          if (width >= 3) {
            if (x0 >= clipX1 + h && x0 <= clipX2 - h && y0 >= clipY1 + h && y0 <= clipY2 - h) {
              display.fillCircle(x0, y0, h, color);
            }
            if (x1 >= clipX1 + h && x1 <= clipX2 - h && y1 >= clipY1 + h && y1 <= clipY2 - h) {
              display.fillCircle(x1, y1, h, color);
            }
          }
        }
        return;
      } else if (c0 & c1) {
        return;
      } else {
        int x, y;
        uint8_t cOut = c0 ? c0 : c1;
        if (cOut & 8) {
          x = (y1 != y0) ? (x0 + (int)((int64_t)(x1 - x0) * (clipY2 - y0) / (y1 - y0))) : x0;
          y = clipY2;
        } else if (cOut & 4) {
          x = (y1 != y0) ? (x0 + (int)((int64_t)(x1 - x0) * (clipY1 - y0) / (y1 - y0))) : x0;
          y = clipY1;
        } else if (cOut & 2) {
          y = (x1 != x0) ? (y0 + (int)((int64_t)(y1 - y0) * (clipX2 - x0) / (x1 - x0))) : y0;
          x = clipX2;
        } else {
          y = (x1 != x0) ? (y0 + (int)((int64_t)(y1 - y0) * (clipX1 - x0) / (x1 - x0))) : y0;
          x = clipX1;
        }
        if (cOut == c0) { x0 = x; y0 = y; c0 = getCode(x0, y0); }
        else { x1 = x; y1 = y; c1 = getCode(x1, y1); }
      }
    }
  };

  // PASS 1: FILLED POLYGONS (Parks & Water)
  for (int s = 0; s < MapTileCache::CACHE_SIZE; s++) {
    if (!g_mapCache.tiles[s].loaded || !g_mapCache.tiles[s].features || !g_mapCache.tiles[s].points) continue;
    int tx = g_mapCache.tiles[s].tileX;
    int ty = g_mapCache.tiles[s].tileY;
    if (abs(tx - centerTX) > 1 || abs(ty - centerTY) > 1) continue;

    int tileDeltaX = (tx - centerTX) * 4096 - centerU;
    int tileDeltaY = (ty - centerTY) * 4096 - centerV;

    MapFeatureRecord* feats = g_mapCache.tiles[s].features;
    MapPoint12* pts = g_mapCache.tiles[s].points;
    uint16_t featCount = g_mapCache.tiles[s].header.featureCount;

    for (uint16_t f = 0; f < featCount; f++) {
      uint8_t ft = feats[f].type;
      if (ft != FEAT_WATER && ft != FEAT_PARK) continue;
      uint8_t cnt = feats[f].pointCount;
      uint16_t off = feats[f].pointOffset;
      if (cnt < 2 || cnt > 255) continue;

      int p0X = tileDeltaX + pts[off].u;
      int p0Y = tileDeltaY + pts[off].v;
      int pEndX = tileDeltaX + pts[off + cnt - 1].u;
      int pEndY = tileDeltaY + pts[off + cnt - 1].v;
      if ((p0X > maxDistU && pEndX > maxDistU) || (p0X < -maxDistU && pEndX < -maxDistU) ||
          (p0Y > maxDistU && pEndY > maxDistU) || (p0Y < -maxDistU && pEndY < -maxDistU)) continue;

      bool hasJump = false;
      for (uint8_t k = 1; k < cnt; k++) {
        if (abs(pts[off + k].u - pts[off + k - 1].u) > 500 || abs(pts[off + k].v - pts[off + k - 1].v) > 500) {
          hasJump = true; break;
        }
      }
      if (hasJump) continue;

      bool isClosed = (cnt >= 3 && abs(pts[off].u - pts[off + cnt - 1].u) <= 35 &&
                                   abs(pts[off].v - pts[off + cnt - 1].v) <= 35);
      for (uint8_t k = 0; k < cnt; k++) {
        projectTilePoint(tileDeltaX + pts[off + k].u, tileDeltaY + pts[off + k].v, s_viewerPolyX[k], s_viewerPolyY[k]);
      }
      if (ft == FEAT_PARK || isClosed) {
        uint16_t fCol = (ft == FEAT_PARK) ? parkFill : waterFill;
        uint16_t bCol = (ft == FEAT_PARK) ? parkBorder : waterBorder;
        fillPolygon(s_viewerPolyX, s_viewerPolyY, cnt, fCol, clipX1, clipY1, clipX2, clipY2);
        for (uint8_t k = 1; k < cnt; k++) {
          clipAndDrawLine(s_viewerPolyX[k - 1], s_viewerPolyY[k - 1], s_viewerPolyX[k], s_viewerPolyY[k], bCol, 1);
        }
      } else {
        for (uint8_t k = 1; k < cnt; k++) {
          clipAndDrawLine(s_viewerPolyX[k - 1], s_viewerPolyY[k - 1], s_viewerPolyX[k], s_viewerPolyY[k], waterFill, 3);
        }
      }
    }
  }

  // PASS 2: ROADS
  int minorCasingW = (scale >= 0.8f) ? 5 : (scale >= 0.45f) ? 4 : (scale >= 0.25f) ? 3 : 2;
  int minorFillW   = (scale >= 0.8f) ? 3 : (scale >= 0.45f) ? 2 : (scale >= 0.25f) ? 1 : 1;
  int majorCasingW = (scale >= 0.8f) ? 7 : (scale >= 0.45f) ? 5 : (scale >= 0.25f) ? 4 : 3;
  int majorFillW   = (scale >= 0.8f) ? 5 : (scale >= 0.45f) ? 3 : (scale >= 0.25f) ? 2 : 1;

  // 2A. Road Casings
  for (int s = 0; s < MapTileCache::CACHE_SIZE; s++) {
    if (!g_mapCache.tiles[s].loaded || !g_mapCache.tiles[s].features || !g_mapCache.tiles[s].points) continue;
    int tx = g_mapCache.tiles[s].tileX;
    int ty = g_mapCache.tiles[s].tileY;
    if (abs(tx - centerTX) > 1 || abs(ty - centerTY) > 1) continue;

    int tileDeltaX = (tx - centerTX) * 4096 - centerU;
    int tileDeltaY = (ty - centerTY) * 4096 - centerV;

    MapFeatureRecord* feats = g_mapCache.tiles[s].features;
    MapPoint12* pts = g_mapCache.tiles[s].points;
    uint16_t featCount = g_mapCache.tiles[s].header.featureCount;

    for (uint16_t f = 0; f < featCount; f++) {
      uint8_t ft = feats[f].type;
      if (ft != FEAT_MOTORWAY && ft != FEAT_PRIMARY && ft != FEAT_SECONDARY &&
          ft != FEAT_RESIDENTIAL && ft != FEAT_CYCLEWAY) continue;
      uint8_t cnt = feats[f].pointCount;
      uint16_t off = feats[f].pointOffset;
      if (cnt < 2) continue;

      int p0X = tileDeltaX + pts[off].u;
      int p0Y = tileDeltaY + pts[off].v;
      int pEndX = tileDeltaX + pts[off + cnt - 1].u;
      int pEndY = tileDeltaY + pts[off + cnt - 1].v;
      if ((p0X > maxDistU && pEndX > maxDistU) || (p0X < -maxDistU && pEndX < -maxDistU) ||
          (p0Y > maxDistU && pEndY > maxDistU) || (p0Y < -maxDistU && pEndY < -maxDistU)) continue;

      bool isMajor = (ft == FEAT_MOTORWAY || ft == FEAT_PRIMARY || ft == FEAT_SECONDARY);
      int w = isMajor ? majorCasingW : minorCasingW;

      int sx0, sy0;
      projectTilePoint(p0X, p0Y, sx0, sy0);
      for (uint8_t k = 1; k < cnt; k++) {
        if (abs(pts[off + k].u - pts[off + k - 1].u) > 500 || abs(pts[off + k].v - pts[off + k - 1].v) > 500) {
          projectTilePoint(tileDeltaX + pts[off + k].u, tileDeltaY + pts[off + k].v, sx0, sy0);
          continue;
        }
        int sx1, sy1;
        projectTilePoint(tileDeltaX + pts[off + k].u, tileDeltaY + pts[off + k].v, sx1, sy1);
        clipAndDrawLine(sx0, sy0, sx1, sy1, roadCasing, w);
        sx0 = sx1;
        sy0 = sy1;
      }
    }
  }

  // 2B. Road Fills
  for (int s = 0; s < MapTileCache::CACHE_SIZE; s++) {
    if (!g_mapCache.tiles[s].loaded || !g_mapCache.tiles[s].features || !g_mapCache.tiles[s].points) continue;
    int tx = g_mapCache.tiles[s].tileX;
    int ty = g_mapCache.tiles[s].tileY;
    if (abs(tx - centerTX) > 1 || abs(ty - centerTY) > 1) continue;

    int tileDeltaX = (tx - centerTX) * 4096 - centerU;
    int tileDeltaY = (ty - centerTY) * 4096 - centerV;

    MapFeatureRecord* feats = g_mapCache.tiles[s].features;
    MapPoint12* pts = g_mapCache.tiles[s].points;
    uint16_t featCount = g_mapCache.tiles[s].header.featureCount;

    for (uint16_t f = 0; f < featCount; f++) {
      uint8_t ft = feats[f].type;
      if (ft != FEAT_MOTORWAY && ft != FEAT_PRIMARY && ft != FEAT_SECONDARY &&
          ft != FEAT_RESIDENTIAL && ft != FEAT_CYCLEWAY) continue;
      uint8_t cnt = feats[f].pointCount;
      uint16_t off = feats[f].pointOffset;
      if (cnt < 2) continue;

      int p0X = tileDeltaX + pts[off].u;
      int p0Y = tileDeltaY + pts[off].v;
      int pEndX = tileDeltaX + pts[off + cnt - 1].u;
      int pEndY = tileDeltaY + pts[off + cnt - 1].v;
      if ((p0X > maxDistU && pEndX > maxDistU) || (p0X < -maxDistU && pEndX < -maxDistU) ||
          (p0Y > maxDistU && pEndY > maxDistU) || (p0Y < -maxDistU && pEndY < -maxDistU)) continue;

      bool isMajor = (ft == FEAT_MOTORWAY || ft == FEAT_PRIMARY || ft == FEAT_SECONDARY);
      int w = isMajor ? majorFillW : minorFillW;

      int sx0, sy0;
      projectTilePoint(p0X, p0Y, sx0, sy0);
      for (uint8_t k = 1; k < cnt; k++) {
        if (abs(pts[off + k].u - pts[off + k - 1].u) > 500 || abs(pts[off + k].v - pts[off + k - 1].v) > 500) {
          projectTilePoint(tileDeltaX + pts[off + k].u, tileDeltaY + pts[off + k].v, sx0, sy0);
          continue;
        }
        int sx1, sy1;
        projectTilePoint(tileDeltaX + pts[off + k].u, tileDeltaY + pts[off + k].v, sx1, sy1);
        clipAndDrawLine(sx0, sy0, sx1, sy1, roadFill, w);
        sx0 = sx1;
        sy0 = sy1;
      }
    }
  }
}

"""
    c = c[:idx_start] + new_render_map_tiles + c[idx_end:]

    # 3. Replace drawMapViewerApp, drawMapSearchApp, drawMapSelfLocApp
    apps_start = 'static void drawMapViewerApp() {'
    sensors_start = 'static void drawSensorsApp() {'
    assert apps_start in c, "Could not find drawMapViewerApp start"
    assert sensors_start in c, "Could not find drawSensorsApp start"

    idx_apps_start = c.find(apps_start)
    idx_sensors_start = c.find(sensors_start)

    new_apps = """static void drawMapViewerApp() {
  uint16_t terrainBg = darkTheme ? 0x18E3 : 0xF79D;
  display.fillRect(0, 28, 240, 262, terrainBg);

  const int clipX1 = 0, clipY1 = 28, clipX2 = 239, clipY2 = 289;
  const int cardCenterX = 120, cardCenterY = 158;

  // 4 Preset Zoom Levels:
  // Level 1: 0.15 (District, ~1.5 km across)
  // Level 2: 0.27 (Neighborhood, ~900 m across)
  // Level 3: 0.48 (Street View, ~500 m across)
  // Level 4: 0.85 (Max Zoom, ~280 m across)
  float scale = (mapViewerZoom == 1) ? 0.15f : (mapViewerZoom == 2) ? 0.27f : (mapViewerZoom == 3) ? 0.48f : 0.85f;

  double centerLat = mapViewerLat;
  double centerLon = mapViewerLon;

  float rotHeading = activityMapNorthUp ? 0.0f : s_fusedHeading;
  float markerHeading = activityMapNorthUp ? s_fusedHeading : 0.0f;
  float compassH = activityMapNorthUp ? 0.0f : fmodf(360.0f - s_fusedHeading + 360.0f, 360.0f);

  renderMapTiles(clipX1, clipY1, clipX2, clipY2, cardCenterX, cardCenterY, centerLat, centerLon, scale, rotHeading);

  double userLat = (ride.gpsFixed && isfinite(ride.lat) && ride.lat != 0.0) ? ride.lat : 22.5726;
  double userLon = (ride.gpsFixed && isfinite(ride.lon) && ride.lon != 0.0) ? ride.lon : 88.4258;
  bool mapPannedAway = (fabs(mapViewerLat - userLat) > 0.0001 || fabs(mapViewerLon - userLon) > 0.0001);

  float rad = radians(rotHeading);
  float cosA = cosf(rad);
  float sinA = sinf(rad);
  double latRad = centerLat * (PI / 180.0);

  // 1. Destination Pin and Top-Left Pill
  if (mapHasDest) {
    // Project destination pin relative to current map center
    double dDestLatM = (mapDestLat - centerLat) * 111320.0;
    double dDestLonM = (mapDestLon - centerLon) * (111320.0 * cos(latRad));
    float unrotDestX = (float)(dDestLonM * scale);
    float unrotDestY = -(float)(dDestLatM * scale);
    int pinScreenX = cardCenterX + (int)lroundf(unrotDestX * cosA + unrotDestY * sinA);
    int pinScreenY = cardCenterY + (int)lroundf(-unrotDestX * sinA + unrotDestY * cosA);

    if (pinScreenX >= -30 && pinScreenX <= 270 && pinScreenY >= 0 && pinScreenY <= 320) {
      display.drawBitmap(pinScreenX - 14, pinScreenY - 34, destPinMask28x35, 28, 35, 0xF9A4);
    }

    // Red Distance Pill at top-left (x=8, y=37, w=96, h=32, r=16)
    display.fillRoundRect(8, 37, 96, 32, 16, 0xF9A4);
    String distStr = "600m";
    if (ride.gpsFixed && isfinite(ride.lat) && ride.lat != 0.0) {
      double dLat = (mapDestLat - ride.lat) * (PI / 180.0);
      double dLon = (mapDestLon - ride.lon) * (PI / 180.0);
      double lat1 = ride.lat * (PI / 180.0);
      double lat2 = mapDestLat * (PI / 180.0);
      double a = sin(dLat / 2.0) * sin(dLat / 2.0) +
                 cos(lat1) * cos(lat2) * sin(dLon / 2.0) * sin(dLon / 2.0);
      double c = 2.0 * atan2(sqrt(a), sqrt(1.0 - a));
      float distM = (float)(6371000.0 * c);
      distStr = (distM < 1000.0f) ? (String((int)lroundf(distM)) + "m") : (String(distM / 1000.0f, 1) + "km");
    }
    centeredLabel(8, 45, 96, distStr, 2, 0xFFFF);
  } else if (mapPannedAway) {
    // Drop Pin Pill at top-left (x=8, y=37, w=96, h=32, r=16)
    display.fillRoundRect(8, 37, 96, 32, 16, 0xF9A4);
    centeredLabel(8, 48, 96, "Drop Pin", 1, 0xFFFF);
  }

  // 2. User self-location puck: projected relative to map center
  double dUserLatM = (userLat - centerLat) * 111320.0;
  double dUserLonM = (userLon - centerLon) * (111320.0 * cos(latRad));
  float unrotUserX = (float)(dUserLonM * scale);
  float unrotUserY = -(float)(dUserLatM * scale);
  int userScreenX = cardCenterX + (int)lroundf(unrotUserX * cosA + unrotUserY * sinA);
  int userScreenY = cardCenterY + (int)lroundf(-unrotUserX * sinA + unrotUserY * cosA);

  if (userScreenX >= -25 && userScreenX <= 265 && userScreenY >= 5 && userScreenY <= 315) {
    drawSelfLocPuck(display, userScreenX, userScreenY, markerHeading, 0.75f);
  }

  // 3. Floating Circular Controls (Consistent 8px gutter)
  // Top-Right: Zoom In [+] at (216, 51)
  display.fillCircle(216, 51, 15, uiCard());
  display.drawCircle(216, 51, 15, darkTheme ? 0x39E7 : 0xC618);
  display.drawFastHLine(211, 51, 11, uiFg());
  display.drawFastHLine(211, 52, 11, uiFg());
  display.drawFastVLine(216, 46, 11, uiFg());
  display.drawFastVLine(215, 46, 11, uiFg());

  // Top-Right: Zoom Out [-] at (216, 87)
  display.fillCircle(216, 87, 15, uiCard());
  display.drawCircle(216, 87, 15, darkTheme ? 0x39E7 : 0xC618);
  display.drawFastHLine(211, 87, 11, uiFg());
  display.drawFastHLine(211, 88, 11, uiFg());

  // Top-Right: Compass Button at (216, 123)
  drawCompassCoin(display, 216, 123, compassH);

  // Bottom-Left: Search Button at (24, 267)
  display.fillCircle(24, 267, 15, uiCard());
  display.drawCircle(24, 267, 15, darkTheme ? 0x39E7 : 0xC618);
  display.drawBitmap(16, 259, searchIconMask16x16, 16, 16, 0xB2B2);

  // Bottom-Right: Snap to my location at (216, 267)
  display.fillCircle(216, 267, 15, 0x335F);
  display.drawCircle(216, 267, 15, 0x541F);
  drawVectorReticle(display, 216, 267, 0xFFFF);

  display.fillRect(0, 290, 240, 30, uiBg());
  drawGlobalNav();
}

static void drawMapSearchApp() {
  statusBar();

  // Top display capsule (x=8, y=37, w=224, h=54, r=27)
  display.fillRoundRect(8, 37, 224, 54, 27, uiCard());
  display.drawRoundRect(8, 37, 224, 54, 27, darkTheme ? 0x2945 : 0xD6BA);

  String fieldLabel = (mapSearchField == 0) ? "LAT: " : "LON: ";
  String& fieldVal = (mapSearchField == 0) ? mapSearchLat : mapSearchLon;

  label(24, 55, fieldLabel, 2, uiMuted());
  label(24 + textWidth(fieldLabel, 2), 55, fieldVal, 2, 0xFFFF);

  // Blue Snap to my location circular button at (202, 64), radius 15
  display.fillCircle(202, 64, 15, 0x335F);
  display.drawCircle(202, 64, 15, 0x541F);
  drawVectorReticle(display, 202, 64, 0xFFFF);

  // Keypad Row 1 (y=101, h=54, r=27)
  display.fillRoundRect(8, 101, 224, 54, 27, uiCard());
  display.drawRoundRect(8, 101, 224, 54, 27, darkTheme ? 0x2945 : 0xD6BA);
  centeredLabel(8 + 0 * 56, 119, 56, "1", 2, uiFg());
  centeredLabel(8 + 1 * 56, 119, 56, "2", 2, uiFg());
  centeredLabel(8 + 2 * 56, 119, 56, "3", 2, uiFg());
  centeredLabel(8 + 3 * 56, 119, 56, "4", 2, uiFg());

  // Keypad Row 2 (y=163, h=54, r=27)
  display.fillRoundRect(8, 163, 224, 54, 27, uiCard());
  display.drawRoundRect(8, 163, 224, 54, 27, darkTheme ? 0x2945 : 0xD6BA);
  centeredLabel(8 + 0 * 56, 181, 56, "5", 2, uiFg());
  centeredLabel(8 + 1 * 56, 181, 56, "6", 2, uiFg());
  centeredLabel(8 + 2 * 56, 181, 56, "7", 2, uiFg());
  centeredLabel(8 + 3 * 56, 181, 56, "8", 2, uiFg());

  // Keypad Row 3 (y=225, h=54, r=27)
  display.fillRoundRect(8, 225, 224, 54, 27, uiCard());
  display.drawRoundRect(8, 225, 224, 54, 27, darkTheme ? 0x2945 : 0xD6BA);
  centeredLabel(8 + 0 * 56, 243, 56, "9", 2, uiFg());
  centeredLabel(8 + 1 * 56, 243, 56, "0", 2, uiFg());
  centeredLabel(8 + 2 * 56, 243, 56, ".", 2, uiFg());

  // Red Circular Backspace button at (200, 252), radius 22
  display.fillCircle(200, 252, 22, 0x8800);
  display.drawBitmap(192, 246, bkspArrowMask16x12, 16, 12, 0xFFFF);

  display.fillRect(0, 290, 240, 30, uiBg());
  drawGlobalNav();
}

static void drawMapSelfLocApp() {
  statusBar();

  // Top slender map window (x=8, y=37, w=224, h=118, r=16)
  uint16_t terrainBg = darkTheme ? 0x18E3 : 0xF79D;
  display.fillRoundRect(8, 37, 224, 118, 16, terrainBg);

  const int clipX1 = 9, clipY1 = 38, clipX2 = 231, clipY2 = 153;
  const int cardCenterX = 120, cardCenterY = 96;

  float scale = 0.48f; // Street View scale for slender preview

  if (mapDetailsTarget == 1) {
    // Dropped Pin Details
    double centerLat = mapDestLat;
    double centerLon = mapDestLon;
    renderMapTiles(clipX1, clipY1, clipX2, clipY2, cardCenterX, cardCenterY, centerLat, centerLon, scale, 0.0f);
    // Red destination pin at center of slender preview window
    display.drawBitmap(cardCenterX - 14, cardCenterY - 34, destPinMask28x35, 28, 35, 0xF9A4);

    // Clean corner triangles and rounded border for slender window
    display.fillTriangle(8, 37, 24, 37, 8, 53, uiBg());
    display.fillTriangle(231, 37, 215, 37, 231, 53, uiBg());
    display.fillTriangle(8, 154, 24, 154, 8, 138, uiBg());
    display.fillTriangle(231, 154, 215, 154, 231, 138, uiBg());
    display.drawRoundRect(8, 37, 224, 118, 16, darkTheme ? 0x39E7 : 0xC618);

    // Middle capsule: LAT (x=8, y=163, w=224, h=54, r=27)
    display.fillRoundRect(8, 163, 224, 54, 27, uiCard());
    display.drawRoundRect(8, 163, 224, 54, 27, darkTheme ? 0x2945 : 0xD6BA);
    String latValStr = String(mapDestLat, 4);
    String latFull = "LAT: " + latValStr;
    int latW = textWidth(latFull, 2);
    int startX = (240 - latW) / 2;
    label(startX, 181, "LAT: ", 2, uiMuted());
    label(startX + textWidth("LAT: ", 2), 181, latValStr, 2, 0xFFFF);

    // Bottom capsule: LON (x=8, y=225, w=224, h=54, r=27)
    display.fillRoundRect(8, 225, 224, 54, 27, uiCard());
    display.drawRoundRect(8, 225, 224, 54, 27, darkTheme ? 0x2945 : 0xD6BA);
    String lonValStr = String(mapDestLon, 4);
    String lonFull = "LON: " + lonValStr;
    int lonW = textWidth(lonFull, 2);
    int startX2 = (240 - lonW) / 2;
    label(startX2, 243, "LON: ", 2, uiMuted());
    label(startX2 + textWidth("LON: ", 2), 243, lonValStr, 2, 0xFFFF);
  } else {
    // User Self-Location Details
    double centerLat = (ride.gpsFixed && ride.lat != 0.0) ? ride.lat : 22.5726;
    double centerLon = (ride.gpsFixed && ride.lon != 0.0) ? ride.lon : 88.4258;
    float markerHeading = activityMapNorthUp ? s_fusedHeading : 0.0f;
    float rotHeading = activityMapNorthUp ? 0.0f : s_fusedHeading;

    renderMapTiles(clipX1, clipY1, clipX2, clipY2, cardCenterX, cardCenterY, centerLat, centerLon, scale, rotHeading);

    // Self location puck at center
    drawSelfLocPuck(display, cardCenterX, cardCenterY, markerHeading, 0.75f);

    // Clean corner triangles and rounded border for slender window
    display.fillTriangle(8, 37, 24, 37, 8, 53, uiBg());
    display.fillTriangle(231, 37, 215, 37, 231, 53, uiBg());
    display.fillTriangle(8, 154, 24, 154, 8, 138, uiBg());
    display.fillTriangle(231, 154, 215, 154, 231, 138, uiBg());
    display.drawRoundRect(8, 37, 224, 118, 16, darkTheme ? 0x39E7 : 0xC618);

    // Middle capsule: LAT (x=8, y=163, w=224, h=54, r=27)
    display.fillRoundRect(8, 163, 224, 54, 27, uiCard());
    display.drawRoundRect(8, 163, 224, 54, 27, darkTheme ? 0x2945 : 0xD6BA);
    String latValStr = (ride.gpsFixed && ride.lat != 0.0) ? String(ride.lat, 4) : "22.5726";
    String latFull = "LAT: " + latValStr;
    int latW = textWidth(latFull, 2);
    int startX = (240 - latW) / 2;
    label(startX, 181, "LAT: ", 2, uiMuted());
    label(startX + textWidth("LAT: ", 2), 181, latValStr, 2, 0xFFFF);

    // Bottom capsule: LON (x=8, y=225, w=224, h=54, r=27)
    display.fillRoundRect(8, 225, 224, 54, 27, uiCard());
    display.drawRoundRect(8, 225, 224, 54, 27, darkTheme ? 0x2945 : 0xD6BA);
    String lonValStr = (ride.gpsFixed && ride.lon != 0.0) ? String(ride.lon, 4) : "22.5726";
    String lonFull = "LON: " + lonValStr;
    int lonW = textWidth(lonFull, 2);
    int startX2 = (240 - lonW) / 2;
    label(startX2, 243, "LON: ", 2, uiMuted());
    label(startX2 + textWidth("LON: ", 2), 243, lonValStr, 2, 0xFFFF);
  }

  display.fillRect(0, 290, 240, 30, uiBg());
  drawGlobalNav();
}

"""
    c = c[:idx_apps_start] + new_apps + c[idx_sensors_start:]

    # 4. Update quickTap for HOME_MAPS and HOME_MAP_SEARCH
    tap_maps_start = '    if(homePage==HOME_MAPS){'
    tap_sensors_start = '    if (homePage == HOME_SENSORS) {'
    assert tap_maps_start in c, "Could not find tap_maps_start"
    assert tap_sensors_start in c, "Could not find tap_sensors_start"

    idx_tap_start = c.find(tap_maps_start)
    idx_tap_sensors = c.find(tap_sensors_start)

    new_tap = """    if(homePage==HOME_MAPS){
      if (mapSelfLocOpen) {
        return;
      }
      // Zoom in [+] (center 216, 51, radius 19)
      if ((x - 216)*(x - 216) + (y - 51)*(y - 51) <= 361) {
        if (mapViewerZoom < 4) { mapViewerZoom++; uiRevision++; }
        return;
      }
      // Zoom out [-] (center 216, 87, radius 19)
      if ((x - 216)*(x - 216) + (y - 87)*(y - 87) <= 361) {
        if (mapViewerZoom > 1) { mapViewerZoom--; uiRevision++; }
        return;
      }
      // Compass button (center 216, 123, radius 19)
      if ((x - 216)*(x - 216) + (y - 123)*(y - 123) <= 361) {
        activityMapNorthUp = !activityMapNorthUp;
        saveMapNorthUpPref();
        uiRevision++;
        return;
      }
      // Snap to my location (center 216, 267, radius 19)
      if ((x - 216)*(x - 216) + (y - 267)*(y - 267) <= 361) {
        if (ride.gpsFixed && isfinite(ride.lat) && isfinite(ride.lon) && ride.lat != 0.0) {
          mapViewerLat = ride.lat;
          mapViewerLon = ride.lon;
        } else {
          mapViewerLat = 22.5726;
          mapViewerLon = 88.4258;
        }
        g_mapCache.updatePosition(mapViewerLat, mapViewerLon);
        uiRevision++;
        return;
      }
      // Search button (center 24, 267, radius 19)
      if ((x - 24)*(x - 24) + (y - 267)*(y - 267) <= 361) {
        mapSearchField = 0;
        if (mapSearchLat.length() == 0) {
          mapSearchLat = (ride.gpsFixed && ride.lat != 0.0) ? String(ride.lat, 4) : "22.5726";
        }
        if (mapSearchLon.length() == 0) {
          mapSearchLon = (ride.gpsFixed && ride.lon != 0.0) ? String(ride.lon, 4) : "22.5726";
        }
        homePage = HOME_MAP_SEARCH;
        uiRevision++;
        return;
      }
      // Top-Left Pill: "Drop Pin" (when panned) OR Red Distance Pill (when destination dropped)
      double userLat = (ride.gpsFixed && isfinite(ride.lat) && ride.lat != 0.0) ? ride.lat : 22.5726;
      double userLon = (ride.gpsFixed && isfinite(ride.lon) && ride.lon != 0.0) ? ride.lon : 88.4258;
      bool mapPannedAway = (fabs(mapViewerLat - userLat) > 0.0001 || fabs(mapViewerLon - userLon) > 0.0001);

      if (x >= 6 && x <= 110 && y >= 32 && y <= 72) {
        if (mapHasDest) {
          // Tap red distance pill -> Open dropped pin coordinate details!
          mapDetailsTarget = 1;
          mapSelfLocOpen = true;
          uiRevision++;
          return;
        } else if (mapPannedAway) {
          // Tap "Drop Pin" pill -> Drop red pin at center of viewport!
          mapDestLat = mapViewerLat;
          mapDestLon = mapViewerLon;
          mapHasDest = true;
          uiRevision++;
          return;
        }
      }

      // Tapping Self-Location Puck opens Screen 5 (Self-Location Details View)
      float scale = (mapViewerZoom == 1) ? 0.15f : (mapViewerZoom == 2) ? 0.27f : (mapViewerZoom == 3) ? 0.48f : 0.85f;
      float rotHeading = activityMapNorthUp ? 0.0f : s_fusedHeading;
      float rad = radians(rotHeading);
      float cosA = cosf(rad);
      float sinA = sinf(rad);
      double latRad = mapViewerLat * (PI / 180.0);
      double dUserLatM = (userLat - mapViewerLat) * 111320.0;
      double dUserLonM = (userLon - mapViewerLon) * (111320.0 * cos(latRad));
      float unrotUserX = (float)(dUserLonM * scale);
      float unrotUserY = -(float)(dUserLatM * scale);
      int userScreenX = 120 + (int)lroundf(unrotUserX * cosA + unrotUserY * sinA);
      int userScreenY = 158 + (int)lroundf(-unrotUserX * sinA + unrotUserY * cosA);

      if ((x - userScreenX)*(x - userScreenX) + (y - userScreenY)*(y - userScreenY) <= 484) { // radius 22
        mapDetailsTarget = 0;
        mapSelfLocOpen = true;
        uiRevision++;
        return;
      }
      return;
    }
    if(homePage==HOME_MAP_SEARCH){
      // Top card Snap button (center 202, 64, radius 19)
      if ((x - 202)*(x - 202) + (y - 64)*(y - 64) <= 361) {
        if (mapSearchField == 0) {
          mapSearchLat = (ride.gpsFixed && ride.lat != 0.0) ? String(ride.lat, 4) : "22.5726";
        } else {
          mapSearchLon = (ride.gpsFixed && ride.lon != 0.0) ? String(ride.lon, 4) : "22.5726";
        }
        uiRevision++;
        return;
      }

      String& target = (mapSearchField == 0) ? mapSearchLat : mapSearchLon;

      // Keypad Row 1 (y=101..156): 1, 2, 3, 4
      if (y >= 101 && y <= 156 && x >= 8 && x <= 232) {
        int col = constrain((x - 8) / 56, 0, 3);
        const char* r1Keys[4] = {"1", "2", "3", "4"};
        if (target.length() < 10) target += r1Keys[col];
        uiRevision++;
        return;
      }

      // Keypad Row 2 (y=163..218): 5, 6, 7, 8
      if (y >= 163 && y <= 218 && x >= 8 && x <= 232) {
        int col = constrain((x - 8) / 56, 0, 3);
        const char* r2Keys[4] = {"5", "6", "7", "8"};
        if (target.length() < 10) target += r2Keys[col];
        uiRevision++;
        return;
      }

      // Keypad Row 3 (y=225..280): 9, 0, ., and BKSP
      if (y >= 225 && y <= 280 && x >= 8 && x <= 232) {
        int col = constrain((x - 8) / 56, 0, 3);
        if (col == 3 || ((x - 200)*(x - 200) + (y - 252)*(y - 252) <= 576)) {
          if (target.length() > 0) target.remove(target.length() - 1);
          uiRevision++;
          return;
        } else if (col == 0) {
          if (target.length() < 10) target += "9";
          uiRevision++;
          return;
        } else if (col == 1) {
          if (target.length() < 10) target += "0";
          uiRevision++;
          return;
        } else if (col == 2) {
          if (target.indexOf('.') < 0 && target.length() < 10) target += ".";
          uiRevision++;
          return;
        }
      }
      return;
    }
"""
    c = c[:idx_tap_start] + new_tap + c[idx_tap_sensors:]

    # 5. Update quickDrag touch pan logic
    pan_logic_old = """      } else if(welcomeOpen && !quickOpen && homePage == HOME_MAPS){
        if (mapPanGesture) {
          float scale = (mapViewerZoom == 1) ? 0.15f : (mapViewerZoom == 2) ? 0.27f : (mapViewerZoom == 3) ? 0.48f : 0.85f;
          double co = cos(radians(startPanLat));
          double dXm = (x - startX) / max(0.0001f, scale);
          double dYm = (y - startY) / max(0.0001f, scale);
          mapViewerLon = startPanLon - (dXm / max(0.0001, co * 111320.0));
          mapViewerLat = startPanLat + (dYm / 111320.0);
          g_mapCache.updatePosition(mapViewerLat, mapViewerLon);
          uiRevision++;
        }
      }"""
    pan_logic_new = """      } else if(welcomeOpen && !quickOpen && homePage == HOME_MAPS){
        if (mapPanGesture) {
          float scale = (mapViewerZoom == 1) ? 0.15f : (mapViewerZoom == 2) ? 0.27f : (mapViewerZoom == 3) ? 0.48f : 0.85f;
          float rotHeading = activityMapNorthUp ? 0.0f : s_fusedHeading;
          float rad = radians(rotHeading);
          float cosA = cosf(rad);
          float sinA = sinf(rad);
          float dXs = (float)(x - startX);
          float dYs = (float)(y - startY);
          float dX_unrot = dXs * cosA - dYs * sinA;
          float dY_unrot = dXs * sinA + dYs * cosA;
          double co = cos(radians(startPanLat));
          double dXm = dX_unrot / max(0.0001f, scale);
          double dYm = dY_unrot / max(0.0001f, scale);
          mapViewerLon = startPanLon - (dXm / max(0.0001, co * 111320.0));
          mapViewerLat = startPanLat + (dYm / 111320.0);
          g_mapCache.updatePosition(mapViewerLat, mapViewerLon);
          uiRevision++;
        }
      }"""
    assert pan_logic_old in c, "Could not find pan_logic_old"
    c = c.replace(pan_logic_old, pan_logic_new)

    # 6. Update inButtons hitbox in touch start
    in_buttons_old = """    } else if(welcomeOpen && !quickOpen && homePage == HOME_MAPS && y >= 28 && y < 290){
      rootGesture=true;moved=false;startX=endX=x;startY=endY=y;
      sliderGesture=false;
      bool inButtons = mapSelfLocOpen || (x >= 180 && y <= 155) || (x <= 60 && y >= 240) || (x >= 180 && y >= 240);
      mapPanGesture = !inButtons;
      if (mapPanGesture) {
        startPanLat = mapViewerLat;
        startPanLon = mapViewerLon;
      }"""
    in_buttons_new = """    } else if(welcomeOpen && !quickOpen && homePage == HOME_MAPS && y >= 28 && y < 290){
      rootGesture=true;moved=false;startX=endX=x;startY=endY=y;
      sliderGesture=false;
      double userLat = (ride.gpsFixed && isfinite(ride.lat) && ride.lat != 0.0) ? ride.lat : 22.5726;
      double userLon = (ride.gpsFixed && isfinite(ride.lon) && ride.lon != 0.0) ? ride.lon : 88.4258;
      bool mapPannedAway = (fabs(mapViewerLat - userLat) > 0.0001 || fabs(mapViewerLon - userLon) > 0.0001);
      bool inButtons = mapSelfLocOpen || (x >= 195 && y <= 145) || (x <= 45 && y >= 245) || (x >= 195 && y >= 245) || (x <= 110 && y >= 32 && y <= 72 && (mapHasDest || mapPannedAway));
      mapPanGesture = !inButtons;
      if (mapPanGesture) {
        startPanLat = mapViewerLat;
        startPanLon = mapViewerLon;
      }"""
    assert in_buttons_old in c, "Could not find in_buttons_old"
    c = c.replace(in_buttons_old, in_buttons_new)

    with open(path, 'w', encoding='utf-8') as f:
        f.write(c)
    print("Updated quick_settings.h:", path)

for p in ['firmware/src/quick_settings.h', 'schematikIO-Export/src/quick_settings.h']:
    update_quick_settings(p)
