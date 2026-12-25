#pragma once
// Streaming SD_MMC + PSRAM backend for the on-device Activity Stitcher app.
#include "stitcher_core.h"

struct StitchActivityItem {
  char name[72];
  char path[96];
  uint8_t sport;        // SPORT_RIDE / SPORT_WALK / SPORT_RUN
  uint32_t startEpoch;  // Unix seconds
  uint32_t endEpoch;    // Unix seconds
  uint32_t elapsedSec;  // Moving/timer seconds
  float distanceKm;
  uint64_t fitSize;
  bool selected;
};

struct StitchPreviewPt {
  double lat;
  double lon;
};

static constexpr int STITCH_MAX_ITEMS = 64;
static constexpr int STITCH_MAX_SELECTED = 8;
static constexpr int STITCH_MAX_PTS_PER_SEG = 160;
static constexpr int STITCH_GRAPH_BINS = 100;

enum StitchPageState {
  STITCH_PAGE_SELECT = 0,
  STITCH_PAGE_ROUTE = 1,
  STITCH_PAGE_METRICS = 2,
  STITCH_PAGE_SAVE_MODAL = 3,
  STITCH_PAGE_DONE = 4
};

static StitchPageState stitchPage = STITCH_PAGE_SELECT;
static StitchActivityItem* stitchItems = nullptr;
static int stitchItemCount = 0;
static int stitchListScroll = 0;
static int stitchMetricsScroll = 0;
static String stitchMessage = "";
static String stitchToast = "";
static uint32_t stitchToastMs = 0;

// Auto-detected suggestion
static speedtracer::StitchSuggestion stitchSuggestion;

// Chronologically ordered selection used across Page 1, Page 2, Save
static int stitchOrderIdx[STITCH_MAX_SELECTED];
static int stitchOrderCount = 0;
static uint8_t stitchSelectedSport = SPORT_RIDE;

// Route preview buffer (allocated in PSRAM on demand)
static StitchPreviewPt* stitchSegPts = nullptr; // STITCH_MAX_SELECTED * STITCH_MAX_PTS_PER_SEG
static uint16_t stitchSegPtCount[STITCH_MAX_SELECTED];
static float stitchSegDistKm[STITCH_MAX_SELECTED];
static uint32_t stitchSegSec[STITCH_MAX_SELECTED];
static uint32_t stitchSegGapSec[STITCH_MAX_SELECTED]; // gap before segment i
static double stitchMinLat = 0, stitchMaxLat = 0, stitchMinLon = 0, stitchMaxLon = 0;
static bool stitchHasRoute = false;
static float stitchTotalDistKm = 0.0f;
static uint32_t stitchTotalMovingSec = 0;
static uint32_t stitchTotalGapSec = 0;

// Stitched 100-bin metric graphs (shared across Page 2)
static float stitchHrBins[STITCH_GRAPH_BINS];
static float stitchSpdBins[STITCH_GRAPH_BINS];
static float stitchPwrBins[STITCH_GRAPH_BINS];
static float stitchCadBins[STITCH_GRAPH_BINS];
static float stitchAltBins[STITCH_GRAPH_BINS];
static float stitchHrTop = 0, stitchSpdTop = 0, stitchPwrTop = 0, stitchCadTop = 0, stitchAltTop = 0, stitchAltMin = 0;
static bool stitchHasHr = false, stitchHasSpd = false, stitchHasPwr = false, stitchHasCad = false, stitchHasAlt = false;
static int stitchBinSplits[STITCH_MAX_SELECTED]; // bin index where segment k>0 begins
static int stitchBinSplitCount = 0;

// Completion state
static bool stitchLastOk = false;
static bool stitchLastDeleted = false;
static int stitchLastDeletedCount = 0;
static String stitchLastOutPath = "";
static String stitchLastSummaryMsg = "";

static inline bool stitchEnsureItemBuf() {
  if (stitchItems) return true;
  stitchItems = (StitchActivityItem*)ps_malloc(sizeof(StitchActivityItem) * STITCH_MAX_ITEMS);
  if (!stitchItems) stitchItems = (StitchActivityItem*)malloc(sizeof(StitchActivityItem) * STITCH_MAX_ITEMS);
  return stitchItems != nullptr;
}

static inline bool stitchEnsurePtsBuf() {
  if (stitchSegPts) return true;
  size_t bytes = sizeof(StitchPreviewPt) * STITCH_MAX_SELECTED * STITCH_MAX_PTS_PER_SEG;
  stitchSegPts = (StitchPreviewPt*)ps_malloc(bytes);
  if (!stitchSegPts) stitchSegPts = (StitchPreviewPt*)malloc(bytes);
  return stitchSegPts != nullptr;
}

static inline void stitchSetToast(const String& msg) {
  stitchToast = msg;
  stitchToastMs = millis();
  uiRevision++;
}

static inline String stitchCompanionPath(const String& baseFit, const char* suffix) {
  String p = companion(baseFit, suffix);
  if (SD_MMC.exists(p)) return p;
  int sl = p.lastIndexOf('/');
  String fn = (sl >= 0) ? p.substring(sl + 1) : p;
  if (SD_MMC.exists("/activities/" + fn)) return "/activities/" + fn;
  if (SD_MMC.exists("/routes/" + fn)) return "/routes/" + fn;
  if (SD_MMC.exists("/" + fn)) return "/" + fn;
  return "";
}

static inline String stitchStripFitExt(const String& pathOrName) {
  String s = pathOrName;
  String low = s; low.toLowerCase();
  if (low.endsWith("-recovered.fit")) return s.substring(0, s.length() - 14);
  if (low.endsWith(".fit")) return s.substring(0, s.length() - 4);
  return s;
}

