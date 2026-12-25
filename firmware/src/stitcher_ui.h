#pragma once
// UI screens and touch handlers for the on-device Activity Stitcher app.

static inline uint16_t stitchSegColor(int segIdx) {
  static const uint16_t kDark[4]  = {0xFA80, 0x475F, 0x2EC8, 0xF99F}; // Orange, Cyan, Lime, Magenta
  static const uint16_t kLight[4] = {0xD320, 0x03D4, 0x1B60, 0x881F}; // Deep Orange, Deep Teal, Deep Green, Purple
  int i = segIdx & 3;
  return darkTheme ? kDark[i] : kLight[i];
}

// Crisp Material Symbols Stitch / Merge icon rasterized directly from the user's SVG.
static void drawStitchIcon(int x, int y, int sz, uint16_t col) {
  drawCustomIcon(display, x, y, col, CustomIcon::stitchIcon, sz, sz);
}

static inline int stitchSelectMaxScroll() {
  int topOffset = stitchSuggestion.valid ? 132 : 66;
  int listH = stitchItemCount * 60;
  int totalH = topOffset + listH + 12;
  return max(0, totalH - 290);
}

static inline int stitchMetricCardCount() {
  int c = 0;
  if (stitchHasHr) c++;
  if (stitchHasCad) c++;
  if (stitchHasSpd) c++;
  if (stitchSelectedSport == SPORT_RIDE && stitchHasPwr) c++;
  if (stitchHasAlt) c++;
  return c;
}

static inline int stitchMetricsMaxScroll() {
  int cards = max(1, stitchMetricCardCount());
  int totalH = 66 + cards * 90 + 62 + 12;
  return max(0, totalH - 290);
}

static inline int stitchCurrentMaxScroll() {
  if (stitchPage == STITCH_PAGE_SELECT) return stitchSelectMaxScroll();
  if (stitchPage == STITCH_PAGE_METRICS) return stitchMetricsMaxScroll();
  return 0;
}

static void stitchDrawCheckbox(int cx, int cy, bool checked, bool disabled) {
  const int r = 11;
  uint16_t accent = darkTheme ? 0xFA80 : 0xE560;
  if (checked) {
    display.fillCircle(cx, cy, r, accent);
    // Crisp white checkmark
    for (int d = 0; d <= 1; ++d) {
      display.drawLine(cx - 5, cy + d, cx - 1, cy + 4 + d, 0xFFFF);
      display.drawLine(cx - 1, cy + 4 + d, cx + 6, cy - 4 + d, 0xFFFF);
    }
  } else {
    uint16_t ringCol = disabled ? (darkTheme ? 0x3186 : 0xC618) : (darkTheme ? 0x7BEF : 0x9492);
    display.drawCircle(cx, cy, r, ringCol);
    display.drawCircle(cx, cy, r - 1, ringCol);
  }
}

