import re

def update_quick_settings(filepath):
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read()

    # 1. Map state variables
    old_vars = """static double mapViewerLat = 22.594637;
static double mapViewerLon = 88.425853;
static int mapViewerZoom = 2; // 1..4
static String mapSearchLat = "22.5946";
static String mapSearchLon = "88.4258";
static int mapSearchField = 0; // 0 for LAT, 1 for LON"""

    new_vars = """static double mapViewerLat = 22.594637;
static double mapViewerLon = 88.425853;
static int mapViewerZoom = 2; // 1..4
static String mapSearchLat = "22.5726";
static String mapSearchLon = "22.5726";
static int mapSearchField = 0; // 0 for LAT, 1 for LON
static bool mapHasDest = false;
static double mapDestLat = 22.5726;
static double mapDestLon = 22.5726;
static bool mapSelfLocOpen = false;"""

    if old_vars in content:
        content = content.replace(old_vars, new_vars)
        print("Updated map state variables.")
    else:
        raise Exception("old_vars not found!")

    # 2. Extract renderMapTiles and replace drawMapViewerApp and drawMapSearchApp
    start_str = "static void drawMapViewerApp() {"
    end_str = "static void drawSensorsApp() {"

    idx_start = content.find(start_str)
    idx_end = content.find(end_str)
    if idx_start < 0 or idx_end < 0:
        raise Exception("drawMapViewerApp or drawSensorsApp not found!")

    new_map_code = """// Shared vector tile renderer for full-screen and slender card viewports
static void renderMapTiles(int clipX1, int clipY1, int clipX2, int clipY2, int cardCenterX, int cardCenterY, double centerLat, double centerLon, float scale) {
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

  int maxDxU = (int)(((clipX2 - clipX1) / 2.0f + 10.0f) / pxPerUnit) + 120;
  int maxDyU = (int)(((clipY2 - clipY1) / 2.0f + 10.0f) / pxPerUnit) + 120;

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
      if ((p0X > maxDxU && pEndX > maxDxU) || (p0X < -maxDxU && pEndX < -maxDxU) ||
          (p0Y > maxDyU && pEndY > maxDyU) || (p0Y < -maxDyU && pEndY < -maxDyU)) continue;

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
        s_viewerPolyX[k] = cardCenterX + (int)((tileDeltaX + pts[off + k].u) * pxPerUnit);
        s_viewerPolyY[k] = cardCenterY + (int)((tileDeltaY + pts[off + k].v) * pxPerUnit);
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
      if ((p0X > maxDxU && pEndX > maxDxU) || (p0X < -maxDxU && pEndX < -maxDxU) ||
          (p0Y > maxDyU && pEndY > maxDyU) || (p0Y < -maxDyU && pEndY < -maxDyU)) continue;

      bool isMajor = (ft == FEAT_MOTORWAY || ft == FEAT_PRIMARY || ft == FEAT_SECONDARY);
      int w = isMajor ? majorCasingW : minorCasingW;

      int sx0 = cardCenterX + (int)(p0X * pxPerUnit);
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
      }
    }
  }

  // 2B. Road Inner Fills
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
      if ((p0X > maxDxU && pEndX > maxDxU) || (p0X < -maxDxU && pEndX < -maxDxU) ||
          (p0Y > maxDyU && pEndY > maxDyU) || (p0Y < -maxDyU && pEndY < -maxDyU)) continue;

      bool isMajor = (ft == FEAT_MOTORWAY || ft == FEAT_PRIMARY || ft == FEAT_SECONDARY);
      int w = isMajor ? majorFillW : minorFillW;

      int sx0 = cardCenterX + (int)(p0X * pxPerUnit);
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
      }
    }
  }
}

static void drawMapViewerApp() {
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

  renderMapTiles(clipX1, clipY1, clipX2, clipY2, cardCenterX, cardCenterY, centerLat, centerLon, scale);

  // If destination is active:
  if (mapHasDest) {
    // 1. Red Dropped Pin at center (tip anchored at cardCenterX, cardCenterY)
    display.drawBitmap(cardCenterX - 14, cardCenterY - 34, destPinMask28x35, 28, 35, 0xF9A4);

    // 2. Red Distance Pill at top-left (x=18, y=40, w=90, h=33, r=16)
    display.fillRoundRect(18, 40, 90, 33, 16, 0xF9A4);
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
    centeredLabel(18, 48, 90, distStr, 2, 0xFFFF);

    // 3. Simultaneously render user's live self-location puck if within view
    double latRad = centerLat * (PI / 180.0);
    double dLatM = (ride.lat - centerLat) * 111320.0;
    double dLonM = (ride.lon - centerLon) * (111320.0 * cos(latRad));
    int userScreenX = cardCenterX + (int)(dLonM * scale);
    int userScreenY = cardCenterY - (int)(dLatM * scale);

    if (ride.gpsFixed && isfinite(ride.lat) && ride.lat != 0.0) {
      if (userScreenX >= -20 && userScreenX <= 260 && userScreenY >= 10 && userScreenY <= 300) {
        drawSelfLocPuck(display, userScreenX, userScreenY, ride.heading, 0.55f);
      }
    } else {
      // Mock preview puck position from Figma Frame 402331
      drawSelfLocPuck(display, 153, 263, 280.0f, 0.55f);
    }
  } else {
    // Normal map mode (no destination): user puck at center
    drawSelfLocPuck(display, cardCenterX, cardCenterY, ride.heading, 0.55f);
  }

  // Floating Circular Controls
  // Top-Right: Zoom In [+] at (202, 59)
  display.fillCircle(202, 59, 15, uiCard());
  display.drawCircle(202, 59, 15, darkTheme ? 0x39E7 : 0xC618);
  display.drawFastHLine(197, 59, 11, uiFg());
  display.drawFastHLine(197, 60, 11, uiFg());
  display.drawFastVLine(202, 54, 11, uiFg());
  display.drawFastVLine(201, 54, 11, uiFg());

  // Top-Right: Zoom Out [-] at (202, 96)
  display.fillCircle(202, 96, 15, uiCard());
  display.drawCircle(202, 96, 15, darkTheme ? 0x39E7 : 0xC618);
  display.drawFastHLine(197, 96, 11, uiFg());
  display.drawFastHLine(197, 97, 11, uiFg());

  // Top-Right: Compass Button at (202, 131)
  display.fillCircle(202, 131, 14, 0xFFFF);
  display.drawCircle(202, 131, 14, 0xCE79);
  display.fillTriangle(202, 122, 197, 138, 202, 136, 0xF9A4);
  display.fillTriangle(202, 122, 207, 138, 202, 136, 0xF9A4);
  display.drawLine(202, 122, 202, 136, 0xF9A4);

  // Bottom-Left: Search Button at (38, 262)
  display.fillCircle(38, 262, 15, uiCard());
  display.drawCircle(38, 262, 15, darkTheme ? 0x39E7 : 0xC618);
  display.drawBitmap(30, 254, searchIconMask16x16, 16, 16, 0xB2B2);

  // Bottom-Right: Snap to my location at (202, 262)
  display.fillCircle(202, 262, 15, 0x335F);
  display.drawCircle(202, 262, 15, 0x541F);
  display.drawBitmap(193, 253, snapReticleMask18x18, 18, 18, 0xFFFF);

  display.fillRect(0, 290, 240, 30, uiBg());
  drawGlobalNav();
}

static void drawMapSearchApp() {
  statusBar();

  // Top display capsule (x=6, y=37, w=228, h=55, r=27)
  display.fillRoundRect(6, 37, 228, 55, 27, uiCard());
  display.drawRoundRect(6, 37, 228, 55, 27, darkTheme ? 0x2945 : 0xD6BA);

  String fieldLabel = (mapSearchField == 0) ? "LAT: " : "LON: ";
  String& fieldVal = (mapSearchField == 0) ? mapSearchLat : mapSearchLon;

  label(24, 55, fieldLabel, 2, uiMuted());
  label(24 + textWidth(fieldLabel, 2), 55, fieldVal, 2, 0xFFFF);

  // Blue Snap to my location circular button at (200, 64), radius 15
  display.fillCircle(200, 64, 15, 0x335F);
  display.drawCircle(200, 64, 15, 0x541F);
  display.drawBitmap(191, 55, snapReticleMask18x18, 18, 18, 0xFFFF);

  // Keypad Row 1 (y=101, h=55, r=27)
  display.fillRoundRect(6, 101, 228, 55, 27, uiCard());
  display.drawRoundRect(6, 101, 228, 55, 27, darkTheme ? 0x2945 : 0xD6BA);
  centeredLabel(6 + 0 * 57, 119, 57, "1", 2, uiFg());
  centeredLabel(6 + 1 * 57, 119, 57, "2", 2, uiFg());
  centeredLabel(6 + 2 * 57, 119, 57, "3", 2, uiFg());
  centeredLabel(6 + 3 * 57, 119, 57, "4", 2, uiFg());

  // Keypad Row 2 (y=166, h=55, r=27)
  display.fillRoundRect(6, 166, 228, 55, 27, uiCard());
  display.drawRoundRect(6, 166, 228, 55, 27, darkTheme ? 0x2945 : 0xD6BA);
  centeredLabel(6 + 0 * 57, 184, 57, "5", 2, uiFg());
  centeredLabel(6 + 1 * 57, 184, 57, "6", 2, uiFg());
  centeredLabel(6 + 2 * 57, 184, 57, "7", 2, uiFg());
  centeredLabel(6 + 3 * 57, 184, 57, "8", 2, uiFg());

  // Keypad Row 3 (y=230, h=55, r=27)
  display.fillRoundRect(6, 230, 228, 55, 27, uiCard());
  display.drawRoundRect(6, 230, 228, 55, 27, darkTheme ? 0x2945 : 0xD6BA);
  centeredLabel(6 + 0 * 57, 248, 57, "9", 2, uiFg());
  centeredLabel(6 + 1 * 57, 248, 57, "0", 2, uiFg());
  centeredLabel(6 + 2 * 57, 248, 57, ".", 2, uiFg());

  // Red Circular Backspace button at (200, 257), radius 22
  display.fillCircle(200, 257, 22, 0x8800);
  display.drawBitmap(192, 251, bkspArrowMask16x12, 16, 12, 0xFFFF);

  display.fillRect(0, 290, 240, 30, uiBg());
  drawGlobalNav();
}

static void drawMapSelfLocApp() {
  statusBar();

  // Top slender map window (x=6, y=38, w=228, h=118, r=16)
  uint16_t terrainBg = darkTheme ? 0x18E3 : 0xF79D;
  display.fillRoundRect(6, 38, 228, 118, 16, terrainBg);

  const int clipX1 = 7, clipY1 = 39, clipX2 = 233, clipY2 = 154;
  const int cardCenterX = 120, cardCenterY = 97;

  float scale = 0.48f; // Street View scale for slender preview
  double centerLat = (ride.gpsFixed && ride.lat != 0.0) ? ride.lat : 22.5726;
  double centerLon = (ride.gpsFixed && ride.lon != 0.0) ? ride.lon : 88.4258;

  renderMapTiles(clipX1, clipY1, clipX2, clipY2, cardCenterX, cardCenterY, centerLat, centerLon, scale);

  // Self location puck at center (120, 97)
  drawSelfLocPuck(display, cardCenterX, cardCenterY, ride.heading, 0.55f);

  // Clean corner triangles and rounded border for slender window
  display.fillTriangle(6, 38, 16, 38, 6, 48, uiBg());
  display.fillTriangle(233, 38, 223, 38, 233, 48, uiBg());
  display.fillTriangle(6, 155, 16, 155, 6, 145, uiBg());
  display.fillTriangle(233, 155, 223, 155, 233, 145, uiBg());
  display.drawRoundRect(6, 38, 228, 118, 16, darkTheme ? 0x39E7 : 0xC618);

  // Middle capsule: LAT (x=6, y=164, w=228, h=55, r=27)
  display.fillRoundRect(6, 164, 228, 55, 27, uiCard());
  display.drawRoundRect(6, 164, 228, 55, 27, darkTheme ? 0x2945 : 0xD6BA);
  String latValStr = (ride.gpsFixed && ride.lat != 0.0) ? String(ride.lat, 4) : "22.5726";
  String latFull = "LAT: " + latValStr;
  int latW = textWidth(latFull, 2);
  int startX = (240 - latW) / 2;
  label(startX, 182, "LAT: ", 2, uiMuted());
  label(startX + textWidth("LAT: ", 2), 182, latValStr, 2, 0xFFFF);

  // Bottom capsule: LON (x=6, y=228, w=228, h=55, r=27)
  display.fillRoundRect(6, 228, 228, 55, 27, uiCard());
  display.drawRoundRect(6, 228, 228, 55, 27, darkTheme ? 0x2945 : 0xD6BA);
  String lonValStr = (ride.gpsFixed && ride.lon != 0.0) ? String(ride.lon, 4) : "22.5726";
  String lonFull = "LON: " + lonValStr;
  int lonW = textWidth(lonFull, 2);
  int startX2 = (240 - lonW) / 2;
  label(startX2, 246, "LON: ", 2, uiMuted());
  label(startX2 + textWidth("LON: ", 2), 246, lonValStr, 2, 0xFFFF);

  display.fillRect(0, 290, 240, 30, uiBg());
  drawGlobalNav();
}\n\n"""

    content = content[:idx_start] + new_map_code + content[idx_end:]
    print("Replaced map draw routines.")

    # 3. Update drawApp map call (around line 1786)
    old_call = "}else if(homePage==HOME_MAPS){\n    drawMapViewerApp();"
    new_call = "}else if(homePage==HOME_MAPS){\n    if (mapSelfLocOpen) drawMapSelfLocApp(); else drawMapViewerApp();"
    if old_call in content:
        content = content.replace(old_call, new_call)
        print("Updated drawApp map call.")
    else:
        raise Exception("drawApp map call not found!")

    # 4. Update globalHasNext()
    old_has_next = "if(homePage==HOME_APPS) return false;"
    new_has_next = "if(homePage==HOME_MAP_SEARCH) return true;\n  if(homePage==HOME_APPS) return false;"
    if old_has_next in content:
        content = content.replace(old_has_next, new_has_next)
        print("Updated globalHasNext().")
    else:
        raise Exception("old_has_next not found!")

    # 5. Update globalNext()
    old_global_next = "static void globalNext(){\n  if(!globalHasNext())return;"
    new_global_next = """static void globalNext(){
  if(!globalHasNext())return;
  if(homePage == HOME_MAP_SEARCH) {
    if (mapSearchField == 0) {
      mapSearchField = 1;
      uiRevision++;
      return;
    } else {
      double lat = mapSearchLat.toDouble();
      double lon = mapSearchLon.toDouble();
      if (isfinite(lat) && isfinite(lon) && (lat != 0.0 || lon != 0.0)) {
        mapDestLat = lat;
        mapDestLon = lon;
        mapHasDest = true;
        mapViewerLat = lat;
        mapViewerLon = lon;
        g_mapCache.updatePosition(mapViewerLat, mapViewerLon);
      }
      homePage = HOME_MAPS;
      uiRevision++;
      return;
    }
  }"""
    if old_global_next in content:
        content = content.replace(old_global_next, new_global_next)
        print("Updated globalNext().")
    else:
        raise Exception("old_global_next not found!")

    # 6. Update globalBack()
    old_search_back = """    else if(homePage == HOME_MAP_SEARCH) {
      homePage = HOME_MAPS;
    }"""
    new_search_back = """    else if(homePage == HOME_MAP_SEARCH) {
      if (mapSearchField == 1) {
        mapSearchField = 0;
        uiRevision++;
        return;
      } else {
        homePage = HOME_MAPS;
        uiRevision++;
        return;
      }
    }"""
    if old_search_back in content:
        content = content.replace(old_search_back, new_search_back)
        print("Updated search globalBack().")
    else:
        raise Exception("old_search_back not found!")

    old_maps_back = """    else if(homePage == HOME_COMPASS || homePage == HOME_MAPS) {
      homePage = HOME_APPS;
    }"""
    new_maps_back = """    else if(homePage == HOME_COMPASS) {
      homePage = HOME_APPS;
    }
    else if(homePage == HOME_MAPS) {
      if (mapSelfLocOpen) {
        mapSelfLocOpen = false;
        uiRevision++;
        return;
      }
      if (mapHasDest) {
        mapHasDest = false;
        uiRevision++;
        return;
      }
      homePage = HOME_APPS;
      return;
    }"""
    if old_maps_back in content:
        content = content.replace(old_maps_back, new_maps_back)
        print("Updated maps globalBack().")
    else:
        raise Exception("old_maps_back not found!")

    # 7. Update quickTap touch handling
    # Find exact region between `if(homePage==HOME_COMPASS){\n      return;\n    }\n` and `    if (homePage == HOME_SENSORS) {`
    touch_anchor1 = "if(homePage==HOME_COMPASS){\n      return;\n    }\n"
    touch_anchor2 = "    if (homePage == HOME_SENSORS) {"

    p1 = content.find(touch_anchor1)
    p2 = content.find(touch_anchor2)
    if p1 < 0 or p2 < 0 or p2 <= p1:
        raise Exception("quickTap touch anchors not found!")

    new_quicktap_maps = """    if(homePage==HOME_MAPS){
      if (mapSelfLocOpen) {
        return;
      }
      // Zoom in [+] (center 202, 59, radius 18)
      if ((x - 202)*(x - 202) + (y - 59)*(y - 59) <= 324) {
        if (mapViewerZoom < 4) { mapViewerZoom++; uiRevision++; }
        return;
      }
      // Zoom out [-] (center 202, 96, radius 18)
      if ((x - 202)*(x - 202) + (y - 96)*(y - 96) <= 324) {
        if (mapViewerZoom > 1) { mapViewerZoom--; uiRevision++; }
        return;
      }
      // Compass button (center 202, 131, radius 18)
      if ((x - 202)*(x - 202) + (y - 131)*(y - 131) <= 324) {
        uiRevision++;
        return;
      }
      // Snap to my location (center 202, 262, radius 19)
      if ((x - 202)*(x - 202) + (y - 262)*(y - 262) <= 361) {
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
      // Search button (center 38, 262, radius 19)
      if ((x - 38)*(x - 38) + (y - 262)*(y - 262) <= 361) {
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
      // Tapping Self-Location Puck opens Screen 5 (Self-Location Details View)
      int puckX = 120, puckY = 158;
      if (mapHasDest) {
        float s = (mapViewerZoom == 1) ? 0.15f : (mapViewerZoom == 2) ? 0.27f : (mapViewerZoom == 3) ? 0.48f : 0.85f;
        double latRad = mapViewerLat * (PI / 180.0);
        double dLatM = (ride.lat - mapViewerLat) * 111320.0;
        double dLonM = (ride.lon - mapViewerLon) * (111320.0 * cos(latRad));
        if (ride.gpsFixed && isfinite(ride.lat) && ride.lat != 0.0) {
          puckX = 120 + (int)(dLonM * s);
          puckY = 158 - (int)(dLatM * s);
        } else {
          puckX = 153; puckY = 263;
        }
      }
      if ((x - puckX)*(x - puckX) + (y - puckY)*(y - puckY) <= 441) { // radius 21
        mapSelfLocOpen = true;
        uiRevision++;
        return;
      }
      return;
    }
    if(homePage==HOME_MAP_SEARCH){
      // Top card Snap button (center 200, 64, radius 19)
      if ((x - 200)*(x - 200) + (y - 64)*(y - 64) <= 361) {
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
      if (y >= 101 && y <= 156 && x >= 6 && x <= 234) {
        int col = constrain((x - 6) / 57, 0, 3);
        const char* r1Keys[4] = {"1", "2", "3", "4"};
        if (target.length() < 10) target += r1Keys[col];
        uiRevision++;
        return;
      }

      // Keypad Row 2 (y=166..221): 5, 6, 7, 8
      if (y >= 166 && y <= 221 && x >= 6 && x <= 234) {
        int col = constrain((x - 6) / 57, 0, 3);
        const char* r2Keys[4] = {"5", "6", "7", "8"};
        if (target.length() < 10) target += r2Keys[col];
        uiRevision++;
        return;
      }

      // Keypad Row 3 (y=230..285): 9, 0, ., and BKSP
      if (y >= 230 && y <= 285 && x >= 6 && x <= 234) {
        int col = constrain((x - 6) / 57, 0, 3);
        if (col == 3 || ((x - 200)*(x - 200) + (y - 257)*(y - 257) <= 576)) {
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
    }\n"""

    content = content[:p1 + len(touch_anchor1)] + new_quicktap_maps + content[p2:]
    print("Updated quickTap map touch handlers.")

    # 8. Drag gesture button exclusion
    old_drag = "bool inButtons = (x >= 8 && x <= 85 && y >= 34 && y <= 68) || (x >= 190 && y >= 34 && y <= 145);"
    new_drag = "bool inButtons = mapSelfLocOpen || (x >= 180 && y <= 155) || (x <= 60 && y >= 240) || (x >= 180 && y >= 240);"
    if old_drag in content:
        content = content.replace(old_drag, new_drag)
        print("Updated drag gesture detection.")
    else:
        raise Exception("old_drag not found!")

    with open(filepath, 'w', encoding='utf-8', newline='\r\n') as f:
        f.write(content)
    print(f"Successfully updated {filepath}!")

update_quick_settings('firmware/src/quick_settings.h')
update_quick_settings('schematikIO-Export/src/quick_settings.h')
