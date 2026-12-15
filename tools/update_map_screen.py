import sys

with open('firmware/src/firmware.cpp', 'r', encoding='utf-8', newline='') as f:
    text = f.read()

start_marker = 'static void drawMapScreen() {'
end_marker = 'static void drawActivityControlsScreen() {'

idx_start = text.find(start_marker)
idx_end = text.find(end_marker)

assert idx_start != -1, 'Start marker not found'
assert idx_end != -1, 'End marker not found'

new_code = '''static void drawMapScreen() {
  statusBar();

  // Outer Map Viewport Card (Frame 8)
  const int cardX = 6, cardY = 30, cardW = 228, cardH = 190, cardR = 16;
  const uint16_t terrainBg = darkTheme ? 0x18E3 : 0xF79D;
  const uint16_t mapBorder = darkTheme ? 0x2945 : 0xD69A;
  display.fillRoundRect(cardX, cardY, cardW, cardH, cardR, terrainBg);
  display.drawRoundRect(cardX, cardY, cardW, cardH, cardR, mapBorder);

  // Clipping bounds inside the card
  const int clipX1 = cardX + 2;
  const int clipY1 = cardY + 2;
  const int clipX2 = cardX + cardW - 3;
  const int clipY2 = cardY + cardH - 3;

  // Center pin location on display
  const int cardCenterX = 120, cardCenterY = 125;

  double centerLat = (ride.gpsFixed && isfinite(ride.lat) && ride.lat != 0.0) ? ride.lat : (routeLen > 0 ? route[0].lat : 22.594637);
  double centerLon = (ride.gpsFixed && isfinite(ride.lon) && ride.lon != 0.0) ? ride.lon : (routeLen > 0 ? route[0].lon : 88.425853);

  // Dynamic LRU 3x3 sliding window in PSRAM: load neighbouring chunks, automatically unload out-of-range chunks
  g_mapCache.updatePosition(centerLat, centerLon);

  // Fixed Max Zoom Level 4 for maximum performance, zero lag, and crisp street detail
  const float scale = 0.85f;

  int centerTX, centerTY;
  float cfx, cfy;
  MapTileCache::latLonToTile(centerLat, centerLon, centerTX, centerTY, cfx, cfy);
  int centerU = (int)lround(cfx * 4096.0f);
  int centerV = (int)lround(cfy * 4096.0f);

  double latRad = centerLat * (PI / 180.0);
  float metersPerUnit = (float)((40075016.686 * cos(latRad) / 16384.0) / 4096.0);
  float pxPerUnit = metersPerUnit * scale;

  int maxDxU = (int)(130.0f / pxPerUnit) + 120;
  int maxDyU = (int)(120.0f / pxPerUnit) + 120;

  static int s_mapPolyX[256];
  static int s_mapPolyY[256];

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
        if (width <= 1) {
          display.drawLine(x0, y0, x1, y1, color);
        } else {
          int dx = abs(x1 - x0);
          int dy = abs(y1 - y0);
          int h = width / 2;
          if (dx >= dy) {
            for (int k = -h; k <= width - 1 - h; k++) {
              display.drawLine(x0, y0 + k, x1, y1 + k, color);
            }
          } else {
            for (int k = -h; k <= width - 1 - h; k++) {
              display.drawLine(x0 + k, y0, x1 + k, y1, color);
            }
          }
          if (width >= 3) {
            display.fillCircle(x0, y0, h, color);
            display.fillCircle(x1, y1, h, color);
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
          x = (y1 != y0) ? (y0 + (int)((int64_t)(y1 - y0) * (clipX2 - x0) / (x1 - x0))) : y0;
          x = clipX2;
        } else {
          x = (y1 != y0) ? (y0 + (int)((int64_t)(y1 - y0) * (clipX1 - x0) / (x1 - x0))) : y0;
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
        s_mapPolyX[k] = cardCenterX + (int)((tileDeltaX + pts[off + k].u) * pxPerUnit);
        s_mapPolyY[k] = cardCenterY + (int)((tileDeltaY + pts[off + k].v) * pxPerUnit);
      }
      if (ft == FEAT_PARK || isClosed) {
        uint16_t fCol = (ft == FEAT_PARK) ? parkFill : waterFill;
        uint16_t bCol = (ft == FEAT_PARK) ? parkBorder : waterBorder;
        fillPolygon(s_mapPolyX, s_mapPolyY, cnt, fCol, clipX1, clipY1, clipX2, clipY2);
        for (uint8_t k = 1; k < cnt; k++) {
          clipAndDrawLine(s_mapPolyX[k - 1], s_mapPolyY[k - 1], s_mapPolyX[k], s_mapPolyY[k], bCol, 1);
        }
      } else {
        for (uint8_t k = 1; k < cnt; k++) {
          clipAndDrawLine(s_mapPolyX[k - 1], s_mapPolyY[k - 1], s_mapPolyX[k], s_mapPolyY[k], waterFill, 3);
        }
      }
    }
  }

  // PASS 2: Road Casings (seamless junction outlines)
  const int minorCasingW = 5, minorFillW = 3;
  const int majorCasingW = 7, majorFillW = 5;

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

  // PASS 3: Road Inner Fills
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

  // Fast Lat/Lon to pixel projection helper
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
  };

  const uint16_t stravaOrange = 0xFA40; // Vibrant Strava Orange (#FC5200)
  bool isNavigating = (nav.hasDestination || routeLen > 1);

  if (isNavigating && routeLen > 1) {
    int sx0, sy0;
    projectLatLon(route[0].lat, route[0].lon, sx0, sy0);
    for (int i = 1; i < routeLen; i++) {
      int sx1, sy1;
      projectLatLon(route[i].lat, route[i].lon, sx1, sy1);
      clipAndDrawLine(sx0, sy0, sx1, sy1, stravaOrange, 3);
      sx0 = sx1;
      sy0 = sy1;
    }
    int sx, sy, ex, ey;
    projectLatLon(route[0].lat, route[0].lon, sx, sy);
    projectLatLon(route[routeLen - 1].lat, route[routeLen - 1].lon, ex, ey);
    if (sx >= clipX1 - 10 && sx <= clipX2 + 10 && sy >= clipY1 - 10 && sy <= clipY2 + 10) drawStartNodeIcon(display, sx - 10, sy - 10);
    if (ex >= clipX1 - 10 && ex <= clipX2 + 10 && ey >= clipY1 - 10 && ey <= clipY2 + 10) drawFinishNodeIcon(display, ex - 10, ey - 10);
  } else {
    // If NOT navigating: livestream recorded breadcrumbs behind rider in Strava Orange (#FC5200)
    if (trackLen > 0) {
      int tx0, ty0;
      projectLatLon(track[0].lat, track[0].lon, tx0, ty0);
      for (int i = 1; i < trackLen; i++) {
        int tx1, ty1;
        projectLatLon(track[i].lat, track[i].lon, tx1, ty1);
        clipAndDrawLine(tx0, ty0, tx1, ty1, stravaOrange, 3);
        tx0 = tx1;
        ty0 = ty1;
      }
      if (ride.gpsFixed && isfinite(ride.lat) && ride.lat != 0.0) {
        int cx1, cy1;
        projectLatLon(ride.lat, ride.lon, cx1, cy1);
        clipAndDrawLine(tx0, ty0, cx1, cy1, stravaOrange, 3);
      }
    }
  }

  // Center Navigation Pin (Frame 8: Blue Circle with Crisp White Heading Chevron)
  display.fillCircle(cardCenterX, cardCenterY, 14, 0x2CD9);
  display.drawCircle(cardCenterX, cardCenterY, 14, 0xFFFF);
  float dirH = (ride.speedKmh > 1.0f) ? (float)ride.heading : ((compass.ready && isfinite(compass.heading)) ? compass.heading : (float)ride.heading);
  float dirRad = radians(dirH);
  float fx = sinf(dirRad), fy = -cosf(dirRad);
  float px = -fy, py = fx;
  int tipX = cardCenterX + (int)lround(7.5f * fx);
  int tipY = cardCenterY + (int)lround(7.5f * fy);
  int lX   = cardCenterX - (int)lround(6.0f * fx - 5.0f * px);
  int lY   = cardCenterY - (int)lround(6.0f * fy - 5.0f * py);
  int rX   = cardCenterX - (int)lround(6.0f * fx + 5.0f * px);
  int rY   = cardCenterY - (int)lround(6.0f * fy + 5.0f * py);
  int nX   = cardCenterX - (int)lround(3.0f * fx);
  int nY   = cardCenterY - (int)lround(3.0f * fy);
  display.fillTriangle(tipX, tipY, lX, lY, nX, nY, 0xFFFF);
  display.fillTriangle(tipX, tipY, rX, rY, nX, nY, 0xFFFF);

  // Top-Right Floating Compass Coin (Frame 8)
  float compassH = (compass.ready && isfinite(compass.heading)) ? compass.heading : (ride.gpsFixed ? (float)ride.heading : 0.0f);
  drawCompassCoin(display, 202, 54, compassH);

  // Re-stroke map border around viewport card
  display.drawRoundRect(cardX, cardY, cardW, cardH, cardR, mapBorder);

  // Bottom Split HUD (Frame 8: SPEED & DISTANCE dual cards)
  const int hudY = 226, hudH = 60;

  // Left Card: SPEED
  card(6, hudY, 111, hudH, uiCard());
  display.drawRoundRect(6, hudY, 111, hudH, 10, darkTheme ? 0x2945 : 0xD6BA);
  float curSpeed = speedAvailable() ? ride.speedKmh : 0.0f;
  if (curSpeed < 0.1f) curSpeed = 0.0f;
  String spdStr = String(curSpeed, 1);
  int spdW = textWidth(spdStr, 3);
  int spdStartX = 14;
  label(spdStartX, hudY + 8, spdStr, 3, uiFg());
  label(spdStartX + spdW + 3, hudY + 16, "KM/H", 0, uiMuted());
  centeredLabel(6, hudY + 42, 111, "SPEED", 1, uiMuted());

  // Right Card: DISTANCE
  card(123, hudY, 111, hudH, uiCard());
  display.drawRoundRect(123, hudY, 111, hudH, 10, darkTheme ? 0x2945 : 0xD6BA);
  String distStr = (ride.distanceKm >= 10.0f) ? (String(ride.distanceKm, 1) + "km") :
                   (ride.distanceKm >= 1.0f)  ? (String(ride.distanceKm, 1) + "km") :
                   (ride.distanceKm > 0.01f)  ? (String((int)(ride.distanceKm * 1000.0f)) + "m") : "0.0km";
  centeredLabel(123, hudY + 8, 111, distStr, 3, uiFg());
  centeredLabel(123, hudY + 42, 111, "DISTANCE", 1, uiMuted());
}

'''

new_text = text[:idx_start] + new_code + text[idx_end:]

with open('firmware/src/firmware.cpp', 'w', encoding='utf-8', newline='') as f:
    f.write(new_text)
print('Successfully updated drawMapScreen in firmware.cpp!')