static void stitchDrawMetricGraph(int y, const char* title, const float* vals, float minV, float maxV,
                                  const String& peakStr, CustomIcon icon, uint16_t lineCol, uint16_t fillCol,
                                  uint16_t iconCol) {
  const int x = 8, w = 224, h = 82;
  if (y + h <= 62 || y >= 290) return;

  display.fillRoundRect(x, y, w, h, 10, uiCard());
  if (!darkTheme) display.drawRoundRect(x, y, w, h, 10, 0xD69A);

  // Header row: icon + title on left, peak readout on right
  drawCustomIcon(display, x + 10, y + 7, iconCol, icon, 22, 22);
  label(x + 36, y + 11, title, 1, uiMuted());
  int pw = textWidth(peakStr, 2);
  label(x + w - 10 - pw, y + 10, peakStr, 2, uiFg());

  const int yBase = y + h - 7;
  const int yTop = y + 32;
  const int gh = yBase - yTop;
  const int clipY1 = max(62, y + 3);
  const int clipY2 = min(289, yBase);
  float span = max(1.0f, maxV - minV);

  // Subtle vertical stitch divider lines at each segment boundary
  uint16_t splitCol = darkTheme ? 0x6B4D : 0x9CD3;
  for (int k = 0; k < stitchBinSplitCount; ++k) {
    int sx = x + 10 + (int)(stitchBinSplits[k] * 2.04f);
    for (int py = max(yTop, clipY1); py <= clipY2; py += 4) {
      display.drawFastVLine(sx, py, min(2, clipY2 - py + 1), splitCol);
    }
  }

  // Plot stitched series (static avoids loopTask stack pressure)
  static int16_t px[STITCH_GRAPH_BINS];
  static int16_t py[STITCH_GRAPH_BINS];
  for (int i = 0; i < STITCH_GRAPH_BINS; ++i) {
    px[i] = x + 10 + (int)(i * 2.04f);
    float v = vals[i];
    if (isfinite(v) && (minV < 0.0f || v > 0.0f || maxV <= 0.0f)) {
      float norm = (v - minV) / span;
      int dy = constrain((int)(norm * gh), 1, gh);
      py[i] = yBase - dy;
    } else {
      py[i] = -1;
    }
  }

  for (int i = 0; i < STITCH_GRAPH_BINS - 1; ++i) {
    if (py[i] < 0 || py[i + 1] < 0) continue;
    int x0 = px[i], x1 = px[i + 1], y0 = py[i], y1 = py[i + 1];
    // Soft fill
    int steps = max(1, x1 - x0);
    for (int s = 0; s < steps; ++s) {
      int lx = x0 + s;
      int ly = y0 + (y1 - y0) * s / steps;
      int sy = max(ly, clipY1);
      if (sy <= clipY2) display.drawFastVLine(lx, sy, clipY2 - sy + 1, fillCol);
    }
    // Crisp 2px stroke
    if (y0 >= clipY1 && y0 <= clipY2 && y1 >= clipY1 && y1 <= clipY2) {
      display.drawLine(x0, y0, x1, y1, lineCol);
      display.drawLine(x0, min(clipY2, y0 + 1), x1, min(clipY2, y1 + 1), lineCol);
    }
  }
}

// Centered icon + label pill button helper for consistent minimal UI across Stitcher.
static void stitchDrawPillBtn(int x, int y, int w, int h, uint16_t bg, uint16_t border, bool drawBorder,
                              CustomIcon icon, uint16_t iconCol, int iconSz,
                              const String& text, int fontSize, uint16_t fg) {
  int r = h / 2;
  display.fillRoundRect(x, y, w, h, r, bg);
  if (drawBorder) display.drawRoundRect(x, y, w, h, r, border);
  int tw = textWidth(text, fontSize);
  int gap = 7;
  int totalW = iconSz + gap + tw;
  int sx = x + max(8, (w - totalW) / 2);
  drawCustomIcon(display, sx, y + (h - iconSz) / 2, iconCol, icon, iconSz, iconSz);
  int textH = (fontSize == 2) ? 16 : ((fontSize == 1) ? 11 : 9);
  label(sx + iconSz + gap, y + (h - textH) / 2, text, fontSize, fg);
}