static inline String stitchFormatShortDate(uint32_t epoch) {
  if (epoch < 946684800UL) return "--";
  time_t t = (time_t)epoch;
  struct tm l = {};
  localtime_r(&t, &l);
  static const char* kMon[12] = {"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
  char b[32];
  snprintf(b, sizeof(b), "%s %d %02d:%02d", kMon[constrain(l.tm_mon, 0, 11)], l.tm_mday, l.tm_hour, l.tm_min);
  return String(b);
}

static inline String stitchFormatDur(uint32_t sec) {
  uint32_t h = sec / 3600UL;
  uint32_t m = (sec % 3600UL) / 60UL;
  uint32_t s = sec % 60UL;
  char b[24];
  if (h > 0) snprintf(b, sizeof(b), "%lu:%02lu:%02lu", (unsigned long)h, (unsigned long)m, (unsigned long)s);
  else snprintf(b, sizeof(b), "%lu:%02lu", (unsigned long)m, (unsigned long)s);
  return String(b);
}

static inline String stitchFormatGap(uint32_t gapSec) {
  if (gapSec < 60UL) return String((int)gapSec) + "s gap";
  uint32_t m = (gapSec + 30UL) / 60UL;
  if (m < 60UL) return String((int)m) + "m gap";
  uint32_t h = m / 60UL;
  uint32_t rm = m % 60UL;
  if (rm == 0) return String((int)h) + "h gap";
  return String((int)h) + "h " + String((int)rm) + "m gap";
}

static inline const char* stitchSportWord(uint8_t sp, bool plural = false) {
  if (sp == SPORT_WALK) return plural ? "Walks" : "Walk";
  if (sp == SPORT_RUN)  return plural ? "Runs"  : "Run";
  return plural ? "Rides" : "Ride";
}

static inline int stitchSelectedCount() {
  int c = 0;
  if (!stitchItems) return 0;
  for (int i = 0; i < stitchItemCount; ++i) if (stitchItems[i].selected) ++c;
  return c;
}

static void stitchRefreshOrder() {
  stitchOrderCount = 0;
  if (!stitchItems) return;
  for (int i = 0; i < stitchItemCount && stitchOrderCount < STITCH_MAX_SELECTED; ++i) {
    if (stitchItems[i].selected) stitchOrderIdx[stitchOrderCount++] = i;
  }
  // Sort chronologically (oldest -> newest)
  for (int i = 0; i < stitchOrderCount - 1; ++i) {
    for (int j = i + 1; j < stitchOrderCount; ++j) {
      const auto& a = stitchItems[stitchOrderIdx[i]];
      const auto& b = stitchItems[stitchOrderIdx[j]];
      bool swap = (b.startEpoch < a.startEpoch) ||
                  (b.startEpoch == a.startEpoch && strcmp(b.name, a.name) < 0);
      if (swap) {
        int tmp = stitchOrderIdx[i];
        stitchOrderIdx[i] = stitchOrderIdx[j];
        stitchOrderIdx[j] = tmp;
      }
    }
  }
  if (stitchOrderCount > 0) stitchSelectedSport = stitchItems[stitchOrderIdx[0]].sport;
}

static void stitchLoadActivities() {
  stitchItemCount = 0;
  stitchOrderCount = 0;
  stitchListScroll = 0;
  stitchMetricsScroll = 0;
  stitchMessage = "";
  stitchSuggestion = speedtracer::StitchSuggestion{};
  if (!sdOk) { stitchMessage = "SD card unavailable"; return; }
  if (!stitchEnsureItemBuf()) { stitchMessage = "Memory unavailable"; return; }

  auto scanDir = [&](const char* dirPath) {
    File dir = SD_MMC.open(dirPath, FILE_READ);
    if (!dir || !dir.isDirectory()) { if (dir) dir.close(); return; }
    while (true) {
      File f = dir.openNextFile();
      if (!f) break;
      if (f.isDirectory()) { f.close(); continue; }
      String n = f.name();
      int sl = n.lastIndexOf('/');
      if (sl >= 0) n = n.substring(sl + 1);
      String low = n; low.toLowerCase();
      uint64_t fsz = f.size();
      String full = String(dirPath) + (String(dirPath) == "/" ? "" : "/") + n;
      time_t fw = f.getLastWrite();
      f.close();

      if (!low.endsWith(".fit") || fsz < 1024) continue;
      if (activityFile && full == activityPath) continue;
      // Deduplicate un-recovered <base>.fit when finalized <base>-recovered.fit exists
      if (!low.endsWith("-recovered.fit")) {
        String recFull = full.substring(0, full.length() - 4) + "-recovered.fit";
        if (SD_MMC.exists(recFull)) continue;
      }
      if (stitchItemCount >= STITCH_MAX_ITEMS) continue;

      bool dup = false;
      for (int k = 0; k < stitchItemCount; ++k) {
        if (full.equals(stitchItems[k].path)) { dup = true; break; }
      }
      if (dup) continue;

      StitchActivityItem& it = stitchItems[stitchItemCount++];
      memset(&it, 0, sizeof(it));
      snprintf(it.name, sizeof(it.name), "%s", n.c_str());
      snprintf(it.path, sizeof(it.path), "%s", full.c_str());
      it.fitSize = fsz;
      it.startEpoch = extractActivitySortEpoch(full, n, fw);

      String sumP = stitchCompanionPath(full, ".summary.json");
      JsonDocument doc;
      bool hasSum = false;
      if (sumP.length()) {
        File sf = SD_MMC.open(sumP, FILE_READ);
        if (sf) {
          hasSum = !deserializeJson(doc, sf);
          sf.close();
        }
      }
      it.sport = detectActivitySport(n, hasSum ? &doc : nullptr);
      if (hasSum) {
        if (doc["distanceKm"].is<float>()) it.distanceKm = doc["distanceKm"].as<float>();
        else if (doc["distanceKm"].is<double>()) it.distanceKm = (float)doc["distanceKm"].as<double>();
        if (doc["seconds"].is<uint32_t>()) it.elapsedSec = doc["seconds"].as<uint32_t>();
        else if (doc["seconds"].is<int>()) it.elapsedSec = (uint32_t)max(0, doc["seconds"].as<int>());
        if (doc["startEpoch"].is<uint32_t>() && doc["startEpoch"].as<uint32_t>() > 946684800UL) {
          it.startEpoch = doc["startEpoch"].as<uint32_t>();
        }
        if (doc["completedEpoch"].is<uint32_t>() && doc["completedEpoch"].as<uint32_t>() > 946684800UL) {
          it.endEpoch = doc["completedEpoch"].as<uint32_t>();
        }
      }
      if (it.endEpoch < it.startEpoch) it.endEpoch = it.startEpoch + it.elapsedSec;
    }
    dir.close();
  };

  scanDir("/activities");
  scanDir("/");

  // Sort newest first for browsing list
  for (int i = 0; i < stitchItemCount - 1; ++i) {
    for (int j = i + 1; j < stitchItemCount; ++j) {
      bool takeJ = (stitchItems[j].startEpoch != stitchItems[i].startEpoch)
                     ? (stitchItems[j].startEpoch > stitchItems[i].startEpoch)
                     : (strcmp(stitchItems[j].name, stitchItems[i].name) > 0);
      if (takeJ) {
        StitchActivityItem tmp = stitchItems[i];
        stitchItems[i] = stitchItems[j];
        stitchItems[j] = tmp;
      }
    }
  }

  // Compute auto-suggested stitch group
  if (stitchItemCount >= 2) {
    PsramScratch candGuard(sizeof(speedtracer::StitchCandidate) * stitchItemCount);
    auto* cands = (speedtracer::StitchCandidate*)candGuard.p;
    if (cands) {
      for (int i = 0; i < stitchItemCount; ++i) {
        cands[i].origIndex = i;
        cands[i].sport = stitchItems[i].sport;
        cands[i].startEpoch = stitchItems[i].startEpoch;
        cands[i].endEpoch = stitchItems[i].endEpoch;
        cands[i].elapsedSec = stitchItems[i].elapsedSec;
        cands[i].distanceKm = stitchItems[i].distanceKm;
      }
      stitchSuggestion = speedtracer::findSuggestedStitchGroup(cands, stitchItemCount);
    }
  }
}

static bool stitchApplySuggestion() {
  if (!stitchSuggestion.valid || stitchSuggestion.origIndices.size() < 2 || !stitchItems) return false;
  for (int i = 0; i < stitchItemCount; ++i) stitchItems[i].selected = false;
  int applied = 0;
  for (int idx : stitchSuggestion.origIndices) {
    if (idx >= 0 && idx < stitchItemCount && applied < STITCH_MAX_SELECTED) {
      stitchItems[idx].selected = true;
      applied++;
    }
  }
  stitchRefreshOrder();
  return stitchOrderCount >= 2;
}

static void stitchToggleItem(int idx) {
  if (!stitchItems || idx < 0 || idx >= stitchItemCount) return;
  if (stitchItems[idx].selected) {
    stitchItems[idx].selected = false;
    stitchRefreshOrder();
    uiRevision++;
    return;
  }
  int curSel = stitchSelectedCount();
  if (curSel >= STITCH_MAX_SELECTED) {
    stitchSetToast("Max " + String(STITCH_MAX_SELECTED) + " activities");
    return;
  }
  if (curSel > 0 && stitchItems[idx].sport != stitchSelectedSport) {
    stitchSetToast("Select same sport only");
    return;
  }
  stitchItems[idx].selected = true;
  stitchRefreshOrder();
  uiRevision++;
}

static bool stitchStreamGpxIntoSeg(const String& gpxPath, StitchPreviewPt* dst, uint16_t maxPts, uint16_t& outCount, float& outDistKm) {
  outCount = 0;
  outDistKm = 0.0f;
  if (!gpxPath.length() || !dst) return false;
  const int CHUNK = 4096;
  PsramScratch bufGuard(CHUNK + 256);
  char* buf = bufGuard.p;
  if (!buf) return false;

  uint32_t totalPts = 0;
  for (int pass = 0; pass < 2; ++pass) {
    File f = SD_MMC.open(gpxPath, FILE_READ);
    if (!f) return false;
    uint32_t stride = (pass == 1) ? max(1UL, (unsigned long)((totalPts + maxPts - 2) / (maxPts - 1))) : 1UL;
    uint32_t idx = 0;
    double lastLat = 0, lastLon = 0;
    bool hasLast = false;
    int carry = 0;

    while (true) {
      int n = f.read((uint8_t*)(buf + carry), CHUNK - carry);
      if (n <= 0 && carry == 0) break;
      int tot = carry + (n > 0 ? n : 0);
      buf[tot] = '\0';
      int pos = 0;
      while (pos < tot) {
        char* pt = strstr(buf + pos, "<trkpt");
        if (!pt) break;
        char* end = strstr(pt, "</trkpt>");
        int endLen = 8;
        if (!end) {
          char* sc = strstr(pt, "/>");
          char* nx = strstr(pt + 6, "<trkpt");
          if (sc && (!nx || sc < nx)) { end = sc; endLen = 2; }
        }
        if (!end) { pos = (int)(pt - buf); break; }
        char saveCh = end[endLen];
        end[endLen] = '\0';
        char* la = strstr(pt, "lat=\"");
        char* lo = strstr(pt, "lon=\"");
        if (la && lo) {
          double lat = strtod(la + 5, nullptr);
          double lon = strtod(lo + 5, nullptr);
          if (isfinite(lat) && isfinite(lon) && (lat != 0.0 || lon != 0.0)) {
            if (pass == 0) {
              totalPts++;
              if (hasLast) {
                double dLat = radians(lat - lastLat);
                double dLon = radians(lon - lastLon);
                double a = sin(dLat * 0.5) * sin(dLat * 0.5) +
                           cos(radians(lastLat)) * cos(radians(lat)) *
                           sin(dLon * 0.5) * sin(dLon * 0.5);
                double km = 6371.0 * 2.0 * atan2(sqrt(a), sqrt(max(0.0, 1.0 - a)));
                if (km > 0.0 && km < 2.0) outDistKm += (float)km;
              }
              lastLat = lat; lastLon = lon; hasLast = true;
            } else {
              if ((idx % stride == 0 || idx + 1 == totalPts) && outCount < maxPts) {
                dst[outCount].lat = lat;
                dst[outCount].lon = lon;
                outCount++;
              }
              idx++;
            }
          }
        }
        end[endLen] = saveCh;
        pos = (int)(end - buf) + endLen;
      }
      if (pos == 0 && tot >= CHUNK) carry = 0;
      else if (pos < tot) { carry = tot - pos; memmove(buf, buf + pos, carry); }
      else carry = 0;
      if (n <= 0) break;
    }
    f.close();
    if (pass == 0 && totalPts < 2) return false;
  }
  return outCount >= 2;
}

static bool stitchParseCsvField(const char* line, int col, float& outVal) {
  int cur = 0;
  const char* p = line;
  while (cur < col) {
    const char* c = strchr(p, ',');
    if (!c) return false;
    p = c + 1;
    cur++;
  }
  if (*p == ',' || *p == '\0' || *p == '\r' || *p == '\n') return false;
  char* endp = nullptr;
  float v = strtof(p, &endp);
  if (endp == p || !isfinite(v)) return false;
  outVal = v;
  return true;
}

// Preview cache key so backing out and re-opening the same selection is instant
static String stitchPreviewCacheKey = "";
static bool stitchPreviewCacheValid = false;

static String stitchBuildSelectionKey() {
  String k = "";
  for (int s = 0; s < stitchOrderCount; ++s) {
    if (s > 0) k += "|";
    k += stitchItems[stitchOrderIdx[s]].path;
  }
  return k;
}

static void stitchLoadPreview(bool forceReload = false) {
  stitchRefreshOrder();
  if (stitchOrderCount < 2 || !stitchItems) return;
  String selKey = stitchBuildSelectionKey();
  if (!forceReload && stitchPreviewCacheValid && selKey == stitchPreviewCacheKey) {
    stitchMetricsScroll = 0;
    return;
  }
  uint32_t tStartMs = millis();

  stitchPreviewCacheValid = false;
  stitchHasRoute = false;
  stitchTotalDistKm = 0.0f;
  stitchTotalMovingSec = 0;
  stitchTotalGapSec = 0;
  stitchMinLat = 90.0; stitchMaxLat = -90.0;
  stitchMinLon = 180.0; stitchMaxLon = -180.0;
  stitchBinSplitCount = 0;
  stitchMetricsScroll = 0;

  for (int i = 0; i < STITCH_GRAPH_BINS; ++i) {
    stitchHrBins[i] = 0; stitchSpdBins[i] = 0; stitchPwrBins[i] = 0; stitchCadBins[i] = 0; stitchAltBins[i] = NAN;
  }
  stitchHrTop = stitchSpdTop = stitchPwrTop = stitchCadTop = stitchAltTop = 0;
  stitchAltMin = 1e9f;
  stitchHasHr = stitchHasSpd = stitchHasPwr = stitchHasCad = stitchHasAlt = false;

  bool havePtsBuf = stitchEnsurePtsBuf();

  struct PreviewWork {
    uint32_t segCsvBytes[STITCH_MAX_SELECTED];
    float hrSum[STITCH_GRAPH_BINS];
    float spdSum[STITCH_GRAPH_BINS];
    float pwrSum[STITCH_GRAPH_BINS];
    float cadSum[STITCH_GRAPH_BINS];
    float altSum[STITCH_GRAPH_BINS];
    uint16_t hrCnt[STITCH_GRAPH_BINS];
    uint16_t spdCnt[STITCH_GRAPH_BINS];
    uint16_t pwrCnt[STITCH_GRAPH_BINS];
    uint16_t cadCnt[STITCH_GRAPH_BINS];
    uint16_t altCnt[STITCH_GRAPH_BINS];
    char chunk[4096];
    char line[256];
    char csvPaths[STITCH_MAX_SELECTED][104];
  };
  PsramScratch workGuard(sizeof(PreviewWork));
  if (!workGuard.p) return;
  PreviewWork* w = (PreviewWork*)workGuard.p;
  memset(w, 0, sizeof(PreviewWork));

  uint32_t prevEnd = 0;
  uint64_t totalCsvBytes = 0;

  // Pass 1: Load route segments & capture CSV file sizes in O(1) (no CSV byte scan!)
  for (int s = 0; s < stitchOrderCount; ++s) {
    const auto& it = stitchItems[stitchOrderIdx[s]];
    stitchSegPtCount[s] = 0;
    stitchSegDistKm[s] = it.distanceKm;
    stitchSegSec[s] = it.elapsedSec;
    stitchSegGapSec[s] = 0;
    if (s > 0 && it.startEpoch > prevEnd && prevEnd > 946684800UL) {
      stitchSegGapSec[s] = it.startEpoch - prevEnd;
      stitchTotalGapSec += stitchSegGapSec[s];
    }
    prevEnd = max(it.endEpoch, it.startEpoch + it.elapsedSec);

    if (havePtsBuf) {
      String gpxP = stitchCompanionPath(String(it.path), ".gpx");
      float gpxKm = 0.0f;
      if (gpxP.length()) {
        StitchPreviewPt* segBuf = stitchSegPts + (size_t)s * STITCH_MAX_PTS_PER_SEG;
        if (stitchStreamGpxIntoSeg(gpxP, segBuf, STITCH_MAX_PTS_PER_SEG, stitchSegPtCount[s], gpxKm)) {
          stitchHasRoute = true;
          for (uint16_t k = 0; k < stitchSegPtCount[s]; ++k) {
            stitchMinLat = min(stitchMinLat, segBuf[k].lat);
            stitchMaxLat = max(stitchMaxLat, segBuf[k].lat);
            stitchMinLon = min(stitchMinLon, segBuf[k].lon);
            stitchMaxLon = max(stitchMaxLon, segBuf[k].lon);
          }
          if (stitchSegDistKm[s] <= 0.001f && gpxKm > 0.0f) stitchSegDistKm[s] = gpxKm;
        }
      }
    }
    stitchTotalDistKm += max(0.0f, stitchSegDistKm[s]);
    stitchTotalMovingSec += stitchSegSec[s];

    String csvP = stitchCompanionPath(String(it.path), ".csv");
    if (csvP.length()) {
      snprintf(w->csvPaths[s], sizeof(w->csvPaths[s]), "%s", csvP.c_str());
      File cf = SD_MMC.open(csvP, FILE_READ);
      if (cf) {
        w->segCsvBytes[s] = (uint32_t)cf.size();
        totalCsvBytes += w->segCsvBytes[s];
        cf.close();
      }
    }
  }
  uint32_t tGpxMs = millis() - tStartMs;

  // Pass 2: SINGLE-PASS 4KB chunked CSV reader (replaces 1M+ single-byte SD syscalls!)
  if (totalCsvBytes > 0) {
    uint64_t segByteBase = 0;
    for (int s = 0; s < stitchOrderCount; ++s) {
      if (s > 0 && stitchBinSplitCount < STITCH_MAX_SELECTED - 1) {
        int splitBin = (int)(segByteBase * STITCH_GRAPH_BINS / max((uint64_t)1, totalCsvBytes));
        stitchBinSplits[stitchBinSplitCount++] = constrain(splitBin, 1, STITCH_GRAPH_BINS - 1);
      }
      if (w->segCsvBytes[s] == 0 || w->csvPaths[s][0] == '\0') continue;
      File cf = SD_MMC.open(w->csvPaths[s], FILE_READ);
      if (!cf) { segByteBase += w->segCsvBytes[s]; continue; }

      const auto& it = stitchItems[stitchOrderIdx[s]];
      bool firstLine = true;
      size_t lineLen = 0;
      uint64_t byteOff = 0;
      // Downsample very long CSVs cleanly (every row binned directly in RAM is already fast with 4KB chunks)
      while (true) {
        int nRead = cf.read((uint8_t*)w->chunk, sizeof(w->chunk));
        if (nRead <= 0) break;
        for (int i = 0; i < nRead; ++i) {
          char c = w->chunk[i];
          if (c == '\n') {
            w->line[lineLen] = '\0';
            if (firstLine) {
              firstLine = false;
            } else if (lineLen > 2) {
              uint64_t curByte = segByteBase + byteOff + (uint64_t)i;
              int b = (int)(curByte * STITCH_GRAPH_BINS / max((uint64_t)1, totalCsvBytes));
              if (b >= STITCH_GRAPH_BINS) b = STITCH_GRAPH_BINS - 1;
              float v = 0;
              if (stitchParseCsvField(w->line, 1, v) && v > 0 && v < 250) {
                w->hrSum[b] += v; w->hrCnt[b]++; stitchHasHr = true;
              }
              if (stitchParseCsvField(w->line, 2, v) && v >= 0 && v < 150) {
                w->spdSum[b] += v; w->spdCnt[b]++; stitchHasSpd = true;
              }
              if (it.sport == SPORT_RIDE && stitchParseCsvField(w->line, 3, v) && v >= 0 && v < 3000) {
                w->pwrSum[b] += v; w->pwrCnt[b]++; if (v > 0) stitchHasPwr = true;
              }
              if (stitchParseCsvField(w->line, 4, v) && v > 0 && v < 260) {
                w->cadSum[b] += v; w->cadCnt[b]++; stitchHasCad = true;
              }
              if (stitchParseCsvField(w->line, 7, v) && v > -500 && v < 9000) {
                w->altSum[b] += v; w->altCnt[b]++; stitchHasAlt = true;
              }
            }
            lineLen = 0;
          } else if (c != '\r' && lineLen < sizeof(w->line) - 1) {
            w->line[lineLen++] = c;
          }
        }
        byteOff += (uint64_t)nRead;
      }
      cf.close();
      segByteBase += w->segCsvBytes[s];
    }

    for (int i = 0; i < STITCH_GRAPH_BINS; ++i) {
      if (w->hrCnt[i]) { stitchHrBins[i] = w->hrSum[i] / w->hrCnt[i]; stitchHrTop = max(stitchHrTop, stitchHrBins[i]); }
      if (w->spdCnt[i]) { stitchSpdBins[i] = w->spdSum[i] / w->spdCnt[i]; stitchSpdTop = max(stitchSpdTop, stitchSpdBins[i]); }
      if (w->pwrCnt[i]) { stitchPwrBins[i] = w->pwrSum[i] / w->pwrCnt[i]; stitchPwrTop = max(stitchPwrTop, stitchPwrBins[i]); }
      if (w->cadCnt[i]) { stitchCadBins[i] = w->cadSum[i] / w->cadCnt[i]; stitchCadTop = max(stitchCadTop, stitchCadBins[i]); }
      if (w->altCnt[i]) {
        stitchAltBins[i] = w->altSum[i] / w->altCnt[i];
        stitchAltTop = max(stitchAltTop, stitchAltBins[i]);
        stitchAltMin = min(stitchAltMin, stitchAltBins[i]);
      }
    }
  }
  if (!stitchHasAlt) stitchAltMin = 0;
  stitchPreviewCacheKey = selKey;
  stitchPreviewCacheValid = true;
  Serial.printf("STITCH: Preview loaded in %lu ms (GPX %lu ms, CSV %lu ms)\n",
                (unsigned long)(millis() - tStartMs), (unsigned long)tGpxMs,
                (unsigned long)((millis() - tStartMs) - tGpxMs));
}

struct StitchFitBufWriter {
  File* fp = nullptr;
  uint8_t* buf = nullptr;
  size_t cap = 4096;
  size_t pos = 0;
  bool flush() {
    if (!fp || pos == 0) return true;
    size_t w = fp->write(buf, pos);
    bool ok = (w == pos);
    pos = 0;
    return ok;
  }
  bool write(const uint8_t* data, size_t len) {
    if (!fp || !buf) return false;
    if (len >= cap) {
      if (!flush()) return false;
      return fp->write(data, len) == len;
    }
    if (pos + len > cap && !flush()) return false;
    memcpy(buf + pos, data, len);
    pos += len;
    return true;
  }
};

static bool stitchFileWriteCb(void* ctx, const uint8_t* data, size_t len) {
  StitchFitBufWriter* bw = (StitchFitBufWriter*)ctx;
  return bw && bw->write(data, len);
}

static String stitchPickOutputStem(const String& firstFitPath) {
  String stem = stitchStripFitExt(firstFitPath);
  if (stem.lastIndexOf('/') < 0) stem = "/activities/" + stem;
  String cand = stem + "-stitched";
  if (!SD_MMC.exists(cand + ".fit")) return cand;
  for (int n = 2; n < 99; ++n) {
    String c2 = cand + "-" + String(n);
    if (!SD_MMC.exists(c2 + ".fit")) return c2;
  }
  return cand + "-" + String((unsigned long)millis());
}

static bool stitchStreamFitFile(const String& fitPath,
                                speedtracer::StitchFitWriter& writer,
                                uint8_t fitSportCode,
                                uint32_t& lastOutTs,
                                uint32_t& distOffsetCm,
                                uint32_t& cyclesOffset,
                                uint16_t& calOffset,
                                speedtracer::StitchFitAgg& outLapAgg,
                                uint32_t& outLapTimerSec) {
  File in = SD_MMC.open(fitPath, FILE_READ);
  if (!in || in.size() < 16) { if (in) in.close(); return false; }

  uint8_t hdr[14];
  if (in.read(hdr, 14) != 14 || hdr[8] != '.' || hdr[9] != 'F' || hdr[10] != 'I' || hdr[11] != 'T') {
    in.close();
    return false;
  }
  uint8_t hdrSize = hdr[0];
  uint32_t dataSize = speedtracer::readU32Le(hdr + 4);
  if (hdrSize > 14) in.seek(hdrSize);
  uint32_t dataEnd = (uint32_t)hdrSize + dataSize;
  if (dataEnd > in.size()) dataEnd = in.size();

  outLapAgg.reset(fitSportCode);
  outLapTimerSec = 0;

  struct FitStreamWork {
    speedtracer::StitchFitLocalDef defs[16];
    uint8_t payload[256];
    uint8_t inBuf[4096];
  };
  PsramScratch fsGuard(sizeof(FitStreamWork));
  if (!fsGuard.p) { in.close(); return false; }
  FitStreamWork* fw = (FitStreamWork*)fsGuard.p;
  memset(fw, 0, sizeof(FitStreamWork));

  uint32_t filePos = (uint32_t)in.position();
  size_t bufPos = 0, bufLen = 0;
  auto refill = [&]() -> bool {
    if (filePos >= dataEnd) return false;
    uint32_t rem = dataEnd - filePos;
    size_t want = min((size_t)sizeof(fw->inBuf), (size_t)rem);
    int n = in.read(fw->inBuf, want);
    if (n <= 0) return false;
    bufPos = 0; bufLen = (size_t)n;
    return true;
  };
  auto readByte = [&]() -> int {
    if (filePos >= dataEnd) return -1;
    if (bufPos >= bufLen && !refill()) return -1;
    filePos++;
    return fw->inBuf[bufPos++];
  };
  auto readBytes = [&](uint8_t* dst, size_t len) -> bool {
    size_t got = 0;
    while (got < len) {
      if (bufPos >= bufLen && !refill()) return false;
      size_t take = min(len - got, bufLen - bufPos);
      memcpy(dst + got, fw->inBuf + bufPos, take);
      bufPos += take; got += take; filePos += (uint32_t)take;
    }
    return true;
  };
  auto skipBytes = [&](size_t len) -> bool {
    size_t left = len;
    while (left > 0) {
      if (bufPos >= bufLen && !refill()) return false;
      size_t take = min(left, bufLen - bufPos);
      bufPos += take; left -= take; filePos += (uint32_t)take;
    }
    return true;
  };

  uint32_t lastLocalTs = 0;
  uint32_t segStartTs = 0;
  uint32_t segStartEvtTs = 0;
  uint32_t recCountBefore = 0;

  while (filePos < dataEnd) {
    int b = readByte();
    if (b < 0) break;
    uint8_t recHdr = (uint8_t)b;

    if (recHdr & 0x80U) {
      // Compressed timestamp data message
      uint8_t local = (recHdr >> 5) & 0x03U;
      uint8_t timeOff = recHdr & 0x1FU;
      if (!fw->defs[local].valid) break;
      uint16_t sz = fw->defs[local].dataSize;
      if (sz > sizeof(fw->payload) || !readBytes(fw->payload, sz)) break;
      uint32_t ts = lastLocalTs;
      uint32_t nextTs = (ts & ~0x1FUL) | timeOff;
      if (timeOff < (ts & 0x1FUL)) nextTs += 0x20UL;
      lastLocalTs = nextTs;
      if (fw->defs[local].globalMsg == 20) {
        speedtracer::StitchFitRecord r;
        speedtracer::decodeFitRecord(fw->defs[local], fw->payload, r);
        if (r.timestamp == 0xFFFFFFFFUL) r.timestamp = nextTs;
        speedtracer::offsetFitRecord(r, lastOutTs, distOffsetCm, cyclesOffset, calOffset);
        if (recCountBefore == 0) {
          segStartTs = r.timestamp;
          segStartEvtTs = r.timestamp;
          writer.writeEvent(segStartEvtTs, 0); // timer start
        }
        writer.writeRecord(r);
        outLapAgg.addRecord(r);
        recCountBefore++;
      }
      continue;
    }

    if (recHdr & 0x40U) {
      // Definition message
      bool hasDev = (recHdr & 0x20U) != 0;
      uint8_t local = recHdr & 0x0FU;
      uint8_t meta[5];
      if (!readBytes(meta, 5)) break;
      bool be = (meta[1] != 0);
      uint16_t globalMsg = be ? speedtracer::readU16Be(meta + 2) : speedtracer::readU16Le(meta + 2);
      uint8_t nf = meta[4];

      speedtracer::StitchFitLocalDef& d = fw->defs[local];
      d.valid = true;
      d.bigEndian = be;
      d.globalMsg = globalMsg;
      d.numFields = min((uint8_t)32, nf);
      d.dataSize = 0;

      for (uint8_t i = 0; i < nf; ++i) {
        uint8_t fbuf[3];
        if (!readBytes(fbuf, 3)) { d.valid = false; break; }
        d.dataSize += fbuf[1];
        if (i < 32) {
          d.fields[i].num = fbuf[0];
          d.fields[i].size = fbuf[1];
          d.fields[i].baseType = fbuf[2];
        }
      }
      if (hasDev && d.valid) {
        int nd = readByte();
        if (nd < 0) { d.valid = false; break; }
        for (int i = 0; i < nd; ++i) {
          uint8_t db[3];
          if (!readBytes(db, 3)) { d.valid = false; break; }
          d.dataSize += db[1];
        }
      }
      continue;
    }

    // Normal data message
    uint8_t local = recHdr & 0x0FU;
    if (!fw->defs[local].valid) break;
    uint16_t sz = fw->defs[local].dataSize;
    if (sz > sizeof(fw->payload)) {
      if (!skipBytes(sz)) break;
      continue;
    }
    if (!readBytes(fw->payload, sz)) break;

    if (fw->defs[local].globalMsg == 20) {
      speedtracer::StitchFitRecord r;
      speedtracer::decodeFitRecord(fw->defs[local], fw->payload, r);
      if (r.timestamp != 0xFFFFFFFFUL) lastLocalTs = r.timestamp;
      speedtracer::offsetFitRecord(r, lastOutTs, distOffsetCm, cyclesOffset, calOffset);
      if (recCountBefore == 0) {
        segStartTs = r.timestamp;
        segStartEvtTs = r.timestamp;
        writer.writeEvent(segStartEvtTs, 0); // timer start
      }
      writer.writeRecord(r);
      outLapAgg.addRecord(r);
      recCountBefore++;
    } else if (fw->defs[local].globalMsg == 18 || fw->defs[local].globalMsg == 19) {
      // Capture source session/lap timer time if available (field 8 = total_timer_time ms)
      uint16_t off = 0;
      for (uint8_t i = 0; i < fw->defs[local].numFields; ++i) {
        const auto& f = fw->defs[local].fields[i];
        if (f.num == 8 && f.size == 4) {
          uint32_t ms = speedtracer::readFitFieldU(fw->payload + off, 4, fw->defs[local].bigEndian);
          if (ms != 0xFFFFFFFFUL && ms > outLapTimerSec * 1000UL) outLapTimerSec = ms / 1000UL;
        }
        off += f.size;
      }
    }
  }
  in.close();

  if (outLapAgg.recordCount == 0) return false;
  writer.writeEvent(outLapAgg.lastTs, 1); // timer stop (pause marker between stitched segments)
  if (outLapTimerSec == 0) {
    outLapTimerSec = (outLapAgg.lastTs > segStartTs) ? (outLapAgg.lastTs - segStartTs) : outLapAgg.recordCount;
  }

  // Advance cumulative offsets for the next stitched ride
  if (outLapAgg.maxDistCm > distOffsetCm) distOffsetCm = outLapAgg.maxDistCm;
  if (outLapAgg.maxCycles > cyclesOffset) cyclesOffset = outLapAgg.maxCycles;
  if (outLapAgg.maxCal > calOffset) calOffset = outLapAgg.maxCal;
  return !writer.failed;
}

static bool stitchStreamGpxBody(const String& gpxPath, File& outGpx) {
  File in = SD_MMC.open(gpxPath, FILE_READ);
  if (!in) return false;
  const int CHUNK = 4096;
  PsramScratch guard(CHUNK + 128);
  char* buf = guard.p;
  if (!buf) { in.close(); return false; }

  // Find first "<trkseg" and copy up to last "</trkseg>"
  bool started = false;
  bool wroteAny = false;
  int carry = 0;
  while (true) {
    int n = in.read((uint8_t*)(buf + carry), CHUNK - carry);
    if (n <= 0 && carry == 0) break;
    int tot = carry + (n > 0 ? n : 0);
    buf[tot] = '\0';
    int pos = 0;

    if (!started) {
      char* ts = strstr(buf, "<trkseg");
      if (ts) {
        char* gt = strchr(ts, '>');
        if (gt) {
          pos = (int)(gt - buf) + 1;
          started = true;
        } else {
          pos = (int)(ts - buf);
        }
      } else {
        // Keep small tail in case "<trkseg" spans chunks
        pos = max(0, tot - 16);
      }
    }

    if (started) {
      char* te = strstr(buf + pos, "</trk>");
      if (!te) te = strstr(buf + pos, "</gpx>");
      if (te) {
        // Strip trailing "</trkseg>" if present right before "</trk>"
        int len = (int)(te - (buf + pos));
        if (len > 0) {
          char saveC = buf[pos + len];
          buf[pos + len] = '\0';
          char* lastSeg = nullptr;
          char* p = buf + pos;
          while ((p = strstr(p, "</trkseg>")) != nullptr) { lastSeg = p; p += 9; }
          if (lastSeg) len = (int)(lastSeg - (buf + pos));
          buf[pos + len] = saveC;
          if (len > 0) { outGpx.write((const uint8_t*)(buf + pos), len); wroteAny = true; }
        }
        break;
      }
      int safeLen = (n > 0) ? max(0, tot - pos - 24) : (tot - pos);
      if (safeLen > 0) {
        outGpx.write((const uint8_t*)(buf + pos), safeLen);
        wroteAny = true;
        pos += safeLen;
      }
    }

    if (n <= 0) break;
    carry = tot - pos;
    if (carry > 0 && pos > 0) memmove(buf, buf + pos, carry);
    else if (pos == 0 && carry >= CHUNK) carry = 0;
  }
  in.close();
  return wroteAny;
}

static bool stitchStreamCsvBody(const String& csvPath, File& outCsv, uint32_t& secOffset, uint32_t& stepsOffset, bool isFoot) {
  File in = SD_MMC.open(csvPath, FILE_READ);
  if (!in) return false;
  struct CsvWork {
    char inChunk[4096];
    char outChunk[4096];
    char line[256];
    char tmp[288];
  };
  PsramScratch guard(sizeof(CsvWork));
  if (!guard.p) { in.close(); return false; }
  CsvWork* cw = (CsvWork*)guard.p;
  size_t outPos = 0;
  auto flushOut = [&]() {
    if (outPos > 0) {
      outCsv.write((const uint8_t*)cw->outChunk, outPos);
      outPos = 0;
    }
  };
  auto appendOut = [&](const char* s, size_t len) {
    if (len >= sizeof(cw->outChunk)) { flushOut(); outCsv.write((const uint8_t*)s, len); return; }
    if (outPos + len > sizeof(cw->outChunk)) flushOut();
    memcpy(cw->outChunk + outPos, s, len);
    outPos += len;
  };

  bool first = true;
  uint32_t maxSec = 0;
  uint32_t maxSteps = 0;
  bool wroteAny = false;
  size_t lineLen = 0;

  auto emitLine = [&]() {
    cw->line[lineLen] = '\0';
    if (first) { first = false; lineLen = 0; return; }
    if (lineLen < 3) { lineLen = 0; return; }
    char* comma = strchr(cw->line, ',');
    if (!comma) { lineLen = 0; return; }
    uint32_t sec = (uint32_t)strtoul(cw->line, nullptr, 10);
    uint32_t outSec = sec + secOffset;
    if (sec > maxSec) maxSec = sec;

    if (!isFoot) {
      int n = snprintf(cw->tmp, sizeof(cw->tmp), "%lu%s\n", (unsigned long)outSec, comma);
      if (n > 0) appendOut(cw->tmp, (size_t)min(n, (int)sizeof(cw->tmp) - 1));
    } else {
      int col = 0;
      const char* p = cw->line;
      int n = snprintf(cw->tmp, sizeof(cw->tmp), "%lu", (unsigned long)outSec);
      while (n < (int)sizeof(cw->tmp) - 16) {
        const char* next = strchr(p, ',');
        if (!next) break;
        col++;
        p = next + 1;
        cw->tmp[n++] = ',';
        const char* end = strchr(p, ',');
        size_t flen = end ? (size_t)(end - p) : strlen(p);
        if (col == 5 && flen > 0) {
          uint32_t st = (uint32_t)strtoul(p, nullptr, 10);
          if (st > maxSteps) maxSteps = st;
          n += snprintf(cw->tmp + n, sizeof(cw->tmp) - (size_t)n, "%lu", (unsigned long)(st + stepsOffset));
        } else if (flen > 0) {
          size_t cp = min(flen, sizeof(cw->tmp) - (size_t)n - 2);
          memcpy(cw->tmp + n, p, cp);
          n += (int)cp;
        }
      }
      cw->tmp[n++] = '\n';
      appendOut(cw->tmp, (size_t)n);
    }
    wroteAny = true;
    lineLen = 0;
  };

  while (true) {
    int nRead = in.read((uint8_t*)cw->inChunk, sizeof(cw->inChunk));
    if (nRead <= 0) break;
    for (int i = 0; i < nRead; ++i) {
      char c = cw->inChunk[i];
      if (c == '\n') emitLine();
      else if (c != '\r' && lineLen < sizeof(cw->line) - 1) cw->line[lineLen++] = c;
    }
  }
  if (lineLen > 0) emitLine();
  flushOut();
  in.close();
  secOffset += maxSec + 1UL;
  if (isFoot) stepsOffset += maxSteps;
  return wroteAny;
}

static void stitchRemoveCompanionSet(const String& fitPath, const String& protectStem, int& deletedCount) {
  static const char* kExts[] = {".fit", ".gpx", ".csv", ".summary.json", ".journal", ".journal.done"};
  String base = fitPath;
  int dot = base.lastIndexOf('.');
  if (dot > 0) base = base.substring(0, dot);
  String protectBase = protectStem;

  auto wipeBase = [&](const String& stem) {
    if (!stem.length() || stem == protectBase) return;
    for (const char* ext : kExts) {
      String p = stem + ext;
      if (SD_MMC.exists(p)) {
        if (SD_MMC.remove(p) && strcmp(ext, ".fit") == 0) deletedCount++;
      }
    }
  };

  wipeBase(base);
  // If we stitched a "-recovered.fit", also remove its un-recovered twin so it won't reappear in My Activities
  String lowBase = base; lowBase.toLowerCase();
  if (lowBase.endsWith("-recovered")) {
    wipeBase(base.substring(0, base.length() - 10));
  }
}

static bool stitcherExecute(bool deleteOriginals) {
  stitchLastOk = false;
  stitchLastDeleted = deleteOriginals;
  stitchLastDeletedCount = 0;
  stitchLastOutPath = "";
  stitchLastSummaryMsg = "";

  if (!sdOk || stitchOrderCount < 2 || !stitchItems) {
    stitchLastSummaryMsg = "Need 2+ activities";
    return false;
  }

  String firstPath = String(stitchItems[stitchOrderIdx[0]].path);
  String outStem = stitchPickOutputStem(firstPath);
  String outFit = outStem + ".fit";
  String outGpx = outStem + ".gpx";
  String outCsv = outStem + ".csv";
  String outSum = outStem + ".summary.json";

  uint8_t fitSportCode = (stitchSelectedSport == SPORT_WALK) ? 11 : (stitchSelectedSport == SPORT_RUN ? 1 : 2);
  bool isFoot = (stitchSelectedSport == SPORT_WALK || stitchSelectedSport == SPORT_RUN);

  // 1) Stream stitched .fit
  File fitF = SD_MMC.open(outFit, FILE_WRITE);
  if (!fitF) { stitchLastSummaryMsg = "FIT write failed"; return false; }

  PsramScratch outBufGuard(4096);
  if (!outBufGuard.p) { fitF.close(); SD_MMC.remove(outFit); stitchLastSummaryMsg = "Memory unavailable"; return false; }
  StitchFitBufWriter bw;
  bw.fp = &fitF;
  bw.buf = (uint8_t*)outBufGuard.p;
  bw.cap = 4096;
  bw.pos = 0;

  speedtracer::StitchFitWriter writer;
  writer.writeFn = stitchFileWriteCb;
  writer.ctx = &bw;

  uint32_t startFitTs = (stitchItems[stitchOrderIdx[0]].startEpoch > speedtracer::kStitchFitEpochOffset)
                          ? (stitchItems[stitchOrderIdx[0]].startEpoch - speedtracer::kStitchFitEpochOffset)
                          : fitNow();
  writer.begin(startFitTs);

  uint32_t lastOutTs = 0;
  uint32_t distOffCm = 0, cyclesOff = 0;
  uint16_t calOff = 0;
  struct ExecWork {
    speedtracer::StitchFitAgg totalAgg;
    speedtracer::StitchFitAgg lapAggs[STITCH_MAX_SELECTED];
    speedtracer::StitchFitAgg tmpLap;
    uint32_t lapTimers[STITCH_MAX_SELECTED];
  };
  PsramScratch execGuard(sizeof(ExecWork));
  if (!execGuard.p) { fitF.close(); SD_MMC.remove(outFit); stitchLastSummaryMsg = "Memory unavailable"; return false; }
  ExecWork* ew = (ExecWork*)execGuard.p;
  ew->totalAgg.reset(fitSportCode);
  memset(ew->lapTimers, 0, sizeof(ew->lapTimers));
  auto& totalAgg = ew->totalAgg;
  auto& lapAggs = ew->lapAggs;
  auto& lapTimers = ew->lapTimers;
  uint32_t totalTimerSec = 0;
  int validLaps = 0;

  for (int s = 0; s < stitchOrderCount; ++s) {
    String srcFit = String(stitchItems[stitchOrderIdx[s]].path);
    uint32_t prevDist = distOffCm;
    uint32_t prevCyc = cyclesOff;
    uint16_t prevCal = calOff;
    uint32_t lTimer = 0;
    if (stitchStreamFitFile(srcFit, writer, fitSportCode, lastOutTs, distOffCm, cyclesOff, calOff, ew->tmpLap, lTimer)) {
      if (stitchItems[stitchOrderIdx[s]].elapsedSec > lTimer) lTimer = stitchItems[stitchOrderIdx[s]].elapsedSec;
      totalAgg.mergeFrom(ew->tmpLap, true);
      // Lap message totals must reflect only THIS segment, not the cumulative offset from prior segments
      ew->tmpLap.maxDistCm = (ew->tmpLap.maxDistCm >= prevDist) ? (ew->tmpLap.maxDistCm - prevDist) : 0;
      ew->tmpLap.maxCycles = (ew->tmpLap.maxCycles >= prevCyc) ? (ew->tmpLap.maxCycles - prevCyc) : 0;
      ew->tmpLap.maxCal = (ew->tmpLap.maxCal >= prevCal) ? (uint16_t)(ew->tmpLap.maxCal - prevCal) : 0;
      lapAggs[validLaps] = ew->tmpLap;
      lapTimers[validLaps] = lTimer;
      totalTimerSec += lTimer;
      validLaps++;
    }
  }

  if (validLaps == 0 || writer.failed) {
    fitF.close();
    SD_MMC.remove(outFit);
    stitchLastSummaryMsg = "No valid FIT records";
    return false;
  }

  writer.writeEvent(totalAgg.lastTs, 4); // final timer stop_all
  for (int i = 0; i < validLaps; ++i) {
    writer.writeSummary(false, lapAggs[i], lapTimers[i] * 1000UL, (uint32_t)validLaps);
  }
  writer.writeSummary(true, totalAgg, totalTimerSec * 1000UL, (uint32_t)validLaps);
  writer.writeActivityFooter(totalAgg.lastTs, totalTimerSec * 1000UL, fitLocalTimestamp(totalAgg.lastTs));
  writer.writeBodyCrc();
  if (!bw.flush()) writer.failed = true;

  uint8_t patchedHdr[14];
  writer.buildHeader(patchedHdr);
  // Note: body CRC (2 bytes) was already included in bytesWritten; subtract 2 from header body size!
  uint32_t bodyOnly = (writer.bytesWritten >= 16) ? (writer.bytesWritten - 16) : 0;
  speedtracer::writeU32Le(patchedHdr + 4, bodyOnly);
  speedtracer::writeU16Le(patchedHdr + 12, speedtracer::stitchFitCrcBuf(patchedHdr, 12, 0));

  bool fitOk = !writer.failed && fitF.seek(0) && fitF.write(patchedHdr, 14) == 14;
  fitF.flush();
  size_t finalFitSize = fitF.size();
  fitF.close();

  if (!fitOk || finalFitSize < 128) {
    SD_MMC.remove(outFit);
    stitchLastSummaryMsg = "FIT verify failed";
    return false;
  }

  // 2) Stream stitched .gpx with <trkseg> breaks between rides
  File gpxF = SD_MMC.open(outGpx, FILE_WRITE);
  if (gpxF) {
    gpxF.print("<?xml version=\"1.0\"?><gpx version=\"1.1\" creator=\"CycloComp\" xmlns=\"http://www.topografix.com/GPX/1/1\"><trk><trkseg>\n");
    for (int s = 0; s < stitchOrderCount; ++s) {
      String srcGpx = stitchCompanionPath(String(stitchItems[stitchOrderIdx[s]].path), ".gpx");
      if (!srcGpx.length()) continue;
      if (s > 0) gpxF.print("</trkseg>\n<trkseg>\n");
      stitchStreamGpxBody(srcGpx, gpxF);
    }
    gpxF.println("</trkseg></trk></gpx>");
    gpxF.flush();
    gpxF.close();
  }

  // 3) Stream stitched .csv preserving exact 15-column SpeedTracer schema
  File csvF = SD_MMC.open(outCsv, FILE_WRITE);
  if (csvF) {
    csvF.println("seconds,heart_rate_bpm,speed_kmh,power_w,cadence,steps,stride_m,altitude_m,grade_pct,pressure_pa,baseline_pa,baseline_src,gps_alt_m,gps_vacc_m,baro_temp_c");
    uint32_t secOff = 0, stepsOff = 0;
    for (int s = 0; s < stitchOrderCount; ++s) {
      String srcCsv = stitchCompanionPath(String(stitchItems[stitchOrderIdx[s]].path), ".csv");
      if (!srcCsv.length()) continue;
      stitchStreamCsvBody(srcCsv, csvF, secOff, stepsOff, isFoot);
    }
    csvF.flush();
    csvF.close();
  }

  // 4) Write recomputed .summary.json matching activity_archive.h
  JsonDocument sumDoc;
  uint32_t startEp = (totalAgg.firstTs > 0) ? (totalAgg.firstTs + speedtracer::kStitchFitEpochOffset) : stitchItems[stitchOrderIdx[0]].startEpoch;
  uint32_t endEp = (totalAgg.lastTs > 0) ? (totalAgg.lastTs + speedtracer::kStitchFitEpochOffset) : stitchItems[stitchOrderIdx[stitchOrderCount - 1]].endEpoch;
  if (startEp > 946684800UL) sumDoc["startEpoch"] = startEp;
  if (endEp > 946684800UL) sumDoc["completedEpoch"] = endEp;
  sumDoc["sport"] = (stitchSelectedSport == SPORT_WALK) ? "walk" : ((stitchSelectedSport == SPORT_RUN) ? "run" : "ride");
  float distKm = (totalAgg.maxDistCm > 0) ? ((float)totalAgg.maxDistCm / 100000.0f) : stitchTotalDistKm;
  sumDoc["distanceKm"] = distKm;
  sumDoc["seconds"] = totalTimerSec;
  if (totalTimerSec > 0) sumDoc["avgSpeedKmh"] = distKm / ((float)totalTimerSec / 3600.0f);
  if (totalAgg.spdCount > 0) sumDoc["maxSpeedKmh"] = ((float)totalAgg.maxSpdMmS / 1000.0f) * 3.6f;
  if (totalAgg.hasAlt) {
    sumDoc["elevationGainM"] = (float)totalAgg.ascentM;
    sumDoc["elevationLossM"] = (float)totalAgg.descentM;
  }
  if (isFoot && totalAgg.maxCycles > 0) sumDoc["steps"] = totalAgg.maxCycles * 2UL;
  if (totalAgg.cadCount > 0) {
    float mult = isFoot ? 2.0f : 1.0f;
    sumDoc["avgCadence"] = (float)(totalAgg.cadSum / (double)totalAgg.cadCount) * mult;
    sumDoc["maxCadence"] = totalAgg.cadMax * mult;
  }
  if (totalAgg.hrCount > 0) {
    sumDoc["avgHeartRate"] = (float)totalAgg.hrSum / (float)totalAgg.hrCount;
    sumDoc["maxHeartRate"] = totalAgg.hrMax;
    if (totalAgg.hrMin < 255) sumDoc["minHeartRate"] = totalAgg.hrMin;
  }
  if (!isFoot && totalAgg.pwrCount > 0) {
    sumDoc["avgPowerW"] = (float)totalAgg.pwrSum / (float)totalAgg.pwrCount;
    sumDoc["maxPowerW"] = totalAgg.pwrMax;
  }
  if (totalAgg.maxCal > 0) sumDoc["caloriesEstimate"] = (float)totalAgg.maxCal;
  sumDoc["stitchedCount"] = validLaps;

  File sf = SD_MMC.open(outSum, FILE_WRITE);
  if (sf) { serializeJson(sumDoc, sf); sf.flush(); sf.close(); }

  // 5) Only delete originals AFTER output .fit is flushed and verified non-empty
  if (deleteOriginals) {
    for (int s = 0; s < stitchOrderCount; ++s) {
      stitchRemoveCompanionSet(String(stitchItems[stitchOrderIdx[s]].path), outStem, stitchLastDeletedCount);
    }
  }

  stitchPreviewCacheValid = false;
  stitchLastOk = true;
  stitchLastOutPath = outFit;
  stitchLastSummaryMsg = String(distKm, 2) + " km • " + String(validLaps) + " " + stitchSportWord(stitchSelectedSport, true);
  return true;
}