static void drawStitchRouteCanvas(int x, int y, int w, int h) {
  display.fillRoundRect(x, y, w, h, 14, uiCard());
  if (!darkTheme) display.drawRoundRect(x, y, w, h, 14, 0xD69A);

  if (!stitchHasRoute) {
    centeredLabel(x, y + h / 2 - 4, w, "No GPS route data", 1, uiMuted());
    return;
  }

  double cLat = (stitchMinLat + stitchMaxLat) * 0.5;
  double cLon = (stitchMinLon + stitchMaxLon) * 0.5;
  double co = cos(radians(cLat));
  double spanLonM = max(1.0, (stitchMaxLon - stitchMinLon) * co * 111320.0);
  double spanLatM = max(1.0, (stitchMaxLat - stitchMinLat) * 111320.0);
  double scale = min((double)(w - 28) / spanLonM, (double)(h - 28) / spanLatM);
  int cx = x + w / 2;
  int cy = y + h / 2;

  auto proj = [&](const StitchPreviewPt& pt, int& ox, int& oy) {
    double dxM = (pt.lon - cLon) * co * 111320.0;
    double dyM = (pt.lat - cLat) * 111320.0;
    ox = constrain(cx + (int)llround(dxM * scale), x + 6, x + w - 7);
    oy = constrain(cy - (int)llround(dyM * scale), y + 6, y + h - 7);
  };

  // Draw each activity route polyline in its own color (no map layer below)
  for (int s = 0; s < stitchOrderCount; ++s) {
    uint16_t col = stitchSegColor(s);
    uint16_t n = stitchSegPtCount[s];
    if (n < 2) continue;
    const StitchPreviewPt* pts = stitchSegPts + (size_t)s * STITCH_MAX_PTS_PER_SEG;
    int px = 0, py = 0;
    proj(pts[0], px, py);
    for (uint16_t k = 1; k < n; ++k) {
      int nx = 0, ny = 0;
      proj(pts[k], nx, ny);
      display.drawLine(px, py, nx, ny, col);
      display.drawLine(px + 1, py, nx + 1, ny, col);
      display.drawLine(px, py + 1, nx, ny + 1, col);
      px = nx; py = ny;
    }
  }

  // Draw overall start (green) and end (red) markers on top
  for (int s = 0; s < stitchOrderCount; ++s) {
    if (stitchSegPtCount[s] >= 2) {
      int sx = 0, sy = 0;
      proj(stitchSegPts[(size_t)s * STITCH_MAX_PTS_PER_SEG], sx, sy);
      display.fillCircle(sx, sy, 5, 0xFFFF);
      display.fillCircle(sx, sy, 3, 0x07E0);
      break;
    }
  }
  for (int s = stitchOrderCount - 1; s >= 0; --s) {
    if (stitchSegPtCount[s] >= 2) {
      int ex = 0, ey = 0;
      proj(stitchSegPts[(size_t)s * STITCH_MAX_PTS_PER_SEG + stitchSegPtCount[s] - 1], ex, ey);
      display.fillCircle(ex, ey, 5, 0xFFFF);
      display.fillCircle(ex, ey, 3, 0xF800);
      break;
    }
  }

  // Distance legend INSIDE map area as a vertical column at top-left
  uint16_t legBg = darkTheme ? 0x18E3 : 0xF7BE;
  int ly = y + 7;
  for (int s = 0; s < stitchOrderCount && s < 4; ++s) {
    uint16_t col = stitchSegColor(s);
    String txt = String(stitchSegDistKm[s], 1) + " km";
    int pillW = 14 + textWidth(txt, 0) + 10;
    display.fillRoundRect(x + 7, ly, pillW, 15, 7, legBg);
    display.fillCircle(x + 14, ly + 7, 3, col);
    label(x + 21, ly + 3, txt, 0, uiFg());
    ly += 18;
  }
}

static void drawStitcherApp() {
  display.fillRect(0, 28, DISP_W, 262, uiBg());
  const uint16_t accent = darkTheme ? 0xFA80 : 0xE560;

  if (stitchPage == STITCH_PAGE_SELECT) {
    int selCount = stitchSelectedCount();
    int y = 64 - stitchListScroll;

    // 1. Auto-prompted Suggested Stitch block at the top
    if (stitchSuggestion.valid && stitchSuggestion.origIndices.size() >= 2) {
      if (y + 58 > 58 && y < 290) {
        uint16_t sugBg = darkTheme ? 0x2940 : 0xFDE7;
        display.fillRoundRect(8, y, 224, 58, 12, sugBg);
        display.drawRoundRect(8, y, 224, 58, 12, accent);
        drawStitchIcon(18, y + 17, 24, accent);
        label(48, y + 10, "Suggested Stitch", 1, accent);
        String detail = String((int)stitchSuggestion.origIndices.size()) + " " +
                        stitchSportWord(stitchSuggestion.sport, true) + " • " +
                        String(stitchSuggestion.totalDistKm, 1) + " km";
        label(48, y + 26, detail, 1, uiFg());
        String gapLine = stitchFormatGap(stitchSuggestion.gapSec) + " • Tap to preview";
        label(48, y + 41, gapLine, 0, uiMuted());
        // Circular action button on the right
        display.fillCircle(213, y + 29, 13, accent);
        drawCustomIcon(display, 205, y + 21, 0xFFFF, CustomIcon::msArrowForwardIcon, 16, 16);
      }
      y += 66;
    }

    // 2. Scrollable multi-select activity list
    if (stitchItemCount == 0) {
      centeredLabel(12, y + 36, 216, stitchMessage.length() ? stitchMessage : "No activities found", 1, uiMuted());
    } else {
      for (int i = 0; i < stitchItemCount; ++i) {
        if (y + 52 > 58 && y < 290) {
          const auto& it = stitchItems[i];
          bool sportMismatch = (selCount > 0 && !it.selected && it.sport != stitchSelectedSport);
          display.fillRoundRect(8, y, 224, 52, 12, uiCard());
          if (it.selected) {
            display.drawRoundRect(8, y, 224, 52, 12, accent);
          } else if (!darkTheme) {
            display.drawRoundRect(8, y, 224, 52, 12, 0xD69A);
          }

          uint16_t icCol = sportMismatch ? uiMuted() : uiFg();
          drawCustomIcon(display, 16, y + 14, icCol, sportLargeIconFor(it.sport), 24, 24);

          String title = String(stitchSportWord(it.sport)) + " " + stitchFormatShortDate(it.startEpoch);
          label(46, y + 10, title, 1, sportMismatch ? uiMuted() : uiFg());

          String sub = String(it.distanceKm, 2) + " km • " + stitchFormatDur(it.elapsedSec);
          label(46, y + 28, sub, 0, uiMuted());

          stitchDrawCheckbox(212, y + 26, it.selected, sportMismatch);
        }
        y += 60;
      }
    }

    // Toast overlay (e.g., "Select same sport only")
    if (stitchToast.length() && millis() - stitchToastMs < 1800UL) {
      display.fillRoundRect(24, 250, 192, 30, 15, darkTheme ? 0x39E7 : 0x2104);
      centeredLabel(24, 258, 192, stitchToast, 1, 0xFFFF);
    }

    // Fixed header
    display.fillRect(0, 0, DISP_W, 58, uiBg());
    statusBar(true, false);
    drawStitchIcon(12, 31, 22, accent);
    label(40, 34, "Stitcher", 2, uiFg());
    if (selCount > 0) {
      String badge = String(selCount) + " sel";
      int bw = textWidth(badge, 1) + 14;
      display.fillRoundRect(232 - bw, 32, bw, 20, 10, accent);
      centeredLabel(232 - bw, 35, bw, badge, 1, 0xFFFF);
    } else if (stitchItemCount >= 2) {
      String hint = "Pick 2+";
      int hw = textWidth(hint, 0);
      label(230 - hw, 37, hint, 0, uiMuted());
    }
  } else if (stitchPage == STITCH_PAGE_ROUTE) {
    // Extended pure route preview (no map layer) with top-left vertical distance legend inside
    drawStitchRouteCanvas(8, 56, 224, 154);

    // Compact total distance & timing summary
    String totStr = String(stitchTotalDistKm, 2) + " km";
    centeredLabel(8, 215, 224, totStr, 2, uiFg());
    String meta = stitchFormatDur(stitchTotalMovingSec) +
                  ((stitchTotalGapSec > 0) ? (" • " + stitchFormatGap(stitchTotalGapSec)) : "");
    centeredLabel(8, 234, 224, meta, 0, uiMuted());

    // Confirm pill button with check icon
    stitchDrawPillBtn(12, 248, 216, 38, accent, accent, false,
                      CustomIcon::msCheckIcon, 0xFFFF, 20, "Confirm", 2, 0xFFFF);

    // Fixed header
    display.fillRect(0, 0, DISP_W, 54, uiBg());
    statusBar(true, false);
    drawStitchIcon(12, 30, 22, accent);
    label(38, 33, "Route Preview", 2, uiFg());
    String cnt = String(stitchOrderCount) + " " + stitchSportWord(stitchSelectedSport, true);
    int cw = textWidth(cnt, 0);
    label(230 - cw, 37, cnt, 0, uiMuted());
  } else if (stitchPage == STITCH_PAGE_METRICS) {
    int y = 64 - stitchMetricsScroll;
    if (stitchHasHr) {
      uint16_t fc = darkTheme ? 0x58E4 : 0xFCCF;
      uint16_t lc = darkTheme ? 0xF946 : 0xD8A4;
      stitchDrawMetricGraph(y, "HEART RATE", stitchHrBins, 0.0f, stitchHrTop,
                            String((int)lroundf(stitchHrTop)) + " BPM",
                            CustomIcon::heartRateIcon, lc, fc, 0xF800);
      y += 90;
    }
    if (stitchHasCad) {
      uint16_t lc = darkTheme ? 0xFB40 : 0xD400;
      uint16_t fc = darkTheme ? 0x5180 : 0xFDE7;
      const char* unit = (stitchSelectedSport == SPORT_RIDE) ? " RPM" : " SPM";
      stitchDrawMetricGraph(y, "CADENCE", stitchCadBins, 0.0f, stitchCadTop,
                            String((int)lroundf(stitchCadTop)) + unit,
                            CustomIcon::cadenceCrankIcon, lc, fc, lc);
      y += 90;
    }
    if (stitchHasSpd) {
      uint16_t lc = darkTheme ? 0x475F : 0x03D4;
      uint16_t fc = darkTheme ? 0x1229 : 0xCFBF;
      stitchDrawMetricGraph(y, "SPEED", stitchSpdBins, 0.0f, stitchSpdTop,
                            String(stitchSpdTop, 1) + " KM/H",
                            CustomIcon::speedometerIcon, lc, fc, lc);
      y += 90;
    }
    if (stitchSelectedSport == SPORT_RIDE && stitchHasPwr) {
      uint16_t lc = darkTheme ? 0xFE20 : 0xD500;
      uint16_t fc = darkTheme ? 0x52E0 : 0xFEC0;
      stitchDrawMetricGraph(y, "POWER", stitchPwrBins, 0.0f, stitchPwrTop,
                            String((int)lroundf(stitchPwrTop)) + " W",
                            CustomIcon::powerIcon, lc, fc, lc);
      y += 90;
    }
    if (stitchHasAlt) {
      uint16_t lc = darkTheme ? 0x2EC8 : 0x1B60;
      uint16_t fc = darkTheme ? 0x0940 : 0xD753;
      stitchDrawMetricGraph(y, "ALTITUDE", stitchAltBins, stitchAltMin, max(stitchAltMin + 5.0f, stitchAltTop),
                            String((int)lroundf(stitchAltTop)) + " M",
                            CustomIcon::elevationIcon, lc, fc, lc);
      y += 90;
    }
    if (stitchMetricCardCount() == 0) {
      centeredLabel(12, y + 26, 216, "No CSV metrics recorded", 1, uiMuted());
      y += 70;
    }

    // Confirm & Save pill button with check icon at end of scrollable list
    if (y + 46 > 60 && y < 290) {
      stitchDrawPillBtn(12, y + 6, 216, 42, accent, accent, false,
                        CustomIcon::msCheckIcon, 0xFFFF, 20, "Confirm & Save", 2, 0xFFFF);
    }

    // Fixed header
    display.fillRect(0, 0, DISP_W, 58, uiBg());
    statusBar(true, false);
    drawStitchIcon(12, 31, 20, accent);
    label(38, 34, "Stitched Metrics", 2, uiFg());
  } else if (stitchPage == STITCH_PAGE_SAVE_MODAL) {
    statusBar(true, false);
    drawStitchIcon(100, 48, 40, accent);
    centeredLabel(10, 96, 220, "Save Stitched Activity", 2, uiFg());
    String summary = String(stitchOrderCount) + " " + stitchSportWord(stitchSelectedSport, true) +
                     " • " + String(stitchTotalDistKm, 2) + " km";
    centeredLabel(10, 120, 220, summary, 1, uiMuted());

    // Option 1: Save as new (big pill with circular icon badge)
    display.fillRoundRect(12, 148, 216, 56, 28, uiCard());
    display.drawRoundRect(12, 148, 216, 56, 28, accent);
    display.fillCircle(40, 176, 18, accent);
    drawCustomIcon(display, 30, 166, 0xFFFF, CustomIcon::savePlaceIcon, 20, 20);
    label(66, 160, "Save as new", 2, uiFg());
    label(66, 182, "Keep individual files", 0, uiMuted());

    // Option 2: Stitch & delete (big pill with circular delete badge)
    uint16_t delBg = darkTheme ? 0x3820 : 0xFCEB;
    uint16_t delBd = darkTheme ? 0xF946 : 0xD8A4;
    display.fillRoundRect(12, 216, 216, 56, 28, delBg);
    display.drawRoundRect(12, 216, 216, 56, 28, delBd);
    display.fillCircle(40, 244, 18, delBd);
    drawCustomIcon(display, 30, 234, 0xFFFF, CustomIcon::msDeleteIcon, 20, 20);
    label(66, 228, "Stitch & delete", 2, delBd);
    label(66, 250, "Save & remove originals", 0, uiMuted());
  } else if (stitchPage == STITCH_PAGE_DONE) {
    statusBar(true, false);
    int cx = 120, cy = 92;
    uint16_t badgeCol = stitchLastOk ? (darkTheme ? 0x2EC8 : 0x1B60) : 0xE800;
    display.fillCircle(cx, cy, 28, badgeCol);
    if (stitchLastOk) {
      drawCustomIcon(display, cx - 15, cy - 15, 0xFFFF, CustomIcon::msCheckIcon, 30, 30);
    } else {
      drawCustomIcon(display, cx - 14, cy - 14, 0xFFFF, CustomIcon::msWarningIcon, 28, 28);
    }

    centeredLabel(10, 132, 220, stitchLastOk ? "Stitched!" : "Stitch Failed", 2, uiFg());
    centeredLabel(10, 156, 220, stitchLastSummaryMsg, 1, uiMuted());
    if (stitchLastOk && stitchLastDeleted && stitchLastDeletedCount > 0) {
      centeredLabel(10, 173, 220, "Deleted " + String(stitchLastDeletedCount) + " source files", 0, uiMuted());
    }

    if (stitchLastOk) {
      stitchDrawPillBtn(12, 198, 216, 40, accent, accent, false,
                        CustomIcon::activitiesIconLarge, 0xFFFF, 20, "My Activities", 2, 0xFFFF);
      stitchDrawPillBtn(12, 246, 216, 40, uiCard(), darkTheme ? 0x4208 : 0xC618, true,
                        CustomIcon::msCheckIcon, uiFg(), 20, "Done", 2, uiFg());
    } else {
      stitchDrawPillBtn(12, 228, 216, 42, uiCard(), darkTheme ? 0x4208 : 0xC618, true,
                        CustomIcon::msArrowBackIcon, uiFg(), 20, "Back", 2, uiFg());
    }
  }

  // Fixed Bottom Navigation Bar
  display.fillRect(0, 290, DISP_W, 30, uiBg());
  drawGlobalNav();
}

static bool stitcherHasNext() {
  return (stitchPage == STITCH_PAGE_SELECT && stitchSelectedCount() >= 2);
}

static void stitcherOpenPreview() {
  drawLoadingScreen("Loading Preview...", "Please wait!", HOME_STITCHER);
  stitchLoadPreview();
  stitchPage = STITCH_PAGE_ROUTE;
  uiRevision++;
}

static void stitcherNext() {
  if (stitchPage == STITCH_PAGE_SELECT && stitchSelectedCount() >= 2) {
    stitcherOpenPreview();
  }
}

static void stitcherBack() {
  if (stitchPage == STITCH_PAGE_SAVE_MODAL) {
    stitchPage = STITCH_PAGE_METRICS;
  } else if (stitchPage == STITCH_PAGE_METRICS) {
    stitchPage = STITCH_PAGE_ROUTE;
  } else if (stitchPage == STITCH_PAGE_ROUTE) {
    stitchPage = STITCH_PAGE_SELECT;
  } else if (stitchPage == STITCH_PAGE_DONE) {
    stitchPage = STITCH_PAGE_SELECT;
    stitchLoadActivities();
  } else {
    homePage = HOME_APPS;
  }
  uiRevision++;
}

static void tapStitcherApp(int x, int y) {
  if (y < 28 || y >= 290) return;

  if (stitchPage == STITCH_PAGE_SELECT) {
    int curY = 64 - stitchListScroll;
    if (stitchSuggestion.valid && stitchSuggestion.origIndices.size() >= 2) {
      if (y >= curY && y <= curY + 58 && x >= 8 && x <= 232) {
        if (stitchApplySuggestion()) stitcherOpenPreview();
        return;
      }
      curY += 66;
    }
    for (int i = 0; i < stitchItemCount; ++i) {
      if (y >= curY && y <= curY + 52 && x >= 8 && x <= 232) {
        stitchToggleItem(i);
        return;
      }
      curY += 60;
    }
    return;
  }

  if (stitchPage == STITCH_PAGE_ROUTE) {
    if (y >= 244 && y <= 288 && x >= 12 && x <= 228) {
      stitchMetricsScroll = 0;
      stitchPage = STITCH_PAGE_METRICS;
      uiRevision++;
    }
    return;
  }

  if (stitchPage == STITCH_PAGE_METRICS) {
    int btnY = 64 - stitchMetricsScroll + stitchMetricCardCount() * 90 + (stitchMetricCardCount() == 0 ? 70 : 0) + 6;
    if (y >= btnY && y <= btnY + 46 && x >= 10 && x <= 230) {
      stitchPage = STITCH_PAGE_SAVE_MODAL;
      uiRevision++;
    }
    return;
  }

  if (stitchPage == STITCH_PAGE_SAVE_MODAL) {
    if (y >= 150 && y <= 204 && x >= 14 && x <= 226) {
      drawLoadingScreen("Stitching...", "Saving new activity", HOME_STITCHER);
      stitcherExecute(false);
      stitchPage = STITCH_PAGE_DONE;
      uiRevision++;
      return;
    }
    if (y >= 216 && y <= 270 && x >= 14 && x <= 226) {
      drawLoadingScreen("Stitching...", "Saving & cleaning up", HOME_STITCHER);
      stitcherExecute(true);
      stitchPage = STITCH_PAGE_DONE;
      uiRevision++;
      return;
    }
    return;
  }

  if (stitchPage == STITCH_PAGE_DONE) {
    if (stitchLastOk) {
      if (y >= 196 && y <= 240 && x >= 10 && x <= 230) {
        openLibrary(HOME_ACTIVITY);
        return;
      }
      if (y >= 244 && y <= 288 && x >= 10 && x <= 230) {
        stitchPage = STITCH_PAGE_SELECT;
        stitchLoadActivities();
        uiRevision++;
        return;
      }
    } else {
      if (y >= 226 && y <= 274 && x >= 10 && x <= 230) {
        stitchPage = STITCH_PAGE_SELECT;
        stitchLoadActivities();
        uiRevision++;
        return;
      }
    }
  }
}
