// UART RX44/TX43 and shared I2C SDA11/SCL10 verified against Waveshare connector table.
#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_ST7789.h>
#include <Adafruit_MCP23X17.h>
#include <Adafruit_BMP3XX.h>
#include <Adafruit_GFX.h>
#include <TinyGPSPlus.h>

#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <atomic>
#include "altitude_reference.h"
#include <SD_MMC.h>
#include <math.h>
#include <time.h>
#include <sys/time.h>
#include "geprc.h"
#include "rtc_clock.h"
#include "qmi8658.h"
#include "virtual_power.h"
#include "boot_logo.h"
#include "web_assets.h"
#include "smooth_fonts.h"
#include <esp_sleep.h>
#include <esp_heap_caps.h>
#include <esp32-hal-psram.h>
#if CONFIG_IDF_TARGET_ESP32S3
#include "HWCDC.h"
#endif

// Waveshare ESP32-S3-Touch-LCD-2.8 V2 with CST3530 touch.
#define GPS_RX_PIN 44
#define GPS_TX_PIN 43
#define COMPASS_SDA 11
#define COMPASS_SCL 10
#define SD_SCK_PIN 14
#define SD_MOSI_PIN 17
#define SD_MISO_PIN 16
#define SD_CS_PIN 21
#define RMT_UP 0
#define RMT_DN 1
#define RMT_LT 2
#define RMT_RT 3
#define DISP_W 240
#define DISP_H 320
#define BLACK ST77XX_BLACK
#define WHITE ST77XX_WHITE
// ─── Data structures ─────────────────────────────────────────────────────────
static speedtracer::AltitudeReference s_altRef;
static float dynamicSeaLevelPa = 0.0f;
static bool altCalibrated = false;
static bool userAltCalibrated = false;
static std::atomic<float> s_pendingWeatherMslPa{0.0f};
static float s_lastSavedSeaPa = 0.0f;
static uint32_t s_lastSavedSeaMs = 0;
static float s_rideElevSeaLevelPa = 0.0f;
static float s_rideElevTrackAltM = 0.0f;
static bool  s_hasRideElevTrackAlt = false;
static uint32_t pressureSampleMs = 0;
static float lastPressurePa = 0.0f;
static float lastBaroTempC = NAN;
static float lastBaroAltM = 0.0f;
static bool  hasLastBaroAlt = false;

static inline bool isWallClockValid(int64_t& outEpochSec) {
  time_t t = time(nullptr);
  if ((int64_t)t >= 1704067200LL) {
    outEpochSec = (int64_t)t;
    return true;
  }
  outEpochSec = 0;
  return false;
}

static inline void syncLegacyAltitudeGlobals() {
  dynamicSeaLevelPa = s_altRef.seaLevelPa();
  altCalibrated = s_altRef.hasDisplayBaseline();
  int64_t ep = 0;
  bool epOk = isWallClockValid(ep);
  userAltCalibrated = (s_altRef.source() == speedtracer::BaselineSource::MANUAL &&
                       !s_altRef.isExpired(ep, epOk, millis()));
}

static void logBaselineChange(const speedtracer::BaselineChangeInfo& info) {
  if (!info.sourceChanged && !info.snapped) return;
  Serial.printf("ALT_REF: %s -> %s %.1f -> %.1f Pa (%s)\n",
                speedtracer::baselineSourceName(info.prevSource),
                speedtracer::baselineSourceName(info.newSource),
                info.prevSeaLevelPa, info.newSeaLevelPa,
                info.reason ? info.reason : "");
}

static void saveSeaLevelPressure(float seaLevelPa) {
  if (!(seaLevelPa >= 87000.0f && seaLevelPa <= 112000.0f)) return;
  if (fabsf(seaLevelPa - s_lastSavedSeaPa) >= 5.0f &&
      (millis() - s_lastSavedSeaMs > 300000UL || s_lastSavedSeaMs == 0)) {
    s_lastSavedSeaPa = seaLevelPa;
    s_lastSavedSeaMs = millis();
    Preferences p;
    if (p.begin("cyclo", false)) {
      p.putFloat("seaLevelPa", seaLevelPa);
      p.putBool("altCal", altCalibrated);
      p.putBool("userAltCal", userAltCalibrated);
      p.putUChar("seaSrc", static_cast<uint8_t>(s_altRef.source()));
      p.putLong64("seaEpoch", s_altRef.hasValidEpoch() ? s_altRef.timestampEpochSec() : 0LL);
      p.end();
    }
  }
}

void updateSeaLevelBaseline(float seaLevelPa, bool forceSnap = false) {
  (void)forceSnap;
  if (seaLevelPa >= 87000.0f && seaLevelPa <= 112000.0f) {
    int64_t ep = 0;
    bool epOk = isWallClockValid(ep);
    speedtracer::BaselineChangeInfo info;
    if (s_altRef.updateFromWeather(seaLevelPa, ep, epOk, millis(), &info)) {
      syncLegacyAltitudeGlobals();
      logBaselineChange(info);
      saveSeaLevelPressure(dynamicSeaLevelPa);
    }
  }
}

void updateSeaLevelBaselineFromWeather(float pMslPa) {
  // WeatherService queries Open-Meteo current.pressure_msl (mean-sea-level pressure), not station surface_pressure.
  // Queue atomically from Core 0 worker; consumed on Core 1 in loop() so s_altRef & NVS stay single-owner.
  if (isfinite(pMslPa) && pMslPa >= 87000.0f && pMslPa <= 112000.0f) {
    s_pendingWeatherMslPa.store(pMslPa, std::memory_order_release);
  }
}

bool calibrateAltitudeTo(float targetAltM);

struct RideData {
  float    speedKmh     = 0;
  float    distanceKm   = 0;
  float    altM         = NAN;
  float    elevationGainM = 0;
  float    elevationLossM = 0;
  float    gradePercent = 0;
  float    lat          = 0, lon = 0;
  int      cadenceRpm   = 0;
  int      powerW       = 0;
  float    vo2est       = 0;
  int      heading      = 0;
  uint32_t elapsedSec   = 0;
  float    avgSpeedKmh  = 0;
  float    maxSpeedKmh  = 0;
  int      maxPowerW    = 0;
  bool     gpsFixed     = false;
  uint32_t stepCount    = 0;
  int      stepCadenceSpm = 0;
  float    strideLengthM = 0.0f;
  float    walkingPaceMinKm = 0.0f;
};

struct Config {
  float gearRatio       = 50.0f / 17.0f;
  float wheelCircumM    = 2.096f;
  float riderMassKg     = 75.0f;
  float bikeMassKg      = 10.0f;
  float vpCda           = 0.38f;
  float vpCrr           = 0.005f;
  float vpLoss          = 0.03f;
  float maxSpeedKmh     = 60.0f;
  float maxSpeedRide    = 60.0f;
  float maxSpeedRun     = 20.0f;
  float maxSpeedWalk    = 10.0f;
  int   countdownSec    = 3;
  int   targetCalories  = 1200;
  float maxPowerW       = 400.0f;
  float maxCadRpm       = 120.0f;
  float vo2maxManual    = 0.0f;
  float ageYears=0, restingHR=0, maximumHR=0;
  int calorieSex=0; // 0 unset, 1 male equation, 2 female equation
  bool massConfirmed=false;
  float targetDistanceKm= 0.0f;   // 0 = no target set
  float altDynK         = 0.0f;   // Optional wind/dynamic pressure factor k (Pa / (m/s)^2); 0 = off
};

struct SensorFlags {
  bool  cadencePhysical = false;
  bool  speedPhysical   = false;
  int   physCadenceRpm  = 0;
  float physSpeedKmh    = 0;
};

struct NavState {
  float destLat         = 0, destLon = 0;
  bool  hasDestination  = false;
  float remainDistKm    = 0;
  int   bearingDeg      = 0;
  int   routeIndex      = 0;
};

struct Btn {
  uint8_t  pin;
  bool     last    = HIGH;
  uint32_t lastMs  = 0;
  bool     pressed = false;
};

struct RoutePoint { float lat, lon; };
struct TrackPoint  { float lat, lon, alt; uint32_t sec; };

enum Screen { SCR_DASH, SCR_METRICS, SCR_MAP, SCR_CONTROLS, SCR_COUNT };
bool darkTheme=false;
enum AppsLayoutMode : uint8_t {
  APPS_LAYOUT_GRID = 0,
  APPS_LAYOUT_LIST = 1,
  APPS_LAYOUT_HONEYCOMB = 2
};
bool appsListView=false;
uint8_t appsLayoutMode=APPS_LAYOUT_GRID;

#include "custom_icon_masks.h"

enum SportMode : uint8_t {
  SPORT_RIDE = 0,
  SPORT_RUN  = 1,
  SPORT_WALK = 2
};
SportMode sportMode = SPORT_RIDE;
bool runningMode = false;

static inline bool isRide() { return sportMode == SPORT_RIDE; }
static inline bool isRun()  { return sportMode == SPORT_RUN; }
static inline bool isWalk() { return sportMode == SPORT_WALK; }
static inline bool isFootSport() { return sportMode == SPORT_RUN || sportMode == SPORT_WALK; }

static inline void cycleSportMode() {
  if (sportMode == SPORT_RIDE) sportMode = SPORT_RUN;
  else if (sportMode == SPORT_RUN) sportMode = SPORT_WALK;
  else sportMode = SPORT_RIDE;
  runningMode = (sportMode == SPORT_RUN);
}

static inline CustomIcon currentSportIcon() {
  if (sportMode == SPORT_WALK) return CustomIcon::walkIconLarge;
  if (sportMode == SPORT_RUN)  return CustomIcon::runIconLarge;
  return CustomIcon::bikeIconLarge;
}

static inline CustomIcon currentSportSmallIcon() {
  if (sportMode == SPORT_WALK) return CustomIcon::walkIcon;
  if (sportMode == SPORT_RUN)  return CustomIcon::runIcon;
  return CustomIcon::bikeIcon;
}

// Manual Pause Auto-Resume Confirmation Prompt
bool s_manualResumePromptOpen = false;
uint32_t s_manualResumePromptStartMs = 0;
float s_manualPauseAnchorLat = 0.0f;
float s_manualPauseAnchorLon = 0.0f;
uint32_t s_manualPauseStepsAnchor = 0;

uint32_t uiRevision=0;
extern int appsScroll;

// ─── Globals ─────────────────────────────────────────────────────────────────

// Forward declarations
static void drawArcOutline(int cx, int cy, int r, int startDeg, int endDeg);
static const char* cardinalStr(int hdg);

SPIClass lcdSPI(FSPI);
// Compose off-screen, then transfer only changed 16x16 tiles. Never clear
// the physical LCD between frames (the old direct clear caused visible wipes).
// High-performance 32-bit parallel bit-mask RGB565 alpha blend (a in 0..15).
// Red & Blue channels blend simultaneously in one 32-bit register; hardware division by 15
// is replaced with reciprocal multiplication (* 4370 >> 16).
static inline uint16_t blendText(uint16_t fg, uint16_t bg, int a) {
  if (a >= 15) return fg;
  if (a <= 0) return bg;
  int invA = 15 - a;

  uint32_t fgRB = fg & 0xF81F;
  uint32_t bgRB = bg & 0xF81F;
  uint32_t fgG  = (fg >> 5) & 0x3F;
  uint32_t bgG  = (bg >> 5) & 0x3F;

  uint32_t rb = fgRB * a + bgRB * invA;
  uint32_t r = (((rb >> 11) + 7) * 4370) >> 16;
  uint32_t b = (((rb & 0x1FF) + 7) * 4370) >> 16;
  uint32_t g = ((fgG * a + bgG * invA + 7) * 4370) >> 16;

  return (r << 11) | (g << 5) | b;
}

struct MapProjectedSeg {
  float x0, y0, x1, y1;
  uint8_t fillW;
};
static MapProjectedSeg* s_sharedRoadFills = nullptr;
static int s_sharedRoadFillsCap = 0;

// Shared subpixel anti-aliased circle fill using distance field coverage (0..15 alpha).
static void mapFillCircleAA(uint16_t* fb, float cx, float cy, float r, uint16_t color,
                            int clipX1 = 0, int clipY1 = 0, int clipX2 = DISP_W - 1, int clipY2 = DISP_H - 1) {
  if (!fb || r <= 0.0f) return;
  float innerR = fmaxf(0.0f, r - 0.5f);
  float outerR = r + 0.5f;
  float innerR2 = innerR * innerR;
  float outerR2 = outerR * outerR;
  float invFringe = 15.0f / (outerR - innerR);

  int xStart = max(clipX1, (int)floorf(cx - outerR));
  int xEnd   = min(clipX2, (int)ceilf(cx + outerR));
  int yStart = max(clipY1, (int)floorf(cy - outerR));
  int yEnd   = min(clipY2, (int)ceilf(cy + outerR));
  if (xStart > xEnd || yStart > yEnd) return;

  for (int py = yStart; py <= yEnd; py++) {
    float dy = py - cy;
    float dy2 = dy * dy;
    uint16_t* row = fb + py * DISP_W;
    for (int px = xStart; px <= xEnd; px++) {
      float dx = px - cx;
      float d2 = dx * dx + dy2;
      if (d2 >= outerR2) continue;
      if (d2 <= innerR2) {
        row[px] = color;
      } else {
        int a = (int)lroundf((outerR - sqrtf(d2)) * invFringe);
        if (a > 0) row[px] = (a >= 15) ? color : blendText(color, row[px], a);
      }
    }
  }
}

// Shared subpixel anti-aliased 1px circle outline using distance-to-rim coverage.
static void mapStrokeCircleAA(uint16_t* fb, float cx, float cy, float r, uint16_t color,
                              int clipX1 = 0, int clipY1 = 0, int clipX2 = DISP_W - 1, int clipY2 = DISP_H - 1) {
  if (!fb || r <= 0.0f) return;
  float strokeHalf = 0.95f;
  float rIn = fmaxf(0.0f, r - strokeHalf);
  float rOut = r + strokeHalf;
  float rIn2 = rIn * rIn;
  float rOut2 = rOut * rOut;
  float invStroke = 15.0f / strokeHalf;

  int xStart = max(clipX1, (int)floorf(cx - rOut));
  int xEnd   = min(clipX2, (int)ceilf(cx + rOut));
  int yStart = max(clipY1, (int)floorf(cy - rOut));
  int yEnd   = min(clipY2, (int)ceilf(cy + rOut));
  if (xStart > xEnd || yStart > yEnd) return;

  for (int py = yStart; py <= yEnd; py++) {
    float dy = py - cy;
    float dy2 = dy * dy;
    uint16_t* row = fb + py * DISP_W;
    for (int px = xStart; px <= xEnd; px++) {
      float dx = px - cx;
      float d2 = dx * dx + dy2;
      if (d2 <= rIn2 || d2 >= rOut2) continue;
      float distFromRim = fabsf(sqrtf(d2) - r);
      int a = (int)lroundf((strokeHalf - distFromRim) * invStroke);
      if (a > 0) row[px] = (a >= 15) ? color : blendText(color, row[px], a);
    }
  }
}

// Shared subpixel anti-aliased annular arc with rounded endcaps in one pass.
// Angles follow standard screen degrees (0=right, 90=down, clockwise).
static void mapStrokeArcAA(uint16_t* fb, float cx, float cy, float midR, float strokeW,
                           float startDeg, float spanDeg, uint16_t color) {
  if (!fb || midR <= 0.0f || strokeW <= 0.0f || spanDeg <= 0.0f) return;
  if (spanDeg > 360.0f) spanDeg = 360.0f;

  float halfW = strokeW * 0.5f;
  float coreHalf = fmaxf(0.0f, halfW - 0.5f);
  float fringeHalf = halfW + 0.5f;
  float innerR = fmaxf(0.0f, midR - fringeHalf);
  float outerR = midR + fringeHalf;
  float innerR2 = innerR * innerR;
  float outerR2 = outerR * outerR;
  float invFringe = 15.0f / (fringeHalf - coreHalf);

  float sNorm = fmodf(startDeg, 360.0f);
  if (sNorm < 0.0f) sNorm += 360.0f;
  float sRad = sNorm * (PI / 180.0f);
  float eRad = (sNorm + spanDeg) * (PI / 180.0f);
  float sCapX = cx + midR * cosf(sRad), sCapY = cy + midR * sinf(sRad);
  float eCapX = cx + midR * cosf(eRad), eCapY = cy + midR * sinf(eRad);
  float capDeadMid = spanDeg + 0.5f * (360.0f - spanDeg);
  bool closedCircle = (spanDeg >= 359.9f);

  int yStart = max(0, (int)floorf(cy - outerR));
  int yEnd   = min(DISP_H - 1, (int)ceilf(cy + outerR));

  auto plotRange = [&](int py, float dy, float dy2, int pxStart, int pxEnd) {
    uint16_t* row = fb + py * DISP_W;
    for (int px = pxStart; px <= pxEnd; px++) {
      float dx = px - cx;
      float d = sqrtf(dx * dx + dy2);
      float dist;
      if (closedCircle) {
        dist = fabsf(d - midR);
      } else {
        float ang = atan2f(dy, dx) * (180.0f / PI);
        if (ang < 0.0f) ang += 360.0f;
        float rel = ang - sNorm;
        if (rel < 0.0f) rel += 360.0f;
        if (rel <= spanDeg) {
          dist = fabsf(d - midR);
        } else {
          float ux = (rel > capDeadMid) ? (px - sCapX) : (px - eCapX);
          float uy = (rel > capDeadMid) ? (py - sCapY) : (py - eCapY);
          dist = sqrtf(ux * ux + uy * uy);
        }
      }
      if (dist >= fringeHalf) continue;
      if (dist <= coreHalf) {
        row[px] = color;
      } else {
        int a = (int)lroundf((fringeHalf - dist) * invFringe);
        if (a > 0) row[px] = (a >= 15) ? color : blendText(color, row[px], a);
      }
    }
  };

  for (int py = yStart; py <= yEnd; py++) {
    float dy = py - cy;
    float dy2 = dy * dy;
    int xMax = (int)ceilf(sqrtf(fmaxf(0.0f, outerR2 - dy2)));
    int xHole = (fabsf(dy) < innerR) ? (int)floorf(sqrtf(fmaxf(0.0f, innerR2 - dy2))) : 0;
    if (xHole > 1) {
      int lx0 = max(0, (int)floorf(cx) - xMax), lx1 = min(DISP_W - 1, (int)ceilf(cx) - xHole);
      int rx0 = max(0, (int)floorf(cx) + xHole), rx1 = min(DISP_W - 1, (int)ceilf(cx) + xMax);
      if (lx0 <= lx1) plotRange(py, dy, dy2, lx0, lx1);
      if (rx0 <= rx1) plotRange(py, dy, dy2, rx0, rx1);
    } else {
      int px0 = max(0, (int)floorf(cx) - xMax), px1 = min(DISP_W - 1, (int)ceilf(cx) + xMax);
      if (px0 <= px1) plotRange(py, dy, dy2, px0, px1);
    }
  }
}

// Shared subpixel anti-aliased line/capsule renderer with Liang-Barsky clipping.
// Renders rounded endcaps & smooth joins across all widths (1..N) using direct PSRAM blending.
static void mapRenderLineAA(float x0, float y0, float x1, float y1, uint16_t color, int width,
                            int clipX1, int clipY1, int clipX2, int clipY2, uint16_t* fb) {
  if (!fb) return;
  float halfW = (width <= 1) ? 0.5f : (width * 0.5f);
  float innerR = (width <= 1) ? 0.0f : (halfW - 0.5f);
  float outerR = (width <= 1) ? 0.95f : (halfW + 0.5f);
  float innerR2 = innerR * innerR;
  float outerR2 = outerR * outerR;
  float invFringe = 15.0f / (outerR - innerR);

  float pad = outerR + 0.5f;
  float bx1 = clipX1 - pad, by1 = clipY1 - pad;
  float bx2 = clipX2 + pad, by2 = clipY2 + pad;
  float dx = x1 - x0, dy = y1 - y0;
  float t0 = 0.0f, t1 = 1.0f;
  auto clipEdge = [&](float p, float q) -> bool {
    if (fabsf(p) < 1e-6f) return q >= 0.0f;
    float r = q / p;
    if (p < 0.0f) { if (r > t1) return false; if (r > t0) t0 = r; }
    else          { if (r < t0) return false; if (r < t1) t1 = r; }
    return true;
  };
  if (!clipEdge(-dx, x0 - bx1) || !clipEdge(dx, bx2 - x0) ||
      !clipEdge(-dy, y0 - by1) || !clipEdge(dy, by2 - y0)) return;
  if (t1 < 1.0f) { x1 = x0 + t1 * dx; y1 = y0 + t1 * dy; }
  if (t0 > 0.0f) { x0 = x0 + t0 * dx; y0 = y0 + t0 * dy; }

  dx = x1 - x0;
  dy = y1 - y0;
  float len2 = dx * dx + dy * dy;
  if (len2 < 1e-4f) {
    mapFillCircleAA(fb, x0, y0, halfW, color, clipX1, clipY1, clipX2, clipY2);
    return;
  }

  float invLen2 = 1.0f / len2;
  float segLen = sqrtf(len2);

  if (fabsf(dx) >= fabsf(dy)) {
    float slope = dy / dx;
    float spanH = (outerR + 0.5f) * (segLen / fabsf(dx));
    float minXf = fminf(x0, x1), maxXf = fmaxf(x0, x1);
    float yAtMinX = (x0 <= x1) ? y0 : y1;
    float yAtMaxX = (x0 <= x1) ? y1 : y0;
    int pxStart = max(clipX1, (int)floorf(minXf - outerR));
    int pxEnd   = min(clipX2, (int)ceilf(maxXf + outerR));
    for (int px = pxStart; px <= pxEnd; px++) {
      float yc = (px <= minXf) ? yAtMinX : ((px >= maxXf) ? yAtMaxX : (y0 + (px - x0) * slope));
      int pyStart = max(clipY1, (int)floorf(yc - spanH));
      int pyEnd   = min(clipY2, (int)ceilf(yc + spanH));
      float vx = px - x0;
      float vxDx = vx * dx;
      uint16_t* p = fb + pyStart * DISP_W + px;
      for (int py = pyStart; py <= pyEnd; py++) {
        float vy = py - y0;
        float u = (vxDx + vy * dy) * invLen2;
        if (u < 0.0f) u = 0.0f;
        else if (u > 1.0f) u = 1.0f;
        float rx = vx - u * dx;
        float ry = vy - u * dy;
        float d2 = rx * rx + ry * ry;
        if (d2 < outerR2) {
          if (d2 <= innerR2) {
            *p = color;
          } else {
            int a = (int)lroundf((outerR - sqrtf(d2)) * invFringe);
            if (a > 0) *p = (a >= 15) ? color : blendText(color, *p, a);
          }
        }
        p += DISP_W;
      }
    }
  } else {
    float slope = dx / dy;
    float spanW = (outerR + 0.5f) * (segLen / fabsf(dy));
    float minYf = fminf(y0, y1), maxYf = fmaxf(y0, y1);
    float xAtMinY = (y0 <= y1) ? x0 : x1;
    float xAtMaxY = (y0 <= y1) ? x1 : x0;
    int pyStart = max(clipY1, (int)floorf(minYf - outerR));
    int pyEnd   = min(clipY2, (int)ceilf(maxYf + outerR));
    for (int py = pyStart; py <= pyEnd; py++) {
      float xc = (py <= minYf) ? xAtMinY : ((py >= maxYf) ? xAtMaxY : (x0 + (py - y0) * slope));
      int pxStart = max(clipX1, (int)floorf(xc - spanW));
      int pxEnd   = min(clipX2, (int)ceilf(xc + spanW));
      float vy = py - y0;
      float vyDy = vy * dy;
      uint16_t* row = fb + py * DISP_W;
      for (int px = pxStart; px <= pxEnd; px++) {
        float vx = px - x0;
        float u = (vx * dx + vyDy) * invLen2;
        if (u < 0.0f) u = 0.0f;
        else if (u > 1.0f) u = 1.0f;
        float rx = vx - u * dx;
        float ry = vy - u * dy;
        float d2 = rx * rx + ry * ry;
        if (d2 < outerR2) {
          if (d2 <= innerR2) {
            row[px] = color;
          } else {
            int a = (int)lroundf((outerR - sqrtf(d2)) * invFringe);
            if (a > 0) row[px] = (a >= 15) ? color : blendText(color, row[px], a);
          }
        }
      }
    }
  }
}

// Shared 4x4 subpixel MSAA polygon rasterizer (16 coverage levels via blendText).
static void mapFillPolygonAA(const float* polyX, const float* polyY, int n, uint16_t color,
                             int clipX1, int clipY1, int clipX2, int clipY2, uint16_t* fb, bool preview = false) {
  if (n < 3 || !fb) return;
  float minXf = polyX[0], maxXf = polyX[0];
  float minYf = polyY[0], maxYf = polyY[0];
  for (int i = 1; i < n; i++) {
    if (polyX[i] < minXf) minXf = polyX[i];
    if (polyX[i] > maxXf) maxXf = polyX[i];
    if (polyY[i] < minYf) minYf = polyY[i];
    if (polyY[i] > maxYf) maxYf = polyY[i];
  }
  int xStart = max(max(0, clipX1), (int)floorf(minXf));
  int xEnd   = min(min(DISP_W - 1, clipX2), (int)ceilf(maxXf));
  int yStart = max(max(0, clipY1), (int)floorf(minYf));
  int yEnd   = min(min(DISP_H - 1, clipY2), (int)ceilf(maxYf));
  if (xStart > xEnd || yStart > yEnd) return;

  const int MAX_INTERSECTIONS = 32;
  float xInt[MAX_INTERSECTIONS];
  uint8_t cov[DISP_W];
  int spanBytes = xEnd - xStart + 1;
  int qClipMin = xStart * 4;
  int qClipMax = xEnd * 4 + 3;

  for (int py = yStart; py <= yEnd; py++) {
    memset(cov + xStart, 0, spanBytes);
    bool anyCov = false;
    for (int sub = 0; sub < (preview ? 1 : 4); sub++) {
      float sy = py + (preview ? 0.5f : 0.125f + sub * 0.25f);
      int intCount = 0;
      for (int i = 0; i < n; i++) {
        int j = (i + 1 == n) ? 0 : (i + 1);
        float y0 = polyY[i], x0 = polyX[i];
        float y1 = polyY[j], x1 = polyX[j];
        if ((y0 <= sy && sy < y1) || (y1 <= sy && sy < y0)) {
          if (intCount < MAX_INTERSECTIONS) {
            xInt[intCount++] = x0 + (sy - y0) * (x1 - x0) / (y1 - y0);
          }
        }
      }
      for (int a = 1; a < intCount; a++) {
        float tmp = xInt[a];
        int b = a - 1;
        while (b >= 0 && xInt[b] > tmp) { xInt[b + 1] = xInt[b]; b--; }
        xInt[b + 1] = tmp;
      }
      for (int k = 0; k + 1 < intCount; k += 2) {
        if (preview) {
          int first = max(xStart, (int)ceilf(xInt[k] - 0.5f));
          int last = min(xEnd, (int)floorf(xInt[k+1] - 0.5f));
          for (int px = first; px <= last; ++px) fb[py * DISP_W + px] = color;
          continue;
        }
        int qA = max(qClipMin, (int)ceilf(4.0f * xInt[k] - 0.5f - 1e-4f));
        int qB = min(qClipMax, (int)floorf(4.0f * xInt[k + 1] - 0.5f + 1e-4f));
        if (qA <= qB) {
          anyCov = true;
          int pA = qA >> 2;
          int pB = qB >> 2;
          if (pA == pB) {
            cov[pA] += (uint8_t)(qB - qA + 1);
          } else {
            cov[pA] += (uint8_t)(4 - (qA & 3));
            for (int px = pA + 1; px < pB; px++) cov[px] += 4;
            cov[pB] += (uint8_t)((qB & 3) + 1);
          }
        }
      }
    }
    if (anyCov) {
      uint16_t* row = fb + py * DISP_W;
      for (int px = xStart; px <= xEnd; px++) {
        uint8_t c = cov[px];
        if (c == 0) continue;
        row[px] = (c >= 15) ? color : blendText(color, row[px], c);
      }
    }
  }
}

bool isScrollingActive();

class CycleDisplay : public GFXcanvas16 {
 Adafruit_ST7789 panel;
 uint32_t shown[300]={0}; // Tile fingerprints: 2.4 KB, not a second 154 KB framebuffer.
 bool first=true;
 bool logoOverlay=false;
 bool logoLight=false;
 int logoX=0,logoY=0;
 int logoW=BOOT_LOGO_WIDTH,logoH=BOOT_LOGO_HEIGHT;
 uint8_t *compact=nullptr;
 // Ten neutral shades preserve card contrast and antialiased text even without PSRAM.
 static uint16_t palette(int i){
   static const uint16_t colors[16]={0x0000,0x18C3,0x3186,0x528A,0x738E,0x9492,0xB5B6,0xD6BA,0xEF7D,0xFFFF,0xF800,0x3DF7,0x2564,0xFA60,0x7FE0,0x0940};
   return colors[i];
 }
 static uint8_t pack(uint16_t c){
   int best=0,dist=100000;
   for(int i=0;i<16;i++){
     uint16_t v=palette(i);int r=int(c>>11)-int(v>>11),g=int((c>>5)&63)-int((v>>5)&63),b=int(c&31)-int(v&31);
     int d=2*r*r+g*g+2*b*b;if(d<dist){dist=d;best=i;}
   }return best;
 }
 void putCompact(int i,uint8_t c){uint8_t &v=compact[i/2];if(i&1)v=(v&0xF0)|c;else v=(v&15)|(c<<4);}
 // Sample the embedded RGB565 brand logo at 1:1 when matching pre-rendered dimensions, or bilinear-filtered otherwise.
 uint16_t brandLogoPixel(int x,int y)const{
   if(logoW==HOME_LOGO_WIDTH && logoH==HOME_LOGO_HEIGHT){
     const uint16_t* hData=logoLight?HOME_LOGO_137_LIGHT_DATA:HOME_LOGO_137_DARK_DATA;
     return pgm_read_word(&hData[y*HOME_LOGO_WIDTH+x]);
   }
   const uint16_t* data=logoLight?HOME_LOGO_LIGHT_DATA:BOOT_LOGO_DATA;
   if(logoW==BOOT_LOGO_WIDTH && logoH==BOOT_LOGO_HEIGHT){
     return pgm_read_word(&data[y*BOOT_LOGO_WIDTH+x]);
   }
   int32_t sx256=(int32_t)x*(BOOT_LOGO_WIDTH-1)*256/max(1,logoW-1);
   int32_t sy256=(int32_t)y*(BOOT_LOGO_HEIGHT-1)*256/max(1,logoH-1);
   int x0=sx256>>8, y0=sy256>>8;
   int x1=min(x0+1,BOOT_LOGO_WIDTH-1), y1=min(y0+1,BOOT_LOGO_HEIGHT-1);
   int fx=sx256&255, fy=sy256&255;
   int w00=(256-fx)*(256-fy), w10=fx*(256-fy), w01=(256-fx)*fy, w11=fx*fy;
   uint16_t p00=pgm_read_word(&data[y0*BOOT_LOGO_WIDTH+x0]);
   uint16_t p10=pgm_read_word(&data[y0*BOOT_LOGO_WIDTH+x1]);
   uint16_t p01=pgm_read_word(&data[y1*BOOT_LOGO_WIDTH+x0]);
   uint16_t p11=pgm_read_word(&data[y1*BOOT_LOGO_WIDTH+x1]);
   uint32_t r=((p00>>11)*w00+(p10>>11)*w10+(p01>>11)*w01+(p11>>11)*w11+32768)>>16;
   uint32_t g=(((p00>>5)&63)*w00+((p10>>5)&63)*w10+((p01>>5)&63)*w01+((p11>>5)&63)*w11+32768)>>16;
   uint32_t b=((p00&31)*w00+(p10&31)*w10+(p01&31)*w01+(p11&31)*w11+32768)>>16;
   return (uint16_t)((min<uint32_t>(r,31)<<11)|(min<uint32_t>(g,63)<<5)|min<uint32_t>(b,31));
 }
 uint16_t pixelAt(int i)const{
   // Read the embedded RGB565 artwork directly, never through the 16-colour palette.
   if(logoOverlay){
     int x=i%DISP_W-logoX;
     int y=i/DISP_W-logoY;
     if(x>=0 && x<logoW && y>=0 && y<logoH){
       return brandLogoPixel(x,y);
     }
   }
   return buffer?buffer[i]:palette((compact[i/2]>>((i&1)?0:4))&15);
 }

public:
 CycleDisplay(): GFXcanvas16(DISP_W,DISP_H,false),panel(&lcdSPI,42,41,39) {}
 ~CycleDisplay(){heap_caps_free(buffer);free(compact);}
 void init(int w,int h){
   // Allocate after PSRAM initialization, never in a global constructor.
   // Keep scarce internal SRAM available to Wi-Fi/BLE and DMA.
   buffer=(uint16_t*)heap_caps_calloc(w*h,sizeof(uint16_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
   if(!buffer){
     // Some build targets do not enable the board's external RAM. Use an indexed colour buffer
     // rather than taking another 154 KB from the radio's internal heap.
     compact=(uint8_t*)calloc((w*h+1)/2,1);
     Serial.println("Display: PSRAM unavailable; using indexed low-memory mode (38400 bytes)");
     if(!compact){Serial.println("Display allocation failed");while(true)delay(1000);}
   }
   panel.init(w,h);
   panel.setSPISpeed(80000000);
   // Rotate the physical panel only; keep the canvas and tile coordinates unchanged.
   // Portrait orientation with the USB-C connector below the screen.
   panel.setRotation(2);
 }
 void drawPixel(int16_t x,int16_t y,uint16_t color) override {
   if(buffer){GFXcanvas16::drawPixel(x,y,color);return;}
   if(compact && x>=0 && y>=0 && x<DISP_W && y<DISP_H)putCompact(y*DISP_W+x,pack(color));
 }
 void fillScreen(uint16_t color) override {
   logoOverlay=false;
   if(buffer)GFXcanvas16::fillScreen(color);
   else if(compact)memset(compact,pack(color)*17,DISP_W*DISP_H/2);
 }
 void drawFastHLine(int16_t x,int16_t y,int16_t w,uint16_t c) override {
   if(buffer){GFXcanvas16::drawFastHLine(x,y,w,c);return;}
   if(!compact || y<0 || y>=DISP_H)return;
   int a=max(0,int(x)),b=min(DISP_W,int(x)+w);
   uint8_t v=pack(c);for(int col=a;col<b;col++)putCompact(y*DISP_W+col,v);
 }
 void drawFastVLine(int16_t x,int16_t y,int16_t h,uint16_t c) override {
   if(buffer){GFXcanvas16::drawFastVLine(x,y,h,c);return;}
   if(!compact || x<0 || x>=DISP_W)return;
   uint8_t v=pack(c);for(int r=max(0,int(y));r<min(DISP_H,int(y)+h);r++)putCompact(r*DISP_W+x,v);
 }
 void drawLine(int16_t x0,int16_t y0,int16_t x1,int16_t y1,uint16_t c) override {
   if(x0==x1){
     int16_t ya=min(y0,y1), yb=max(y0,y1);
     drawFastVLine(x0,ya,yb-ya+1,c);
     return;
   }
   if(y0==y1){
     int16_t xa=min(x0,x1), xb=max(x0,x1);
     drawFastHLine(xa,y0,xb-xa+1,c);
     return;
   }
   if(buffer){
     mapRenderLineAA((float)x0,(float)y0,(float)x1,(float)y1,c,1,0,0,WIDTH-1,HEIGHT-1,buffer);
     return;
   }
   GFXcanvas16::drawLine(x0,y0,x1,y1,c);
 }
 void fillCircle(int16_t x0,int16_t y0,int16_t r,uint16_t c){
   if(!buffer || r<=0){GFXcanvas16::fillCircle(x0,y0,r,c);return;}
   mapFillCircleAA(buffer,(float)x0,(float)y0,(float)r+0.25f,c,0,0,WIDTH-1,HEIGHT-1);
 }
 void drawCircle(int16_t x0,int16_t y0,int16_t r,uint16_t c){
   if(!buffer || r<=0){GFXcanvas16::drawCircle(x0,y0,r,c);return;}
   mapStrokeCircleAA(buffer,(float)x0,(float)y0,(float)r,c,0,0,WIDTH-1,HEIGHT-1);
 }
 void fillTriangle(int16_t x0,int16_t y0,int16_t x1,int16_t y1,int16_t x2,int16_t y2,uint16_t c){
   if(!buffer){GFXcanvas16::fillTriangle(x0,y0,x1,y1,x2,y2,c);return;}
   float px[3]={(float)x0,(float)x1,(float)x2};
   float py[3]={(float)y0,(float)y1,(float)y2};
   mapFillPolygonAA(px,py,3,c,0,0,WIDTH-1,HEIGHT-1,buffer);
 }
 void drawTriangle(int16_t x0,int16_t y0,int16_t x1,int16_t y1,int16_t x2,int16_t y2,uint16_t c){
   drawLine(x0,y0,x1,y1,c);drawLine(x1,y1,x2,y2,c);drawLine(x2,y2,x0,y0,c);
 }
 void fillRoundRect(int16_t x,int16_t y,int16_t w,int16_t h,int16_t r,uint16_t c){
   if(w<=0 || h<=0)return;
   if(!buffer || r<=0){GFXcanvas16::fillRoundRect(x,y,w,h,r,c);return;}
   int16_t ri=min<int16_t>(r,min(w,h)/2);
   if(ri<=0){fillRect(x,y,w,h,c);return;}
   // Center flat slab & side flat strips via fast GFXcanvas16 writeFillRect
   int16_t midW=w-2*ri, midH=h-2*ri;
   if(midW>0) GFXcanvas16::writeFillRect(x+ri,y,midW,h,c);
   if(midH>0){
     GFXcanvas16::writeFillRect(x,y+ri,ri,midH,c);
     GFXcanvas16::writeFillRect(x+w-ri,y+ri,ri,midH,c);
   }
   float cx=x+(w-1)*0.5f, cy=y+(h-1)*0.5f;
   float rf=fminf((float)r,fminf(w,h)*0.5f);
   float bxInner=w*0.5f-rf, byInner=h*0.5f-rf;
   float innerR=fmaxf(0.0f,rf-0.5f), outerR=rf+0.5f;
   float innerR2=innerR*innerR, outerR2=outerR*outerR;
   auto rasterCorner=[&](int bx0,int by0,int bx1,int by1){
     int px0=max(0,bx0), px1=min(WIDTH-1,bx1);
     int py0=max(0,by0), py1=min(HEIGHT-1,by1);
     if(px0>px1 || py0>py1)return;
     for(int py=py0;py<=py1;py++){
       float qy=fabsf(py-cy)-byInner;
       uint16_t* row=buffer+py*WIDTH;
       for(int px=px0;px<=px1;px++){
         float qx=fabsf(px-cx)-bxInner;
         if(qx>0.0f && qy>0.0f){
           float d2=qx*qx+qy*qy;
           if(d2<=innerR2) row[px]=c;
           else if(d2<outerR2){
             int a=(int)lroundf((0.5f-(sqrtf(d2)-rf))*15.0f);
             if(a>0) row[px]=(a>=15)?c:blendText(c,row[px],a);
           }
         } else {
           float sd=fmaxf(qx,qy)-rf;
           if(sd<=-0.5f) row[px]=c;
           else if(sd<0.5f){
             int a=(int)lroundf((0.5f-sd)*15.0f);
             if(a>0) row[px]=(a>=15)?c:blendText(c,row[px],a);
           }
         }
       }
     }
   };
   rasterCorner(x,      y,      x+ri-1,   y+ri-1);
   rasterCorner(x+w-ri, y,      x+w-1,    y+ri-1);
   rasterCorner(x,      y+h-ri, x+ri-1,   y+h-1);
   rasterCorner(x+w-ri, y+h-ri, x+w-1,    y+h-1);
 }
 void drawRoundRect(int16_t x,int16_t y,int16_t w,int16_t h,int16_t r,uint16_t c){
   if(w<=0 || h<=0)return;
   if(!buffer || r<=0){GFXcanvas16::drawRoundRect(x,y,w,h,r,c);return;}
   int16_t ri=min<int16_t>(r,min(w,h)/2);
   if(ri<=0){drawRect(x,y,w,h,c);return;}
   int16_t midW=w-2*ri, midH=h-2*ri;
   if(midW>0){
     drawFastHLine(x+ri,y,midW,c);
     drawFastHLine(x+ri,y+h-1,midW,c);
   }
   if(midH>0){
     drawFastVLine(x,y+ri,midH,c);
     drawFastVLine(x+w-1,y+ri,midH,c);
   }
   float cx=x+(w-1)*0.5f, cy=y+(h-1)*0.5f;
   float rf=fminf((float)r,fminf(w,h)*0.5f);
   float bxInner=w*0.5f-rf, byInner=h*0.5f-rf;
   const float strokeHalf=0.95f;
   const float invStroke=15.0f/strokeHalf;
   auto strokeCorner=[&](int bx0,int by0,int bx1,int by1){
     int px0=max(0,bx0), px1=min(WIDTH-1,bx1);
     int py0=max(0,by0), py1=min(HEIGHT-1,by1);
     if(px0>px1 || py0>py1)return;
     for(int py=py0;py<=py1;py++){
       float qy=fabsf(py-cy)-byInner;
       uint16_t* row=buffer+py*WIDTH;
       for(int px=px0;px<=px1;px++){
         float qx=fabsf(px-cx)-bxInner;
         float sd=(qx>0.0f && qy>0.0f)?(sqrtf(qx*qx+qy*qy)-rf):(fmaxf(qx,qy)-rf);
         float distFromStroke=fabsf(sd+0.5f);
         if(distFromStroke<strokeHalf){
           int a=(int)lroundf((strokeHalf-distFromStroke)*invStroke);
           if(a>0) row[px]=(a>=15)?c:blendText(c,row[px],a);
         }
       }
     }
   };
   strokeCorner(x,      y,      x+ri-1,   y+ri-1);
   strokeCorner(x+w-ri, y,      x+w-1,    y+ri-1);
   strokeCorner(x,      y+h-ri, x+ri-1,   y+h-1);
   strokeCorner(x+w-ri, y+h-ri, x+w-1,    y+h-1);
 }
 uint16_t backgroundPixel(int x,int y)const{return (x>=0&&x<DISP_W&&y>=0&&y<DISP_H)?pixelAt(y*DISP_W+x):0;}
 void drawBrandLogo(int x,int y,bool light=false,int targetW=0,int targetH=0){
   logoLight=light;
   logoX=x;logoY=y;logoOverlay=true;
   logoW=(targetW>0)?targetW:BOOT_LOGO_WIDTH;
   logoH=(targetH>0)?targetH:BOOT_LOGO_HEIGHT;
   if(buffer){
     for(int r=0;r<logoH;r++){
       int py=y+r;
       if(py<0 || py>=DISP_H)continue;
       for(int c=0;c<logoW;c++){
         int px=x+c;
         if(px<0 || px>=DISP_W)continue;
         buffer[py*DISP_W+px]=brandLogoPixel(c,r);
       }
     }
   }
 }
 void showBrandLogo(){
   fillScreen(0x0000);
   drawBrandLogo((DISP_W-BOOT_LOGO_WIDTH)/2,(DISP_H-BOOT_LOGO_HEIGHT)/2);
   refresh();
   logoOverlay=false;
   first=true; // The next normal frame must replace the logo, including black tiles.
 }
 void invertDisplay(bool v){panel.invertDisplay(v);}
 void refresh(){
    if(!buffer && !compact)return;
    if(buffer && isScrollingActive()){
      panel.drawRGBBitmap(0, 0, buffer, DISP_W, DISP_H);
      first = true;
      return;
    }
    // Compare tiles with 32-bit unrolled word reads, merge adjacent changed tiles into one 16-row transfer.
    static uint16_t strip[DISP_W*16];
    for(int y=0;y<DISP_H;y+=16){
      bool dirty[DISP_W/16];
      for(int x=0;x<DISP_W;x+=16){
        uint32_t hash=2166136261UL;
        if(buffer){
          for(int r=0;r<16;r++){
            const uint32_t* p32=(const uint32_t*)(buffer + (y+r)*DISP_W + x);
            hash ^= p32[0]; hash *= 16777619UL;
            hash ^= p32[1]; hash *= 16777619UL;
            hash ^= p32[2]; hash *= 16777619UL;
            hash ^= p32[3]; hash *= 16777619UL;
            hash ^= p32[4]; hash *= 16777619UL;
            hash ^= p32[5]; hash *= 16777619UL;
            hash ^= p32[6]; hash *= 16777619UL;
            hash ^= p32[7]; hash *= 16777619UL;
          }
        } else {
          for(int r=0;r<16;r++)for(int c=0;c<16;c++)
            hash=(hash^pixelAt((y+r)*DISP_W+x+c))*16777619UL;
        }
        int index=(y/16)*(DISP_W/16)+x/16;
        dirty[x/16]=first || shown[index]!=hash;
        shown[index]=hash;
      }
      for(int t=0;t<DISP_W/16;){
        if(!dirty[t]){++t;continue;}
        int begin=t;while(t<DISP_W/16 && dirty[t])++t;
        int x=begin*16,w=(t-begin)*16;
        if(buffer){
          for(int r=0;r<16;r++){
            memcpy(&strip[r*w], buffer + (y+r)*DISP_W + x, w * sizeof(uint16_t));
          }
        } else {
          for(int r=0;r<16;r++)for(int c=0;c<w;c++)strip[r*w+c]=pixelAt((y+r)*DISP_W+x+c);
        }
        panel.drawRGBBitmap(x,y,strip,w,16);
      }
    }
    first=false;
  }
} display;

#include "icons.h"
#include "map_tile_cache.h"
#include <SparkFun_BMP581_Arduino_Library.h>
MapTileCache g_mapCache;
Adafruit_MCP23X17 buttons;
Adafruit_BMP3XX bmp;
BMP581 bmp581;
bool isBaroAvailable = false;
bool isBmp581 = false;
bool buttonsOk=false, bmpOk=false, externalBusReady=false;
static bool externalPresent(uint8_t address){
 if(!externalBusReady)return false;
 Wire.beginTransmission(address);
 uint8_t error=Wire.endTransmission();
 if(error && error!=2){
   Serial.printf("External I2C: address 0x%02X, error %u; restarting bus\n",address,error);
   Wire.end();
   externalBusReady=Wire.begin(COMPASS_SDA,COMPASS_SCL,100000);
   Wire.setTimeOut(30);
 }
 return error==0;
}
static bool beginBarometer(){
  bool ok = false;

  // 1. Scan for 7Semi BMP581 at 0x46 (SDO->GND) or 0x47 (SDO->3V3/float)
  if (externalPresent(BMP581_I2C_ADDRESS_SECONDARY)) { // 0x46
    if (bmp581.beginI2C(BMP581_I2C_ADDRESS_SECONDARY, Wire) == BMP5_OK) {
      isBmp581 = true;
      ok = true;
    }
  } else if (externalPresent(BMP581_I2C_ADDRESS_DEFAULT)) { // 0x47
    if (bmp581.beginI2C(BMP581_I2C_ADDRESS_DEFAULT, Wire) == BMP5_OK) {
      isBmp581 = true;
      ok = true;
    }
  }

  if (ok && isBmp581) {
    // 7Semi BMP581 Precision Cycling Configuration:
    // 1. Set Oversampling to 8x pressure, 2x temperature (Balances high accuracy with fast response)
    bmp5_osr_odr_press_config osrConfig = {
      .osr_t = BMP5_OVERSAMPLING_2X,
      .osr_p = BMP5_OVERSAMPLING_8X,
      0, 0
    };
    bmp581.setOSRMultipliers(&osrConfig);

    // 2. Set Output Data Rate (ODR) to 50Hz
    bmp581.setODRFrequency(BMP5_ODR_50_HZ);

    // 3. Set IIR Filter Coefficient to 3 (Dampens slight air pressure vibrations)
    bmp5_iir_config iirConfig = {
      .set_iir_t = BMP5_IIR_FILTER_COEFF_3,
      .set_iir_p = BMP5_IIR_FILTER_COEFF_3,
      .shdw_set_iir_t = BMP5_ENABLE,
      .shdw_set_iir_p = BMP5_ENABLE,
      .iir_flush_forced_en = BMP5_DISABLE
    };
    bmp581.setFilterConfig(&iirConfig);

    Serial.println("7Semi BMP581 Barometer initialized successfully (8x OSR, IIR 3, 50Hz)!");
    isBaroAvailable = true;
    bmpOk = true;
    return true;
  }

  // 2. Fallback to BMP3XX (0x77 / 0x76) if present
  if(externalPresent(0x77)) ok = bmp.begin_I2C(0x77, &Wire);
  else if(externalPresent(0x76)) ok = bmp.begin_I2C(0x76, &Wire);
  if(ok){
    bmp.setTemperatureOversampling(BMP3_NO_OVERSAMPLING);
    bmp.setPressureOversampling(BMP3_OVERSAMPLING_4X);
    bmp.setIIRFilterCoeff(BMP3_IIR_FILTER_COEFF_3);
    bmp.setOutputDataRate(BMP3_ODR_50_HZ);
    Serial.println("BMP3XX Barometer initialized successfully!");
    isBmp581 = false;
    isBaroAvailable = true;
    bmpOk = true;
    return true;
  }

  isBmp581 = false;
  isBaroAvailable = false;
  bmpOk = false;
  return false;
}

extern RideData ride;
extern Config cfg;
extern Qmi8658 imu;
static inline float applyDynamicPressureCompensation(float measuredPa) {
  if (cfg.altDynK == 0.0f || !isfinite(cfg.altDynK)) return measuredPa;
  float spdKmh = isfinite(ride.speedKmh) ? max(0.0f, ride.speedKmh) : 0.0f;
  float vMs = spdKmh * (1.0f / 3.6f);
  float corrected = measuredPa + cfg.altDynK * vMs * vMs;
  if (!isfinite(corrected) || corrected < 30000.0f || corrected > 125000.0f) return measuredPa;
  return corrected;
}

float getSystemAltitude() {
  return ride.altM;
}

bool calibrateAltitudeTo(float targetAltM) {
      if (!isBaroAvailable || millis() - pressureSampleMs > 3500 ||
          !(lastPressurePa >= 30000 && lastPressurePa <= 125000) ||
          !(targetAltM >= -500 && targetAltM <= 9000)) return false;
      int64_t ep = 0;
      bool epOk = isWallClockValid(ep);
      speedtracer::BaselineChangeInfo info;
      float effP = applyDynamicPressureCompensation(lastPressurePa);
      if (!s_altRef.updateManualFromAltitude(targetAltM, effP, ep, epOk, millis(), &info)) {
        return false;
      }
      float pSea = s_altRef.seaLevelPa();
      Preferences p;
      if (!p.begin("cyclo", false)) return false;
      bool saved = p.putFloat("seaLevelPa", pSea) == sizeof(float) &&
                   p.putBool("altCal", true) && p.putBool("userAltCal", true) &&
                   p.putUChar("seaSrc", static_cast<uint8_t>(speedtracer::BaselineSource::MANUAL)) == sizeof(uint8_t) &&
                   p.putLong64("seaEpoch", epOk ? ep : 0LL) == sizeof(int64_t);
      p.end();
      if (!saved) return false;
      s_lastSavedSeaPa = pSea;
      s_lastSavedSeaMs = millis();
      syncLegacyAltitudeGlobals();
      logBaselineChange(info);
      lastBaroAltM = targetAltM;
      hasLastBaroAlt = true;
      ride.altM = targetAltM;
      uiRevision++;
      return true;
}

float calculateGradePercentage() {
  if (imu.isReady()) {
    return imu.gradePercent;
  }
  if (!isBaroAvailable) {
    return 0.0f; // Return flat grade state on UI layout until hardware is active
  }
  return ride.gradePercent;
}
uint32_t sensorMs=0, gpsByteMs=0;
bool gpsDataReady=false;

TinyGPSPlus       gps;
GeprcGps geprcGps;
GeprcCompass compass;
Qmi8658           imu;
bool              imuOk = false;
HardwareSerial    gpsSerial(1);

#include <WiFiClientSecure.h>
extern const uint8_t speedTrustRoots[] asm("_binary_x509_crt_bundle_start");
// Arduino 2.x shares a CA index. Initialize it once before launching workers.
static SemaphoreHandle_t s_tlsMutex = nullptr;
static std::atomic<uint8_t> s_activeTlsTag{0}; // 0=none, 1=weather, 2=strava, 3=assistnow, 4=navlink
struct TlsSessionGuard {
  bool m_held = false;
  explicit TlsSessionGuard(uint32_t waitMs = 10000UL, size_t minIntBytes = 30720UL, uint8_t tag = 0) {
    if (!s_tlsMutex) return;
    if (xSemaphoreTake(s_tlsMutex, pdMS_TO_TICKS(waitMs)) != pdTRUE) {
      Serial.printf("[TLS] Deferred tag=%u: another TLS session active\n", (unsigned)tag);
      return;
    }
    size_t maxInt = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (maxInt < minIntBytes) {
      Serial.printf("[TLS] Deferred tag=%u: maxInt=%u < %u\n", (unsigned)tag, (unsigned)maxInt, (unsigned)minIntBytes);
      xSemaphoreGive(s_tlsMutex);
      return;
    }
    s_activeTlsTag = tag;
    m_held = true;
  }
  ~TlsSessionGuard() {
    if (m_held) {
      s_activeTlsTag = 0;
      if (s_tlsMutex) xSemaphoreGive(s_tlsMutex);
    }
  }
  bool locked() const { return m_held; }
};
class VerifiedClient : public WiFiClientSecure {
public:
  VerifiedClient() { _use_ca_bundle = true; }
};
static char portalKey[13];
static volatile uint32_t portalUntil = 0;
static volatile bool softApRequested = false;
static bool portalActive() { return portalUntil && int32_t(portalUntil - millis()) > 0; }
static bool softApActive() { return softApRequested && portalActive(); }
static void openPortal() { portalUntil = millis() + 180000UL; }
class PortalServer : public WebServer {
public:
  using WebServer::WebServer;
  void on(const Uri& uri, HTTPMethod method, THandlerFunction handler) {
    WebServer::on(uri, method, [this, handler]() {
      if (!portalActive()) { send(403, "text/plain", "Open Settings > Portal"); return; }
      if (!authenticate("bike", portalKey)) { requestAuthentication(DIGEST_AUTH, "SpeedTracer"); return; }
      openPortal();
      handler();
    });
  }
};
PortalServer server(80);
Preferences       prefs;
// Save only actual changes, not every rendered frame.
static void setDarkTheme(bool value){
  if(darkTheme==value)return;
  darkTheme=value;
  Preferences themePrefs;
  if(themePrefs.begin("cyclo",false)){
    if(themePrefs.putBool("darkTheme",value)!=1)Serial.println("Theme save failed");
    themePrefs.end();
  }else Serial.println("Theme storage unavailable");
}

static void setAppsLayoutMode(uint8_t mode){
  if(mode > APPS_LAYOUT_HONEYCOMB) mode = APPS_LAYOUT_GRID;
  if(appsLayoutMode == mode) return;
  appsLayoutMode = mode;
  appsListView = (mode == APPS_LAYOUT_LIST);
  appsScroll = 0;
  Preferences p;
  if(p.begin("cyclo",false)){
    p.putUChar("appsLayout", mode);
    p.putBool("appsList", appsListView);
    p.end();
  }else Serial.println("Apps layout storage unavailable");
}

static void setAppsListView(bool value){
  setAppsLayoutMode(value ? APPS_LAYOUT_LIST : APPS_LAYOUT_GRID);
}


uint8_t activeFontId = FONT_METROPOLIS;
static void setActiveFont(uint8_t id) {
  if (id > FONT_TEKTUR) id = FONT_METROPOLIS;
  if (activeFontId == id) return;
  activeFontId = id;
  Preferences fontPrefs;
  if (fontPrefs.begin("cyclo", false)) {
    fontPrefs.putUChar("fontId", id);
    fontPrefs.end();
  }
  uiRevision++;
}

int brightnessPercent = 100;
static int s_savedBrightnessPercent = 100;
static uint32_t s_brightnessDirtyMs = 0;
static void saveBrightnessIfNeeded(bool force = false) {
  if (brightnessPercent == s_savedBrightnessPercent) return;
  if (!force && (s_brightnessDirtyMs == 0 || (millis() - s_brightnessDirtyMs < 400UL))) return;
  Preferences p;
  if (p.begin("cyclo", false)) {
    p.putInt("bright", brightnessPercent);
    p.end();
    s_savedBrightnessPercent = brightnessPercent;
    s_brightnessDirtyMs = 0;
  }
}
// Built-in socket uses the native one-bit SDMMC host, not SPI.

RideData    ride;
Config      cfg;
SensorFlags sensors;
uint32_t externalSensorMs=0;
NavState    nav;

static VirtualPowerEstimator virtualPower;
static bool virtualPowerActive = false;
static float baroRoadGradePct = 0.0f;
static float lastVpBaroAltM = NAN;
static float vpHorizDistM = 0.0f;

static void applyVirtualPowerConfig() {
  VirtualPowerConfig vpc;
  vpc.total_mass_kg = cfg.riderMassKg + cfg.bikeMassKg;
  vpc.crr = cfg.vpCrr;
  vpc.cda = cfg.vpCda;
  vpc.rho = virtualPower.config.rho;
  vpc.drivetrain_loss = cfg.vpLoss;
  virtualPower.setConfig(vpc);
}

#define MAX_ROUTE 512
RoutePoint* route = nullptr;
int         routeLen = 0;

static void snapActiveRoute() {
  if (routeLen < 2) return;
  for (int i = 0; i < routeLen; i++) {
    double lat = route[i].lat;
    double lon = route[i].lon;
    if (g_mapCache.snapPointToRoad(lat, lon, 25.0f)) {
      route[i].lat = (float)lat;
      route[i].lon = (float)lon;
    }
  }
}

#define MAX_TRACK 8192
TrackPoint* track = nullptr;
int        trackLen = 0;

Btn rmtUp{RMT_UP}, rmtDn{RMT_DN}, rmtLt{RMT_LT}, rmtRt{RMT_RT};

bool    sdOk          = false;
String sdStatus = "Not initialized";
Screen  currentScreen = SCR_DASH;
uint8_t mapZoom       = 2;    // 1–5

static RTC_NOINIT_ATTR uint32_t s_consecWdtMagic;
static RTC_NOINIT_ATTR uint32_t s_consecWdtCount;

// Ride accumulators
static uint64_t hrSum=0, powerSum=0, footCadSum=0, bikeCadSum=0;
static uint32_t hrSamples=0, powerSamples=0, footCadSamples=0, bikeCadSamples=0, statsMs=0;
static int hrMax=0, hrMin=255, footCadMax=0, bikeCadMax=0;
static float bikeTotalCycles=0.0f;
static bool altHadValid=false;
static bool enduranceMode = false, rideDimmed = false;
static uint32_t lastTrackMs = 0;
static uint32_t maxLoopGapMs = 0, slowLoopCount = 0;
static uint32_t rideStartMs  = 0;
static bool     rideStarted  = false;
static float    lastLat      = 0, lastLon = 0, lastAltM = 0;
double          preciseLat   = 0.0, preciseLon = 0.0;
static float    distAccum    = 0;
float           distAnchorLat = 0.0f, distAnchorLon = 0.0f;
static float    lastTrackLat = 0.0f, lastTrackLon = 0.0f;
static uint32_t lastTrackCommitMs = 0, lastGoodGpsMs = 0;
static float    pendingSettleLat = 0.0f, pendingSettleLon = 0.0f;
static uint8_t  gpsSettleCount = 0;
static bool     trackDropoutPending = false;
static bool     candTrackValid = false, candTrackBreakSeg = false;
static float    candTrackLat = 0.0f, candTrackLon = 0.0f, candTrackAlt = 0.0f;
static uint32_t candTrackSec = 0, candTrackMs = 0;
static time_t candTrackEpoch = 0;
static bool     s_gpsQualityOk = false, s_gpsSettledNow = false;
static uint8_t  baroFailStreak = 0;
bool            autoPauseEnabled = true;
bool            autoPaused = false;
uint32_t        autoPauseStartMs = 0;
uint32_t        nearZeroSpeedStartMs = 0;
uint32_t        autoResumeMovementStartMs = 0;
uint32_t        autoPauseOverrideGraceMs = 0;
float           autoPauseAnchorLat = 0.0f, autoPauseAnchorLon = 0.0f;
int             controlSliderOffset = 0;
bool            controlSliderDragging = false;
int             controlSliderStartX = 0;

// ─── Forward declarations ────────────────────────────────────────────────────
static float haversineKm(float la1, float lo1, float la2, float lo2);
static int   bearingTo(float la1, float lo1, float la2, float lo2);

static void  updateBtn(Btn &b);

static void  drawArcFill(int cx, int cy, int r, int startDeg, int spanDeg, int thicc);
static void  drawProgressBar(int x, int y, int w, int h, float frac);
static void  drawDividerH(int y, int x0 = 0, int x1 = DISP_W - 1);
static void  drawDashScreen();
static void  drawMetricsScreen();
static void  drawMapScreen();
static void  drawActivityControlsScreen();
static void  drawAutoPauseScreen();
static void  drawManualResumePromptScreen();
static void  drawSplash();
static void  handleRoot();
static void  handleStatus();
static void  handleNavSet();
static void  handleUploadRoute();
static void  handleConfig();
static void  handleSensor();
static void  handleExportGPX();
static bool activityRecording();

// ═══════════════════════════════════════════════════════════════════════════════
//  Maths
// ═══════════════════════════════════════════════════════════════════════════════
static float haversineKm(float la1, float lo1, float la2, float lo2) {
  const float R = 6371.0f;
  float dLat = radians(la2 - la1);
  float dLon = radians(lo2 - lo1);
  float a = sinf(dLat/2)*sinf(dLat/2)
           + cosf(radians(la1))*cosf(radians(la2))*sinf(dLon/2)*sinf(dLon/2);
  return R * 2.0f * atan2f(sqrtf(a), sqrtf(1.0f - a));
}

static int bearingTo(float la1, float lo1, float la2, float lo2) {
  float y = sinf(radians(lo2-lo1)) * cosf(radians(la2));
  float x = cosf(radians(la1))*sinf(radians(la2))
            - sinf(radians(la1))*cosf(radians(la2))*cosf(radians(lo2-lo1));
  return (int)(degrees(atan2f(y, x)) + 360) % 360;
}

// ═══════════════════════════════════════════════════════════════════════════════
//  Button debounce
// ═══════════════════════════════════════════════════════════════════════════════
static void updateBtn(Btn &b) {
  bool cur = buttonsOk ? buttons.digitalRead(b.pin) : HIGH;
  if (cur != b.last && (millis() - b.lastMs) > 40) {
    b.lastMs = millis(); b.last = cur;
    if (cur == LOW) b.pressed = true;
  }
}

// ═══════════════════════════════════════════════════════════════════════════════
//  VCOM ISR  — 2 Hz, prevents Sharp Memory LCD burn-in
// ═══════════════════════════════════════════════════════════════════════════════
// ═══════════════════════════════════════════════════════════════════════════════
//  Drawing primitives
// ═══════════════════════════════════════════════════════════════════════════════

// Arc: startDeg=0 at top, clockwise. spanDeg = how far to fill (0-360).
// thicc = stroke width in pixels.
static void drawArcFill(int cx, int cy, int r, int startDeg, int spanDeg, int thicc) {
  spanDeg = constrain(spanDeg, 0, 360);
  for (int t = startDeg; t <= startDeg + spanDeg; t++) {
    float rad = radians(t - 90);
    for (int d = 0; d < thicc; d++) {
      int x = cx + (int)((r - d) * cosf(rad));
      int y = cy + (int)((r - d) * sinf(rad));
      if (x >= 0 && x < DISP_W && y >= 0 && y < DISP_H)
        display.drawPixel(x, y, BLACK);
    }
  }
}

// Thin outline arc (background ring)
static void drawArcOutline(int cx, int cy, int r, int startDeg, int endDeg) {
  for (int t = startDeg; t <= endDeg; t++) {
    float rad = radians(t - 90);
    int x = cx + (int)(r * cosf(rad));
    int y = cy + (int)(r * sinf(rad));
    if (x >= 0 && x < DISP_W && y >= 0 && y < DISP_H)
      display.drawPixel(x, y, BLACK);
  }
}

// Rounded-corner progress bar
static void drawProgressBar(int x, int y, int w, int h, float frac) {
  frac = constrain(frac, 0.0f, 1.0f);
  display.drawRect(x, y, w, h, BLACK);
  int fill = (int)(frac * (w - 4));
  if (fill > 0) display.fillRect(x + 2, y + 2, fill, h - 4, BLACK);
}

static void drawDividerH(int y, int x0, int x1) {
  display.drawLine(x0, y, x1, y, BLACK);
}

// Cardinal direction from bearing
static const char* cardinalStr(int hdg) {
  static const char* c[] = {"N","NE","E","SE","S","SW","W","NW"};
  return c[((hdg + 22) % 360) / 45];
}

// ═══════════════════════════════════════════════════════════════════════════════
//  DASHBOARD & SCREENS (Figma-Matched Design)
// ═══════════════════════════════════════════════════════════════════════════════
static uint16_t uiBg()   { return darkTheme ? 0x0000 : 0xFFFF; }
static uint16_t uiCard() { return darkTheme ? 0x1082 : 0xDEFB; }
static uint16_t uiFg()   { return darkTheme ? 0xFFFF : 0x18C3; }
static uint16_t uiMuted(){ return 0x8410; }
static const uint16_t TEAL = 0x3DF7, ORANGE = 0xFA60, RED = 0xF800, GREEN = 0x07E0;

// Native-resolution, 4-bit coverage glyphs, blended over the actual card background.
// Use one shared baseline and measured advances; no enlarged 5x7 bitmap text.
static const SmoothFont& textFont(int size) {
  switch (activeFontId) {
    case FONT_GOOGLE_SANS:
      return size == 0 ? smoothFont_GoogleSans_12 : size <= 1 ? smoothFont_GoogleSans_10 : size == 2 ? smoothFont_GoogleSans_18 : size == 3 ? smoothFont_GoogleSans_28 : smoothFont_GoogleSans_36;
    case FONT_GALANO:
      return size == 0 ? smoothFont_Galano_12 : size <= 1 ? smoothFont_Galano_10 : size == 2 ? smoothFont_Galano_18 : size == 3 ? smoothFont_Galano_28 : smoothFont_Galano_36;
    case FONT_GALANO_ITALIC:
      return size == 0 ? smoothFont_GalanoItalic_12 : size <= 1 ? smoothFont_GalanoItalic_10 : size == 2 ? smoothFont_GalanoItalic_18 : size == 3 ? smoothFont_GalanoItalic_28 : smoothFont_GalanoItalic_36;
    case FONT_SPACE_GROTESK:
      return size == 0 ? smoothFont_SpaceGrotesk_12 : size <= 1 ? smoothFont_SpaceGrotesk_10 : size == 2 ? smoothFont_SpaceGrotesk_18 : size == 3 ? smoothFont_SpaceGrotesk_28 : smoothFont_SpaceGrotesk_36;
    case FONT_TEKTUR:
      return size == 0 ? smoothFont_Tektur_12 : size <= 1 ? smoothFont_Tektur_10 : size == 2 ? smoothFont_Tektur_18 : size == 3 ? smoothFont_Tektur_28 : smoothFont_Tektur_36;
    case FONT_METROPOLIS:
    default:
      return size == 0 ? smoothFont_Metro_12 : size <= 1 ? smoothFont_Metro_10 : size == 2 ? smoothFont_Metro_18 : size == 3 ? smoothFont_Metro_28 : smoothFont_Metro_36;
  }
}
static int textWidth(const String& v,int size){
  const auto& f=textFont(size);int w=0;
  for(size_t idx=0; idx<v.length(); idx++){
    unsigned char c=(unsigned char)v[idx];
    if(c==0xC2 && idx+1<v.length() && (unsigned char)v[idx+1]==0xB0){
      idx++;
      int r=(size>=4)?3:(size>=2?2:1);
      w+=(r*2+4)*16;
      continue;
    }
    if(c==0xE2 && idx+2<v.length() && (unsigned char)v[idx+1]==0x80 && (unsigned char)v[idx+2]==0xA2){
      idx+=2;
      w+=8*16;
      continue;
    }
    if(c==0xE2 && idx+2<v.length() && (unsigned char)v[idx+1]==0x86 && ((unsigned char)v[idx+2]==0x91 || (unsigned char)v[idx+2]==0x93)){
      idx+=2;
      w+=8*16;
      continue;
    }
    if(c==176 || c==248){
      int r=(size>=4)?3:(size>=2?2:1);
      w+=(r*2+4)*16;
      continue;
    }
    if(c<32||c>126)c='?';
    w+=f.glyphs[c-32].advance;
  }
  return (w+8)/16;
}

static void label(int x,int y,const String& v,int size=1,uint16_t color=0){
  const auto& f=textFont(size);uint16_t fg=color?color:uiFg();int pen=x*16;
  for(size_t idx=0; idx<v.length(); idx++){
    unsigned char c=(unsigned char)v[idx];
    if(c==0xC2 && idx+1<v.length() && (unsigned char)v[idx+1]==0xB0){
      idx++;
      int gx=(pen+8)/16;
      int r=(size>=4)?3:(size>=2?2:1);
      int cy=y+(size>=4?7:(size>=2?4:3));
      int cx=gx+r+1;
      display.drawCircle(cx,cy,r,fg);
      if(size>=4) display.drawCircle(cx,cy,r-1,fg);
      pen+=(r*2+4)*16;
      continue;
    }
    if(c==0xE2 && idx+2<v.length() && (unsigned char)v[idx+1]==0x80 && (unsigned char)v[idx+2]==0xA2){
      idx+=2;
      int gx=(pen+8)/16;
      int r=(size>=2)?2:1;
      int cy=y+f.cap/2;
      int cx=gx+3;
      display.fillCircle(cx,cy,r,fg);
      pen+=8*16;
      continue;
    }
    if(c==0xE2 && idx+2<v.length() && (unsigned char)v[idx+1]==0x86 && (unsigned char)v[idx+2]==0x91){ // ↑
      idx+=2;
      int gx=(pen+8)/16;
      int cy=y+(size>=4?6:(size>=2?3:2));
      int ah=size>=4?12:(size>=2?9:7);
      display.drawFastVLine(gx+3, cy, ah, fg);
      display.drawLine(gx+3, cy, gx+1, cy+2, fg);
      display.drawLine(gx+3, cy, gx+5, cy+2, fg);
      pen+=8*16;
      continue;
    }
    if(c==0xE2 && idx+2<v.length() && (unsigned char)v[idx+1]==0x86 && (unsigned char)v[idx+2]==0x93){ // ↓
      idx+=2;
      int gx=(pen+8)/16;
      int cy=y+(size>=4?6:(size>=2?3:2));
      int ah=size>=4?12:(size>=2?9:7);
      display.drawFastVLine(gx+3, cy, ah, fg);
      display.drawLine(gx+3, cy+ah-1, gx+1, cy+ah-3, fg);
      display.drawLine(gx+3, cy+ah-1, gx+5, cy+ah-3, fg);
      pen+=8*16;
      continue;
    }
    if(c==176 || c==248){
      int gx=(pen+8)/16;
      int r=(size>=4)?3:(size>=2?2:1);
      int cy=y+(size>=4?7:(size>=2?4:3));
      int cx=gx+r+1;
      display.drawCircle(cx,cy,r,fg);
      if(size>=4) display.drawCircle(cx,cy,r-1,fg);
      pen+=(r*2+4)*16;
      continue;
    }
    if(c<32||c>126)c='?';
    const auto& g=f.glyphs[c-32];
    int gx=(pen+8)/16+g.x,gy=y+f.cap-g.h-g.y;
    for(int row=0;row<g.h;row++)for(int col=0;col<g.w;col++){
      int i=row*g.w+col;uint8_t bits=f.bits[g.offset+i/2];int a=(bits>>((i&1)?0:4))&15;
      if(a == 15) display.drawPixel(gx+col,gy+row,fg);
      else if(a) display.drawPixel(gx+col,gy+row,blendText(fg,display.backgroundPixel(gx+col,gy+row),a));
    }pen+=g.advance;
  }
}
static void centeredLabel(int x,int y,int width,const String& v,int size=1,uint16_t color=0){
 label(x+(width-textWidth(v,size))/2,y,v,size,color);
}
static void centeredGlyphInCircle(int cx, int cy, char ch, int size, uint16_t fg) {
  const auto& f = textFont(size);
  unsigned char uc = (unsigned char)ch;
  if (uc < 32 || uc > 126) uc = '?';
  const auto& g = f.glyphs[uc - 32];
  int gx0 = cx - g.w / 2;
  int gy0 = cy - g.h / 2;
  for (int row = 0; row < g.h; row++) for (int col = 0; col < g.w; col++) {
    int i = row * g.w + col;
    uint8_t bits = f.bits[g.offset + i / 2];
    int a = (bits >> ((i & 1) ? 0 : 4)) & 15;
    if (a == 15) display.drawPixel(gx0 + col, gy0 + row, fg);
    else if (a) display.drawPixel(gx0 + col, gy0 + row, blendText(fg, display.backgroundPixel(gx0 + col, gy0 + row), a));
  }
}
static void drawToggleSwitch(int x, int cy, bool enabled) {
  uint16_t swBg = enabled ? (darkTheme ? 0x3CE0 : 0x2CE0) : (darkTheme ? 0x31A6 : 0xD69A);
  display.fillRoundRect(x, cy - 15, 48, 30, 15, swBg);
  display.fillCircle(enabled ? (x + 33) : (x + 15), cy, 11, 0xFFFF);
}

static void card(int x, int y, int w, int h, uint16_t color) {
  display.fillRoundRect(x, y, w, h, 8, color);
}

static String durationText() {
  char t[16];
  snprintf(t, sizeof(t), "%02lu:%02lu:%02lu",
           (unsigned long)ride.elapsedSec / 3600,
           (unsigned long)(ride.elapsedSec / 60) % 60,
           (unsigned long)ride.elapsedSec % 60);
  return t;
}

#include "ble_sensors.h"

// Live Battery State & Hardware ADC (Waveshare ESP32-S3-Touch-LCD-2.8)
// Schematic Pin Mapping:
//   GPIO 8: NLBAT0ADC (Analog input via R5 200k + R11 100k voltage divider)
//   GPIO 7: NLBAT0Control / SYS_EN (Power latch output, driven HIGH)
//   GPIO 6: NLKey0BAT (Power button input)
#define BAT_ADC_PIN 8
#define BAT_DIVIDER_RATIO 3.0f // (200k + 100k) / 100k = 3.0

static bool batteryConnected = false;
static int batteryPercent = 0;
static bool batteryCharging = false;
static bool batteryAlert = false;
static float batteryVoltage = 0.0f;
static float batteryFilteredV = 0.0f;
static bool batteryManualOverride = false;
static float s_batEstimatedLoadMa = 160.0f;
static float s_batLoadSagV = 0.038f;

static int calcBatteryPercent(float v) {
  if (v >= 4.15f) return 100;
  if (v <= 3.25f) return 0;
  static const struct { float v; int p; } lut[] = {
    {4.15f, 100},
    {4.09f, 95},
    {4.02f, 90},
    {3.94f, 80},
    {3.85f, 70},
    {3.78f, 60},
    {3.73f, 50},
    {3.69f, 40},
    {3.64f, 30},
    {3.57f, 20},
    {3.47f, 10},
    {3.35f, 5},
    {3.25f, 0}
  };
  for (size_t i = 0; i < sizeof(lut)/sizeof(lut[0]) - 1; ++i) {
    if (v >= lut[i+1].v) {
      float span = lut[i].v - lut[i+1].v;
      float frac = (v - lut[i+1].v) / span;
      return (int)roundf(lut[i+1].p + frac * (lut[i].p - lut[i+1].p));
    }
  }
  return 0;
}

static void updateBattery(bool force = false) {
  if (batteryManualOverride && !force) return;

  static uint32_t lastReadMs = 0;
  uint32_t now = millis();
  if (!force && lastReadMs > 0 && (now - lastReadMs < 1000)) return;
  lastReadMs = now;

  // Sample ADC 16 times and take trimmed middle-8 average to reject SPI/radio burst dips
  uint32_t samples[16];
  for (int i = 0; i < 16; ++i) {
    samples[i] = analogReadMilliVolts(BAT_ADC_PIN);
    delayMicroseconds(120);
  }
  for (int i = 1; i < 16; ++i) {
    uint32_t key = samples[i];
    int j = i - 1;
    while (j >= 0 && samples[j] > key) {
      samples[j + 1] = samples[j];
      j--;
    }
    samples[j + 1] = key;
  }
  uint32_t sumMv = 0;
  for (int i = 4; i < 12; ++i) sumMv += samples[i];
  float pinVolts = (sumMv / 8.0f) / 1000.0f;
  float rawVbat = pinVolts * BAT_DIVIDER_RATIO;

  // Static tracking for universal charger detection (iPhone chargers, wall adapters, power banks, PC)
  static float s_lastRawVbat = 0.0f;
  static uint8_t s_unplugConfirmCount = 0;
  static float s_historyVbat[6] = {0};
  static uint32_t s_lastHistMs = 0;
  static uint8_t s_histCount = 0;
  static uint8_t s_histIdx = 0;

  bool prevCharging = batteryCharging;
  bool usbHost = false;
#if CONFIG_IDF_TARGET_ESP32S3
  usbHost = HWCDC::isPlugged();
#endif

  // Li-ion battery is connected if raw voltage >= 2.50V
  if (rawVbat >= 2.50f || batteryVoltage >= 2.50f) {
    batteryConnected = true;

    // 1. USB Host (PC) is always authentic charging
    if (usbHost) {
      batteryCharging = true;
      s_unplugConfirmCount = 0;
    }
    // 2. Standalone chargers (iPhone / wall / power bank):
    else {
      float stepDelta = (s_lastRawVbat > 2.0f) ? (rawVbat - s_lastRawVbat) : 0.0f;
      float filterDelta = (batteryFilteredV > 1.0f) ? (rawVbat - batteryFilteredV) : 0.0f;

      if (!batteryCharging) {
        // Genuine charger plug-in: charging current creates large step (>= +110mV)
        // Require 2 consecutive confirmations to reject single-sample spikes and battery relaxation
        if (stepDelta >= 0.110f && filterDelta >= 0.080f) {
          s_unplugConfirmCount++;
          if (s_unplugConfirmCount >= 2) {
            batteryCharging = true;
            s_unplugConfirmCount = 0;
            batteryFilteredV = rawVbat;
          }
        } else {
          s_unplugConfirmCount = 0;
        }
      } else {
        // Unplug detection: instant drop of >= 40mV
        if (stepDelta <= -0.040f || filterDelta <= -0.040f) {
          batteryCharging = false;
          s_unplugConfirmCount = 0;
          batteryFilteredV = rawVbat;
        }
      }
    }

    if (s_lastRawVbat <= 2.0f) {
      // First sample on boot: ONLY set charging if USB host is actively connected.
      batteryCharging = usbHost;
    }

    // Update rolling 24-second history buffer (sampled every 4 seconds)
    if (s_lastHistMs == 0 || (now - s_lastHistMs >= 4000UL)) {
      s_lastHistMs = now;
      s_historyVbat[s_histIdx] = rawVbat;
      s_histIdx = (s_histIdx + 1) % 6;
      if (s_histCount < 6) s_histCount++;

      // Rolling trend evaluation over 16-24 seconds
      if (s_histCount >= 4 && rawVbat >= 2.50f) {
        uint8_t oldestIdx = (s_histCount < 6) ? 0 : s_histIdx;
        float oldestVbat = s_historyVbat[oldestIdx];
        float trendDelta = rawVbat - oldestVbat;

        if (!batteryCharging && !usbHost) {
          // Detect device powered on while already connected to standalone charger:
          // Require a stronger sustained upward voltage climb (+130mV over history window)
          // so normal post-load battery voltage relaxation cannot falsely latch charging mode.
          if (trendDelta >= 0.130f && rawVbat >= 3.70f) {
            batteryCharging = true;
          }
        }
        else if (batteryCharging && !usbHost) {
          // If latched in charging on battery, but voltage is flat or dropping:
          // Exit charging mode immediately!
          if (trendDelta <= 0.000f || (rawVbat < 4.10f && trendDelta <= 0.005f)) {
            batteryCharging = false;
          }
        }
      }
    }

    s_lastRawVbat = rawVbat;

    // Exponential moving average filter (smooth steady display without delaying stepDelta plug detection)
    if (batteryFilteredV < 1.0f) {
      batteryFilteredV = rawVbat;
    } else {
      batteryFilteredV = 0.90f * batteryFilteredV + 0.10f * rawVbat;
    }
    batteryVoltage = batteryFilteredV;

    // Trigger UI redraw and log if charging state changed
    if (batteryCharging != prevCharging) {
      uiRevision++;
      Serial.printf("[BAT_STATE] charging=%d usbHost=%d vbat=%.2fV raw=%.2fV\n",
                    (int)batteryCharging, (int)usbHost, batteryVoltage, rawVbat);
    }

    // Effective open-circuit cell voltage compensation:
    // Estimate pack + wire + protection-FET ESR (~240 mOhm) against real subsystem draw.
    float targetSagV = constrain((s_batEstimatedLoadMa * 0.001f) * 0.24f, 0.015f, 0.145f);
    s_batLoadSagV = force ? targetSagV : (0.85f * s_batLoadSagV + 0.15f * targetSagV);

    float vCell = batteryVoltage;
    if (batteryCharging) {
      // In CC phase (<4.00V), charger current lifts terminal voltage (~60mV across total ESR).
      // In CV phase (>=4.00V), charging current tapers smoothly to 0mA at 4.15V.
      float chgOffset = 0.060f;
      if (batteryVoltage > 4.00f) {
        float taper = (4.15f - batteryVoltage) / (4.15f - 4.00f);
        if (taper < 0.0f) taper = 0.0f;
        chgOffset *= taper;
      }
      vCell -= chgOffset;
    } else {
      vCell += s_batLoadSagV;
    }
    int calculated = calcBatteryPercent(vCell);

    if (batteryPercent == 0 || force) {
      batteryPercent = calculated;
    } else {
      static int s_upCount = 0;
      static int s_downCount = 0;
      static uint32_t s_lastDropMs = 0;
      static uint32_t s_lastRiseMs = 0;

      if (calculated > batteryPercent) {
        s_downCount = 0;
        if (batteryCharging) {
          // Smooth upward climb while charging (rate-limited to avoid instant terminal-lift jumps)
          if (s_lastRiseMs == 0 || millis() - s_lastRiseMs >= 12000UL) {
            s_upCount++;
            if (s_upCount >= 4) {
              batteryPercent++;
              s_upCount = 0;
              s_lastRiseMs = millis();
            }
          }
        } else {
          // Keep discharge mostly monotonic; allow gradual recovery only for significant (>=4%) sustained rebound
          if (calculated - batteryPercent >= 4) {
            s_upCount++;
            if (s_upCount >= 45) {
              batteryPercent++;
              s_upCount = 0;
            }
          } else {
            s_upCount = 0;
          }
        }
      } else if (calculated < batteryPercent) {
        s_upCount = 0;
        if (batteryCharging) {
          // While plugged in, resist artificial downwards dips from CPU burst spikes
          if (batteryPercent - calculated >= 3) {
            s_downCount += 2;
          } else {
            s_downCount++;
          }
          if (s_downCount >= 10) {
            batteryPercent--;
            s_downCount = 0;
          }
        } else {
          // While discharging, rate-limit drops to at most 1% per 30 seconds after 5 consistent samples.
          if (s_lastDropMs == 0 || millis() - s_lastDropMs >= 30000UL) {
            s_downCount++;
            if (s_downCount >= 5) {
              batteryPercent--;
              s_downCount = 0;
              s_lastDropMs = millis();
            }
          }
        }
      } else {
        s_upCount = 0;
        s_downCount = 0;
      }
    }

    batteryAlert = (!batteryCharging && batteryPercent <= 10);

    static uint32_t s_lastLogMs = 0;
    if (now - s_lastLogMs >= 10000UL) {
      s_lastLogMs = now;
      if (batteryCharging) {
        Serial.printf("[BAT_CHG] vbat=%.2fV pct=%d%% target=%d%% raw_mv=%u\n",
                      batteryVoltage, batteryPercent, calculated, sumMv / 8);
      }
    }
  } else {
    batteryConnected = false;
    batteryPercent = 0;
    batteryCharging = false;
    batteryAlert = false;
  }
}

static void statusBar(bool showStatusIcons = true, bool clearPage = true) {
  if (clearPage) display.fillScreen(uiBg());
  else display.fillRect(0, 0, DISP_W, 29, uiBg());
  // Kolkata: UTC+05:30 all year. Keep UTC internally for activity files.
  String clock = "--:--";
  String meridiem;
  time_t now = time(nullptr);
  if (now >= 1704067200) {
    struct tm local;
    localtime_r(&now, &local);
    char t[16];
    snprintf(t, sizeof(t), "%d:%02d", local.tm_hour % 12 == 0 ? 12 : local.tm_hour % 12, local.tm_min);
    clock = t;
    meridiem = local.tm_hour < 12 ? "AM" : "PM";
  }
  label(12, 10, clock, 0, uiFg());
  if (meridiem.length()) {
    int clockW = textWidth(clock, 0);
    label(12 + clockW + 2, 10, meridiem, 0, uiFg());
  }

  // Quick Settings uses a chevron instead of the four centre indicators.
  if (showStatusIcons) {
    // Centre the visible 16px icons as a group, not a fixed left anchor.
    const bool recording = activityRecording();
    const uint32_t nowMs = millis();
    const bool blinkOn = (nowMs / 500) % 2;
    const uint16_t unavailable = blinkOn ? RED : uiBg();

    // Check BLE sensor or phone connection
    int bCount = bleCount() + (blePhoneConnected() ? 1 : 0);
    bool bleConnected = (bCount > 0);

    // Check ANT+ active sensor connection
    bool antHrConn  = antReady && (antHRMs > 0 && (nowMs - antHRMs < 5000) && antHR > 0);
    bool antPwrConn = antReady && (antPowerMs > 0 && (nowMs - antPowerMs < 5000));
    bool antSpdConn = antReady && (antSpeedMs > 0 && (nowMs - antSpeedMs < 5000));
    bool antCadConn = antReady && (antCadMs > 0 && (nowMs - antCadMs < 5000));
    bool antConnected = (antHrConn || antPwrConn || antSpdConn || antCadConn);

    bool showBleIcon = false;
    uint16_t bleColor = uiFg();
    bool showAntIcon = false;
    uint16_t antColor = uiFg();

    if (!bleReady) {
      showBleIcon = true;
      bleColor = unavailable;
    } else if (bleConnected) {
      showBleIcon = true;
      bleColor = uiFg();
    }

    if (antConnected) {
      showAntIcon = true;
      antColor = uiFg();
    }

    // Connected sensor-type icons were moved to the Homepage hero card & Quick Settings top card
    const wifi_mode_t mode = WiFi.getMode();
    const bool wifiOff = mode == WIFI_OFF;
    const bool apReady = (mode == WIFI_AP || mode == WIFI_AP_STA) &&
                         uint32_t(WiFi.softAPIP()) != 0;
    const bool wifiAvailable = WiFi.status() == WL_CONNECTED || apReady;

    int count = (recording ? 1 : 0) + 1 /* Satellite */ +
                (showBleIcon ? 1 : 0) + (showAntIcon ? 1 : 0) +
                1 /* Wi-Fi */;
    int iconSize = 16, gap = 6;
    if (count == 5) { iconSize = 14; gap = 5; }
    int iconY = 5 + (16 - iconSize) / 2;
    int x = (DISP_W - (count * iconSize + (count - 1) * gap)) / 2;

    if (recording) {
      const uint16_t actCol = darkTheme ? 0x3CE0 : 0x05E0;
      const CustomIcon actIcon = currentSportSmallIcon();
      drawCustomIcon(display, x, iconY, blinkOn ? actCol : uiBg(), actIcon, iconSize, iconSize);
      x += iconSize + gap;
    }

    // Satellite (GPS)
    drawSatelliteIcon(display, x, iconY, ride.gpsFixed ? uiFg() : unavailable, iconSize, iconSize);
    x += iconSize + gap;

    // Bluetooth Icon (White when connected, Red blinking only if service unavailable)
    if (showBleIcon) {
      drawCustomIcon(display, x, iconY, bleColor, bleConnected ? CustomIcon::bluetoothConnectedIcon : CustomIcon::bluetoothDisconnectedIcon, iconSize, iconSize);
      x += iconSize + gap;
    }

    // ANT+ Icon (White when connected to an ANT+ sensor)
    if (showAntIcon) {
      drawCustomIcon(display, x, iconY, antColor, CustomIcon::antIcon, iconSize, iconSize);
      x += iconSize + gap;
    }

    // Wi-Fi Icon (White when connected, muted grey in idle)
    drawWifiStateIcon(display, x, iconY, wifiOff ? uiMuted() : (wifiAvailable ? uiFg() : uiMuted()), wifiAvailable, iconSize, iconSize);
  }

  // Battery Status (Frame 27 Parity with User Spec Ranges & NO BATTERY Detection)
  String batteryText;
  uint16_t batCol;
  if (!batteryConnected) {
    batteryText = "";
    batCol = uiMuted();
  } else if (batteryCharging) {
    batteryText = String(batteryPercent) + "%";
    batCol = 0x3CE0; // Charging green
  } else if (batteryAlert || batteryPercent <= 10) {
    batteryText = String(batteryPercent) + "%";
    batCol = 0xF800; // Red alert (0-10)
  } else if (batteryPercent <= 40) {
    batteryText = String(batteryPercent) + "%";
    batCol = 0xF800; // Red low (11-40)
  } else if (batteryPercent <= 60) {
    batteryText = String(batteryPercent) + "%";
    batCol = 0xFA60; // Amber (41-60)
  } else {
    batteryText = String(batteryPercent) + "%";
    batCol = uiFg(); // Crisp white in dark theme (61-100)
  }

  int batX = 212;
  int batY = 11;
  if (batteryText.length() > 0) {
    label(batX - 4 - textWidth(batteryText, 0), 10, batteryText, 0, batCol);
  }
  drawBatteryIcon(display, batX, batY, batteryPercent, batteryCharging, batteryAlert, batCol, batteryConnected, 20, 10);
}

// One binary FIT activity per SD file; finalized on Save.
File activityFile;
String activityPath, activityMessage = "Ready - tap Start";
uint32_t activityPoints = 0;
extern bool ridePaused;
#include "activity_archive.h"
#include "activity_fit.h"
static void resetMaxSpeedTracker();
static void resetFusedHeading();
static String formatCompactSteps(uint32_t steps) {
  if (steps < 1000UL) return String(steps);
  return String((float)steps / 1000.0f, 2) + "K";
}

static String paceText(float kmh){
  if(kmh < 0.5f) return "--:--";
  unsigned seconds = lroundf(3600.0f / kmh);
  if(seconds > 3599) return "59:59";
  unsigned mm = seconds / 60;
  unsigned ss = seconds % 60;
  return String(mm) + ":" + (ss < 10 ? "0" : "") + String(ss);
}
static float s_filteredGpsSpeed = 0.0f;
static float s_elevMin = 0.0f, s_elevMax = 0.0f, s_descMin = 0.0f, s_descMax = 0.0f;
static bool s_elevInit = false;
static float s_dashArcSpeed = 0.0f;
static uint32_t s_dashArcLastMs = 0;

static void resetActivityTelemetry() {
  ridePaused = false;
  autoPaused = false;
  autoPauseStartMs = 0;
  nearZeroSpeedStartMs = 0;
  autoResumeMovementStartMs = 0;
  autoPauseAnchorLat = 0.0f;
  autoPauseAnchorLon = 0.0f;
  s_manualResumePromptOpen = false;
  s_manualPauseAnchorLat = 0.0f;
  s_manualPauseAnchorLon = 0.0f;
  s_manualPauseStepsAnchor = 0;
  controlSliderOffset = 0;
  controlSliderDragging = false;
  resetMaxSpeedTracker();
  resetFusedHeading();
  imu.setStandby(false);
  imu.resetPedometer();
  trackLen = 0;
  distAccum = 0.0f;
  lastLat = 0.0f;
  lastLon = 0.0f;
  distAnchorLat = 0.0f;
  distAnchorLon = 0.0f;
  lastTrackLat = 0.0f;
  lastTrackLon = 0.0f;
  lastTrackCommitMs = 0;
  lastGoodGpsMs = 0;
  pendingSettleLat = 0.0f;
  pendingSettleLon = 0.0f;
  gpsSettleCount = 0;
  trackDropoutPending = false;
  candTrackValid = false;
  candTrackBreakSeg = false;
  candTrackLat = 0.0f;
  candTrackLon = 0.0f;
  candTrackAlt = 0.0f;
  candTrackSec = 0;
  candTrackMs = 0;
  s_gpsQualityOk = false;
  s_gpsSettledNow = false;
  lastBaroAltM = 0.0f;
  hasLastBaroAlt = false;
  s_rideElevSeaLevelPa = 0.0f;
  s_rideElevTrackAltM = 0.0f;
  s_hasRideElevTrackAlt = false;
  s_altRef.unfreeze();
  s_filteredGpsSpeed = 0.0f;
  s_elevMin = 0.0f;
  s_elevMax = 0.0f;
  s_descMin = 0.0f;
  s_descMax = 0.0f;
  s_elevInit = false;
  altHadValid = false;
  hrSum = powerSum = footCadSum = bikeCadSum = 0;
  hrSamples = powerSamples = footCadSamples = bikeCadSamples = 0;
  hrMax = 0;
  hrMin = 255;
  footCadMax = 0;
  bikeCadMax = 0;
  bikeTotalCycles = 0.0f;

  ride.distanceKm = 0.0f;
  ride.elevationGainM = 0.0f;
  ride.elevationLossM = 0.0f;
  ride.elapsedSec = 0;
  ride.speedKmh = 0.0f;
  ride.avgSpeedKmh = 0.0f;
  ride.maxSpeedKmh = 0.0f;
  ride.cadenceRpm = 0;
  ride.powerW = 0;
  ride.maxPowerW = 0;
  ride.stepCount = 0;
  ride.stepCadenceSpm = 0;
  ride.strideLengthM = 0.0f;
  ride.walkingPaceMinKm = 0.0f;
  calorieEstimate = 0.0f;
  calorieSeconds = 0;
  s_dashArcSpeed = 0.0f;
  s_dashArcLastMs = 0;
}
#include "system_logs.h"
#include "activity_recovery.h"

static String benchRidePath;
static bool benchStarting = false;
static bool beginActivityFile() {
  recorderFault = false;
  activityPath = "";
  activityPoints=0;
  lastTrackMs = 0;
  resetActivityTelemetry();
  time_t now=time(nullptr);
  if (gps.date.isValid() && gps.time.isValid() && gps.time.age() < 2000 && gps.date.year() >= 2024) {
    int64_t ep = RtcClock::utcCalendarToEpoch(gps.date.year(), gps.date.month(), gps.date.day(),
                                              gps.time.hour(), gps.time.minute(), gps.time.second());
    if (ep >= 1704067200LL) {
      time_t gpsEpoch = (time_t)ep;
      struct timeval tv = { .tv_sec = gpsEpoch, .tv_usec = 0 };
      settimeofday(&tv, nullptr);
      now = gpsEpoch;
    }
  }
  if (now < 1704067200) {
    activityMessage = "Clock unavailable";
    return false;
  }
  if (!sdOk) {
    activityMessage = "Live activity (no SD)";
    activityPath = "";
    return false;
  }
  struct tm local; localtime_r(&now, &local); char stamp[32];
  strftime(stamp, sizeof(stamp), "%Y-%m-%d-%H-%M-%S", &local);
  SD_MMC.mkdir("/activities");
  const char* sportPrefix = (sportMode == SPORT_WALK) ? "walk-" : ((sportMode == SPORT_RUN) ? "run-" : "ride-");
  String base = String(benchStarting ? "/bench-" : "/activities/") + sportPrefix + stamp;
  activityPath = base + ".fit";
  for (unsigned i = 1; SD_MMC.exists(activityPath) ||
       SD_MMC.exists(companion(activityPath, ".gpx")) ||
       SD_MMC.exists(companion(activityPath, ".csv")) ||
       SD_MMC.exists(companion(activityPath, ".journal")); ++i) {
    if (i > 1000) { activityPath = ""; return false; }
    activityPath = base + "_" + String(i) + ".fit";
  }
  activityFile = SD_MMC.open(activityPath, FILE_WRITE);
  if (!activityFile) {
    activityMessage = "SD write failed (live mode)";
    activityPath = "";
    return false;
  }
  fitBegin(); archiveBegin();
  virtualPower.reset();
  baroRoadGradePct = 0.0f;
  lastVpBaroAltM = NAN;
  vpHorizDistM = 0.0f;
  checkpointStart();
  if (fitFailed || !gpxFile || !samplesFile) recordingError();
  if (!benchStarting) SystemLogs::instance().logActivityStart((uint8_t)sportMode);
  activityMessage = "Recording FIT to SD"; return true;
}
static float topPeaks[4] = {0, 0, 0, 0};
static int peakCount = 0;
static float speedHist[3] = {0, 0, 0};
static int histCount = 0;

static void resetMaxSpeedTracker() {
  for (int i = 0; i < 4; i++) topPeaks[i] = 0.0f;
  for (int i = 0; i < 3; i++) speedHist[i] = 0.0f;
  peakCount = 0;
  histCount = 0;
  ride.maxSpeedKmh = 0.0f;
}

extern bool ridePaused;
// ═══════════════════════════════════════════════════════════════════════════════
//  INTELLIGENT HEADING FUSION (Compass & GPS Course Over Ground)
// ═══════════════════════════════════════════════════════════════════════════════
float s_fusedHeading = 0.0f;
static bool  s_fusedHeadingInit = false;
static uint32_t s_gpsMovingStartMs = 0;
static bool  s_gpsHeadingLocked = false;
static float s_lastStableMovingHeading = 0.0f;

static void resetFusedHeading() {
  s_gpsHeadingLocked = false;
  s_gpsMovingStartMs = 0;
}

static void updateFusedHeading() {
  bool compassValid = (compass.ready && isfinite(compass.heading) && (millis() - compass.lastSample < 1500));
  bool gpsValid = (ride.gpsFixed && gps.course.isValid() && gps.course.age() < 2500);

  // High-speed straight patch threshold: >= 5 km/h walking, >= 8 km/h running, >= 12 km/h cycling
  float highSpeedThreshold = (sportMode == SPORT_WALK) ? 5.0f : ((sportMode == SPORT_RUN) ? 8.0f : 12.0f);
  bool highSpeedStraight = (gpsValid && ride.speedKmh >= highSpeedThreshold);

  float targetHeading = s_fusedHeading;
  float filterAlpha = 0.22f;

  if (compassValid) {
    // Prioritize clean compass data for live heading
    targetHeading = compass.heading;
    filterAlpha = 0.25f;

    if (highSpeedStraight) {
      // Blend GPS course decisively on higher-speed runs so Course-Up map rotation tracks turns smoothly
      float gpsCourse = (float)gps.course.deg();
      float diff = gpsCourse - compass.heading;
      while (diff < -180.0f) diff += 360.0f;
      while (diff > 180.0f)  diff -= 360.0f;

      if (fabsf(diff) < 90.0f) {
        targetHeading = fmodf(compass.heading + diff * 0.80f + 360.0f, 360.0f);
        filterAlpha = 0.45f;
      }
    }
  } else if (gpsValid && ride.speedKmh >= 2.0f) {
    // Fallback to GPS course if compass unavailable
    targetHeading = (float)gps.course.deg();
    filterAlpha = 0.40f;
  }

  if (!s_fusedHeadingInit) {
    s_fusedHeading = targetHeading;
    s_fusedHeadingInit = true;
  } else {
    float diff = targetHeading - s_fusedHeading;
    while (diff < -180.0f) diff += 360.0f;
    while (diff > 180.0f)  diff -= 360.0f;

    float absDiff = fabsf(diff);
    if (absDiff > 0.35f) {
      float alpha = filterAlpha;
      if (absDiff < 1.5f) {
        float t = (absDiff - 0.35f) / 1.15f;
        alpha *= (0.25f + 0.75f * t); // Ease-in spring damping for fractional differences
      }
      s_fusedHeading = fmodf(s_fusedHeading + diff * alpha + 360.0f, 360.0f);
    }
  }

  ride.heading = (int)lroundf(s_fusedHeading) % 360;
}

static void updateMaxSpeed(float currentSpeed) {
  if (!rideStarted || ridePaused) return;

  float minMovingSpeed = (sportMode == SPORT_WALK) ? 1.0f : ((sportMode == SPORT_RUN) ? 2.5f : 2.0f);
  float gaugeMax = (sportMode == SPORT_WALK) ? cfg.maxSpeedWalk : ((sportMode == SPORT_RUN) ? cfg.maxSpeedRun : cfg.maxSpeedRide);

  // Reject speeds below moving threshold (idle) or above plausible physical maximum
  if (currentSpeed < minMovingSpeed || currentSpeed > gaugeMax * 1.3f) {
    histCount = 0; // Break sustained chain when in idle/deadzone
    return;
  }

  // Physical acceleration limit: human motion cannot jump more than 10 km/h in a single second from standstill
  if (histCount > 0 && abs(currentSpeed - speedHist[0]) > 10.0f) {
    return; // Discard erratic single-second GPS jump
  }

  // Shift history
  speedHist[2] = speedHist[1];
  speedHist[1] = speedHist[0];
  speedHist[0] = currentSpeed;
  if (histCount < 3) histCount++;

  // Must have at least 3 consecutive seconds of actual movement
  if (histCount < 3) return;

  // 3-second sustained speed
  float sustained = (speedHist[0] + speedHist[1] + speedHist[2]) / 3.0f;

  // Track top 4 sustained peaks
  if (peakCount == 0) {
    topPeaks[0] = sustained;
    peakCount = 1;
  } else {
    if (peakCount < 4) {
      topPeaks[peakCount++] = sustained;
      // Sort descending
      for (int i = 0; i < peakCount - 1; i++) {
        for (int j = i + 1; j < peakCount; j++) {
          if (topPeaks[j] > topPeaks[i]) {
            float tmp = topPeaks[i]; topPeaks[i] = topPeaks[j]; topPeaks[j] = tmp;
          }
        }
      }
    } else if (sustained > topPeaks[3]) {
      topPeaks[3] = sustained;
      // Sort descending
      for (int i = 2; i >= 0; i--) {
        if (topPeaks[i+1] > topPeaks[i]) {
          float tmp = topPeaks[i]; topPeaks[i] = topPeaks[i+1]; topPeaks[i+1] = tmp;
        }
      }
    }
  }

  // Calculate mean average of top maxes
  if (peakCount >= 3) {
    float sum = 0.0f;
    for (int i = 0; i < peakCount; i++) sum += topPeaks[i];
    ride.maxSpeedKmh = sum / (float)peakCount;
  } else {
    ride.maxSpeedKmh = topPeaks[0];
  }
}

static void syncExternalSensorMetrics() {
  if (!isFootSport() && sensors.speedPhysical && millis() - externalSensorMs < 5000)
    ride.speedKmh = sensors.physSpeedKmh;
  if (!isFootSport() && bleSpeedReady)
    ride.speedKmh = bleSpeed;

  ride.cadenceRpm = (sensors.cadencePhysical && millis() - externalSensorMs < 5000)
                    ? sensors.physCadenceRpm
                    : 0;
  if (bleCadReady) ride.cadenceRpm = bleCad;
  if (isFootSport()) ride.cadenceRpm = ride.stepCadenceSpm;

  if (!isFootSport() && blePowerReady) {
    virtualPowerActive = false;
    ride.powerW = blePower;
  } else if (!isFootSport()) {
    bool cadSourceOk = bleCadReady || (sensors.cadencePhysical && millis() - externalSensorMs < 5000);
    virtualPowerActive = cadSourceOk;
    ride.powerW = cadSourceOk ? (int)virtualPower.getAvg3sWatts() : 0;
  } else {
    virtualPowerActive = false;
    ride.powerW = 0;
  }
}

static void commitTrackPoint(float lat, float lon, float alt, uint32_t elapsedSec, uint32_t ptMs, bool breakSeg, time_t sampleEpoch) {
  syncExternalSensorMetrics();
  sampleSensorHistory();
  if (breakSeg && activityFile) {
    archiveBreakSegment();
  }
  if (activityFile) {
    float savedAlt = ride.altM;
    ride.altM = alt;
    archivePoint(lat, lon, sampleEpoch);
    ride.altM = savedAlt;
  }
  if (track) {
    if (trackLen >= MAX_TRACK) {
      int half = MAX_TRACK / 2;
      int newHalf = half / 2;
      for (int i = 1; i < newHalf; i++) track[i] = track[i * 2];
      int remaining = MAX_TRACK - half;
      memmove(&track[newHalf], &track[half], remaining * sizeof(TrackPoint));
      trackLen = newHalf + remaining;
    }
    track[trackLen++] = {lat, lon, alt, elapsedSec};
  }
  lastTrackLat = lat;
  lastTrackLon = lon;
  lastTrackCommitMs = ptMs;
}

static void flushPendingTrackCandidate() {
  if (!candTrackValid) return;
  commitTrackPoint(candTrackLat, candTrackLon, candTrackAlt, candTrackSec, candTrackMs, candTrackBreakSeg, candTrackEpoch);
  candTrackValid = false;
  candTrackBreakSeg = false;
  trackDropoutPending = false;
}

static bool saveActivity() {
  flushPendingTrackCandidate();
  if (activityFile) checkpointSample(true);
  bool hadOpen = (bool)activityFile;
  float savedDist = ride.distanceKm;
  uint8_t savedSport = (uint8_t)sportMode;
  bool ok = false;
  if (activityFile) {
    ok = fitFinish();
    archiveFinish(ok);
    if (ok) clearCheckpoint();
    activityMessage = ok ? "Saved "+String(activityPoints)+" FIT points" : "FIT save failed";
  }
  else { archiveFinish(false); activityMessage="No open activity to save"; }
  if (hadOpen || rideStarted) {
    SystemLogs::instance().logActivityClose(savedSport, ok, savedDist, !ok);
  }
  rideStarted=false;
  resetActivityTelemetry();
  uiRevision++;
  return ok;
}
static bool activityEndConfirm = false;
static bool activityShortDiscardConfirm = false;
static void discardActivity() {
  float discDist = ride.distanceKm;
  uint8_t discSport = (uint8_t)sportMode;
  String fitP = activityPath;
  if (activityFile) activityFile.close();
  if (gpxFile) gpxFile.close();
  if (samplesFile) samplesFile.close();
  if (sdOk && fitP.length() > 0) {
    clearCheckpoint();
    SD_MMC.remove(fitP);
    SD_MMC.remove(companion(fitP, ".gpx"));
    SD_MMC.remove(companion(fitP, ".csv"));
    SD_MMC.remove(companion(fitP, ".summary.json"));
  }
  if ((!benchRidePath.length() || fitP != benchRidePath) && (rideStarted || fitP.length() > 0)) {
    SystemLogs::instance().logActivityClose(discSport, false, discDist);
  }
  activityPath = "";
  activityPoints = 0;
  rideStarted = false;
  resetActivityTelemetry();
  activityMessage = "Activity discarded";
  uiRevision++;
}
#include "async_nav_routing.h"
#include "assistnow_service.h"
#include "strava_sync.h"
#include "quick_settings.h"
static bool activityRecording(){return rideStarted && !ridePaused && !autoPaused;}

static void heartCard(int y, int h) {
  int hrVal = bleHRReady ? bleHR : 0;
  int zone = calcHrZone(hrVal);
  const HrZoneColors &zc = HR_ZONE_PALETTES[zone - 1];

  uint16_t cardBg = darkTheme ? zc.bgDark : zc.bgLight;
  uint16_t hrFg   = darkTheme ? zc.textDark : zc.textLight;
  uint16_t hrSub  = darkTheme ? zc.subDark : zc.subLight;

  card(6, y, 228, h, cardBg);

  // AVG
  label(16, y + 6, "AVG", 1, hrSub);
  label(16, y + 16, (hrSamples?String(hrSum/hrSamples):String("--")), 2, hrFg);

  // Current HR & Zone
  label(42, y + 16, bleHRReady ? "ZONE " + String(zone) : "NO DATA", 1, hrFg);
  label(84, y + 8, (bleHRReady?String(hrVal):String("--")), 3, hrFg);
  label(144, y + 16, "BPM", 1, hrFg);
  drawHeartIcon(display, 168, y + 15, hrFg);

  // MAX
  label(192, y + 6, "MAX", 1, hrSub);
  label(192, y + 16, (hrSamples?String(hrMax):String("--")), 2, hrFg);

  // 5-Zone Bar with Active Indicator
  if (bleHRReady) drawHRZoneBar(display, 16, y + 46, 208, zone);
}

static inline uint16_t sportAccentCol(bool forBar = false) {
  if (sportMode == SPORT_WALK) return darkTheme ? 0x2EC8 : 0x1482;
  if (sportMode == SPORT_RUN)  return darkTheme ? ORANGE : 0xC360;
  return darkTheme ? TEAL : (forBar ? 0x0392 : 0x0496);
}

static void drawDashScreen() {
  statusBar();

  uint16_t fgCol = uiFg();
  uint16_t mutedCol = darkTheme ? 0x9CF3 : 0x52AA;
  uint16_t cardBg = darkTheme ? 0x18C3 : 0xDEFB;
  uint16_t spdBarCol = sportAccentCol(true);
  uint16_t accentCol = sportAccentCol(false);

  // 1. Top Hero Speed / Pace Row (y = 32..72): AVG (Left) | Giant Live Speed (Center) | MAX (Right)
  label(12, 34, "AVG", 0, mutedCol);
  String avgSp = ride.elapsedSec ? (isFootSport() ? paceText(ride.avgSpeedKmh) : String(ride.avgSpeedKmh, 1)) : (isFootSport() ? String("--:--") : String("--.-"));
  int avgSz = (textWidth(avgSp, 2) <= 52) ? 2 : 1;
  label(12, 48, avgSp, avgSz, fgCol);

  label(228 - textWidth("MAX", 0), 34, "MAX", 0, mutedCol);
  String maxSp = ride.elapsedSec ? (isFootSport() ? paceText(ride.maxSpeedKmh) : String(ride.maxSpeedKmh, 1)) : (isFootSport() ? String("--:--") : String("--.-"));
  int maxSz = (textWidth(maxSp, 2) <= 52) ? 2 : 1;
  label(228 - textWidth(maxSp, maxSz), 48, maxSp, maxSz, fgCol);

  String sp = speedAvailable() ? (isFootSport() ? paceText(ride.speedKmh) : String(ride.speedKmh, 1)) : (isFootSport() ? String("--:--") : String("--.-"));
  int spSz = (textWidth(sp, 4) <= 118) ? 4 : 3;
  int spY = (spSz == 4) ? 37 : 42;
  centeredLabel(58, spY, 124, sp, spSz, fgCol);

  // 2. Full-Width Horizontal Speed / Pace Progress Bar (12, 78, 216, 10, R=5)
  float arcMinSpd = (sportMode == SPORT_WALK) ? 0.5f : ((sportMode == SPORT_RUN) ? 0.6f : 0.8f);
  float gaugeMax = (sportMode == SPORT_WALK) ? cfg.maxSpeedWalk : ((sportMode == SPORT_RUN) ? cfg.maxSpeedRun : cfg.maxSpeedRide);
  float rawArcSpd = (ride.speedKmh >= arcMinSpd && activityRecording()) ? ride.speedKmh : 0.0f;
  float spVal = activityRecording() ? max(0.0f, s_dashArcSpeed) : 0.0f;
  if (rawArcSpd > 0.0f && spVal == 0.0f) spVal = rawArcSpd;
  float spFrac = (gaugeMax > 0.1f) ? constrain(spVal / gaugeMax, 0.0f, 1.0f) : 0.0f;

  uint16_t trackBg = darkTheme ? 0x2945 : 0xD69A;
  display.fillRoundRect(12, 78, 216, 10, 5, trackBg);
  if (spFrac > 0.005f) {
    int fillW = constrain((int)lroundf(216.0f * spFrac), 10, 216);
    display.fillRoundRect(12, 78, fillW, 10, 5, spdBarCol);
  }

  // 3. Middle Split Twin Cards (y = 98..196, 108x98 each, R=20)
  // Left Card: Cadence RPM (Ride) OR Step Count + Stride Length (Walk / Run)
  display.fillRoundRect(8, 98, 108, 98, 20, cardBg);
  if (isFootSport()) {
    CustomIcon footIco = (sportMode == SPORT_WALK) ? CustomIcon::walkIconLarge : CustomIcon::runIconLarge;
    drawCustomIcon(display, 8 + (108 - 24) / 2, 106, accentCol, footIco, 24, 24);
    String stepStr = imu.isReady() ? formatCompactSteps(ride.stepCount) : String("--");
    int stSz = (textWidth(stepStr, 3) <= 96) ? 3 : 2;
    centeredLabel(8, 136, 108, stepStr, stSz, imu.isReady() ? fgCol : mutedCol);
    String strideStr = (imu.isReady() && ride.strideLengthM > 0.1f) ? (String(ride.strideLengthM, 2) + "m STRIDE") : String("-- STRIDE");
    centeredLabel(8, 174, 108, strideStr, 0, imu.isReady() ? accentCol : mutedCol);
  } else {
    bool cadLive = bleCadReady || (sensors.cadencePhysical && millis() - externalSensorMs < 5000);
    drawMaybeAnimatedSensorIcon(8 + (108 - 28) / 2, 106, accentCol, CustomIcon::cadenceCrankIcon, 28, 28);
    String cadStr = cadLive ? String(ride.cadenceRpm) : String("--");
    int cadSz = (textWidth(cadStr, 4) <= 96) ? 4 : 3;
    centeredLabel(8, (cadSz == 4) ? 138 : 142, 108, cadStr, cadSz, cadLive ? fgCol : mutedCol);
    centeredLabel(8, 174, 108, "RPM", 0, mutedCol);
  }

  // Right Card: Total Time + Distance (KM)
  display.fillRoundRect(124, 98, 108, 98, 20, cardBg);
  String durStr = durationText();
  int dSz = (textWidth(durStr, 2) <= 96) ? 2 : 1;
  centeredLabel(124, (dSz == 2) ? 109 : 112, 108, durStr, dSz, fgCol);
  centeredLabel(124, 130, 108, "TOTAL TIME", 0, mutedCol);
  String distStr = (rideStarted || activityPoints) ? String(ride.distanceKm, 2) : String("--");
  int distSz = (textWidth(distStr, 2) <= 96) ? 2 : 1;
  centeredLabel(124, (distSz == 2) ? 151 : 154, 108, distStr, distSz, accentCol);
  centeredLabel(124, 174, 108, "DIST (KM)", 0, accentCol);

  // 4. Floating Heart Rate Row (y = 204..246): AVG (Left) | Heart + Giant BPM (Center) | MAX (Right)
  int hrVal = bleHRReady ? bleHR : 0;
  bool hrAct = (bleHRReady && hrVal > 0);
  int zone = hrAct ? calcHrZone(hrVal) : 0;
  uint16_t hrFg = hrAct ? (darkTheme ? HR_ZONE_PALETTES[zone - 1].textDark : HR_ZONE_PALETTES[zone - 1].textLight) : mutedCol;

  label(12, 209, "AVG", 0, mutedCol);
  String avgHrStr = hrSamples ? String(hrSum / hrSamples) : String("--");
  label(12, 224, avgHrStr, 2, hrAct ? hrFg : mutedCol);

  label(228 - textWidth("MAX", 0), 209, "MAX", 0, mutedCol);
  String maxHrStr = hrSamples ? String(hrMax) : String("--");
  label(228 - textWidth(maxHrStr, 2), 224, maxHrStr, 2, hrAct ? hrFg : mutedCol);

  String hrStr = hrAct ? String(hrVal) : String("--");
  int hrNumW = textWidth(hrStr, 4);
  int hrBlockW = 30 + 6 + hrNumW;
  int hrStartX = 56 + max(0, (128 - hrBlockW) / 2);
  drawCustomIcon(display, hrStartX, 211, hrFg, CustomIcon::heartRateIcon, 30, 30);
  label(hrStartX + 36, 213, hrStr, 4, hrFg);

  // 5. Bottom 5-Zone Pill Strip (y = 254..282, h = 28, R = 7, spanning x = 8..232)
  const int barY = 254, barH = 28, gapPx = 5;
  int bx = 8;
  for (int z = 1; z <= 5; z++) {
    const HrZoneColors &zc = HR_ZONE_PALETTES[z - 1];
    bool isActive = hrAct && (z == zone);
    int bw = hrAct ? (isActive ? 80 : 31) : ((z == 3) ? 40 : 41);
    uint16_t pillFill = darkTheme ? zc.bgDark : zc.bgLight;
    if (isActive) {
      pillFill = darkTheme ? zc.textDark : zc.textLight;
    }
    int br = isActive ? (barH / 2) : 7;
    display.fillRoundRect(bx, barY, bw, barH, br, pillFill);
    if (isActive) {
      String zStr = "ZONE " + String(z);
      int zSz = (textWidth(zStr, 2) <= bw - 10) ? 2 : 1;
      // Use 0x0001 for black so label() doesn't treat 0x0000 as default color fallback (uiFg())
      uint16_t zTxtCol = darkTheme ? 0x0001 : 0xFFFF;
      centeredLabel(bx, barY + (barH - textFont(zSz).cap) / 2, bw, zStr, zSz, zTxtCol);
    }
    bx += bw + gapPx;
  }
}

static void drawMetricsScreen() {
  statusBar();
  uint16_t fgCol = uiFg();
  uint16_t mutedCol = uiMuted();
  uint16_t cardBg = darkTheme ? 0x18C3 : 0xDEFB;

  // Row 1 (y = 38, h = 54): Two 108x54 pills
  uint16_t spdBg = darkTheme ? 0x09A5 : 0xCFF7;
  uint16_t spdFg = darkTheme ? 0x475F : 0x0395;
  display.fillRoundRect(8, 38, 108, 54, 27, spdBg);
  String sp = speedAvailable() ? (isFootSport() ? paceText(ride.speedKmh) : String(ride.speedKmh, 1)) : (isFootSport() ? String("--:--") : String("--.-"));
  centeredLabel(8, 55, 108, sp, 3, spdFg);

  int hrVal = bleHRReady ? bleHR : 0;
  int zone = (bleHRReady && hrVal > 0) ? calcHrZone(hrVal) : 1;
  const HrZoneColors &zc = HR_ZONE_PALETTES[zone - 1];
  uint16_t hrPillBg, hrPillFg;
  if (bleHRReady && hrVal > 0) {
    hrPillBg = darkTheme ? zc.bgDark : zc.bgLight;
    hrPillFg = darkTheme ? zc.textDark : zc.textLight;
  } else {
    hrPillBg = darkTheme ? 0x18C3 : 0xDEFB;
    hrPillFg = mutedCol;
  }
  display.fillRoundRect(124, 38, 108, 54, 27, hrPillBg);
  String hrStr = (bleHRReady && hrVal > 0) ? String(hrVal) : "--";
  int hrTextW = textWidth(hrStr, 3);
  int hrBlockW = 30 + 6 + hrTextW;
  int hrStartX = 124 + (108 - hrBlockW) / 2;
  drawCustomIcon(display, hrStartX, 50, hrPillFg, CustomIcon::heartRateIcon, 30, 30);
  label(hrStartX + 36, 55, hrStr, 3, hrPillFg);

  // Row 2 (y = 102, h = 54): Calories Card (224x54) with Smooth High-Res Dial & Rounded Caps
  display.fillRoundRect(8, 102, 224, 54, 27, cardBg);
  const int calCx = 36, calCy = 129;
  const float calR = 19.5f;
  uint16_t ringBg = darkTheme ? 0x31A6 : 0xD69A;

  // Solid, continuous 360 deg track (0.5 deg steps, eliminating all segmentation)
  for (float d = 0.0f; d < 360.0f; d += 0.5f) {
    float a = radians(d);
    float ca = cosf(a), sa = sinf(a);
    for (int r = 18; r <= 21; r++) display.drawPixel(calCx + (int)lroundf(r * ca), calCy + (int)lroundf(r * sa), ringBg);
  }

  int tgtCal = max(100, cfg.targetCalories);
  float calRatio = constrain(calorieEstimate / (float)tgtCal, 0.0f, 1.0f);
  int calSweep = (int)(360.0f * calRatio);
  if (calSweep > 0) {
    // Round cap at top (-90 deg)
    display.fillCircle(calCx, calCy - 20, 2, ORANGE);

    // Continuous progress arc
    for (float d = -90.0f; d <= -90.0f + (float)calSweep; d += 0.5f) {
      float a = radians(d);
      float ca = cosf(a), sa = sinf(a);
      for (int r = 18; r <= 21; r++) display.drawPixel(calCx + (int)lroundf(r * ca), calCy + (int)lroundf(r * sa), ORANGE);
    }

    // Round cap at leading tip
    float tipA = radians(-90.0f + (float)calSweep);
    int tx = calCx + (int)lroundf(calR * cosf(tipA));
    int ty = calCy + (int)lroundf(calR * sinf(tipA));
    display.fillCircle(tx, ty, 2, ORANGE);
  }
  drawCustomIcon(display, 24, 117, ORANGE, CustomIcon::caloriesIcon, 24, 24);
  String calStr = (calorieSeconds > 0 ? String((int)calorieEstimate) : String("--")) + "/" + String(tgtCal);
  int calW = textWidth(calStr, 3);
  int calX = 8 + (224 - calW) / 2;
  label(calX, 119, calStr, 3, fgCol);
  label(220 - textWidth("KCAL", 1), 125, "KCAL", 1, mutedCol);

  // Row 3 (y = 166, h = 54): Two 108x54 pills
  display.fillRoundRect(8, 166, 108, 54, 27, cardBg);
  String distStr = (rideStarted || activityPoints ? String(ride.distanceKm, 2) : String("--"));
  centeredLabel(8, 183, 108, distStr, 3, fgCol);

  display.fillRoundRect(124, 166, 108, 54, 27, cardBg);
  if (isFootSport()) {
    String stepStr = imu.isReady() ? formatCompactSteps(ride.stepCount) : String("--");
    int stSize = (textWidth(stepStr, 3) <= 68) ? 3 : 2;
    int stW = textWidth(stepStr, stSize);
    int iconSz = (sportMode == SPORT_WALK) ? 24 : 26;
    uint16_t iconCol = imu.isReady() ? sportAccentCol() : mutedCol;
    CustomIcon stIcon = (sportMode == SPORT_WALK) ? CustomIcon::walkIconLarge : CustomIcon::runIconLarge;
    int stBlockW = iconSz + 6 + stW;
    int stStartX = 124 + (108 - stBlockW) / 2;
    drawCustomIcon(display, stStartX, 193 - iconSz / 2, iconCol, stIcon, iconSz, iconSz);
    label(stStartX + iconSz + 6, 166 + (54 - textFont(stSize).cap) / 2, stepStr, stSize, imu.isReady() ? fgCol : mutedCol);
  } else {
    bool pwrOk = blePowerReady || virtualPowerActive;
    String pwrStr = pwrOk ? String(ride.powerW) : "--";
    int pwrTextW = textWidth(pwrStr, 3);
    int pwrBlockW = 30 + 6 + pwrTextW;
    int pwrStartX = 124 + (108 - pwrBlockW) / 2;
    drawCustomIcon(display, pwrStartX, 178, pwrOk ? (darkTheme ? 0xFEE0 : 0xB460) : mutedCol, CustomIcon::powerIcon, 30, 30);
    label(pwrStartX + 36, 183, pwrStr, 3, pwrOk ? fgCol : mutedCol);
  }

  // Row 4 (y = 230, h = 54): 224x54 pill with Sport icon + Duration
  display.fillRoundRect(8, 230, 224, 54, 27, cardBg);
  String durStr = durationText();
  int durTextW = textWidth(durStr, 3);
  int durBlockW = 30 + 10 + durTextW;
  int durStartX = 8 + (224 - durBlockW) / 2;
  drawCustomIcon(display, durStartX, 242, sportAccentCol(), currentSportIcon(), 30, 30);
  label(durStartX + 40, 247, durStr, 3, fgCol);
}

static const float zoomRadiusKm[] = {0, 4.0f, 1.5f, 0.5f, 0.2f, 0.08f};
static void drawMapScreen() {
  statusBar();

  // Outer Map Viewport Card (Frame 30)
  const int cardX = 8, cardY = 30, cardW = 224, cardH = 190, cardR = 20;
  const uint16_t terrainBg = darkTheme ? 0x18E3 : 0xE71B;
  const uint16_t mapBorder = darkTheme ? 0x2945 : 0xC618;
  display.fillRoundRect(cardX, cardY, cardW, cardH, cardR, terrainBg);
  display.drawRoundRect(cardX, cardY, cardW, cardH, cardR, mapBorder);

  // Clipping bounds inside the card
  const int clipX1 = cardX + 2;
  const int clipY1 = cardY + 2;
  const int clipX2 = cardX + cardW - 3;
  const int clipY2 = cardY + cardH - 3;

  // Center pin location on display
  const int cardCenterX = 120, cardCenterY = 125;

  bool hasGpsCenter = (ride.gpsFixed && isfinite(ride.lat) && isfinite(ride.lon) && ride.lat != 0.0);
  if (!hasGpsCenter && routeLen <= 0) {
    centeredLabel(cardX, cardY + cardH / 2 - 14, cardW, "NO GPS FIX", 2, uiFg());
    centeredLabel(cardX, cardY + cardH / 2 + 10, cardW, "Waiting for satellites", 1, uiMuted());
    uint16_t spdBg = darkTheme ? 0x09A5 : 0xCFF7;
    uint16_t spdFg = darkTheme ? 0x475F : 0x0395;
    display.fillRoundRect(8, 230, 108, 54, 27, spdBg);
    float curSpeed = speedAvailable() ? ride.speedKmh : 0.0f;
    String sp = speedAvailable() ? (isFootSport() ? paceText(curSpeed) : String(curSpeed, 1)) : (isFootSport() ? String("--:--") : String("--.-"));
    centeredLabel(8, 247, 108, sp, 3, spdFg);
    display.fillRoundRect(124, 230, 108, 54, 27, darkTheme ? 0x18C3 : 0xDEFB);
    String distStr = (rideStarted || activityPoints ? String(ride.distanceKm, 2) : String("--"));
    centeredLabel(124, 247, 108, distStr, 3, uiFg());
    return;
  }
  double centerLat = hasGpsCenter ? ((fabs(preciseLat) > 0.0001) ? preciseLat : (double)ride.lat) : (double)route[0].lat;
  double centerLon = hasGpsCenter ? ((fabs(preciseLon) > 0.0001) ? preciseLon : (double)ride.lon) : (double)route[0].lon;

  // Fixed Zoom 0.85 for crisp street detail
  const float scale = 0.85f;
  float rotHeading = activityMapNorthUp ? 0.0f : s_fusedHeading;

  // Shared AABB-culled, LRU-cached vector tile renderer (no duplicate tile loop)
  renderMapTiles(clipX1, clipY1, clipX2, clipY2, cardCenterX, cardCenterY, centerLat, centerLon, scale, rotHeading);

  double latRad = centerLat * (PI / 180.0);
  double degLatToPx = 111320.0 * (double)scale;
  double degLonToPx = 111320.0 * cos(latRad) * (double)scale;
  float rad = radians(rotHeading);
  float cosA = cosf(rad);
  float sinA = sinf(rad);
  uint16_t* fb = display.getBuffer();

  // Fast local-meter Lat/Lon to pixel projection helper (zero per-vertex trig)
  auto projectLatLonF = [&](double pLat, double pLon, float &outX, float &outY) {
    float unrotX = (float)((pLon - centerLon) * degLonToPx);
    float unrotY = -(float)((pLat - centerLat) * degLatToPx);
    outX = (float)cardCenterX + unrotX * cosA + unrotY * sinA;
    outY = (float)cardCenterY - unrotX * sinA + unrotY * cosA;
  };

  const uint16_t stravaOrange = 0xFA40; // Vibrant Strava Orange (#FC5200)
  bool isNavigating = (nav.hasDestination || routeLen > 1);

  if (isNavigating && routeLen > 1) {
    float sx0, sy0;
    projectLatLonF(route[0].lat, route[0].lon, sx0, sy0);
    for (int i = 1; i < routeLen; i++) {
      float sx1, sy1;
      projectLatLonF(route[i].lat, route[i].lon, sx1, sy1);
      bool keepNode = (i == routeLen - 1) || (i == nav.routeIndex) || i == nav.routeIndex+1;
      if (!keepNode) {
        float ddx = sx1 - sx0, ddy = sy1 - sy0;
        if ((ddx * ddx + ddy * ddy) < 4.0f) continue;
      }
      uint16_t segCol = (i <= nav.routeIndex) ? 0xFA40 : 0x05BF;
      mapRenderLineAA(sx0, sy0, sx1, sy1, segCol, 3, clipX1, clipY1, clipX2, clipY2, fb);
      if(i==nav.routeIndex+1){
        float t=AsyncNavRouting::instance().segmentFraction();
        if(t>0)mapRenderLineAA(sx0,sy0,sx0+t*(sx1-sx0),sy0+t*(sy1-sy0),0xFA40,3,clipX1,clipY1,clipX2,clipY2,fb);
      }
      sx0 = sx1;
      sy0 = sy1;
    }
  } else {
    // If NOT navigating: livestream recorded breadcrumbs behind rider in Strava Orange (#FC5200)
    if (trackLen > 0 && track) {
      float tx0, ty0;
      projectLatLonF(track[0].lat, track[0].lon, tx0, ty0);
      for (int i = 1; i < trackLen; i++) {
        float tx1, ty1;
        projectLatLonF(track[i].lat, track[i].lon, tx1, ty1);
        if (fabsf(tx1 - tx0) >= 2.0f || fabsf(ty1 - ty0) >= 2.0f || i == trackLen - 1) {
          mapRenderLineAA(tx0, ty0, tx1, ty1, stravaOrange, 3, clipX1, clipY1, clipX2, clipY2, fb);
          tx0 = tx1;
          ty0 = ty1;
        }
      }
      if (hasGpsCenter) {
        float cx1, cy1;
        projectLatLonF(centerLat, centerLon, cx1, cy1);
        mapRenderLineAA(tx0, ty0, cx1, cy1, stravaOrange, 3, clipX1, clipY1, clipX2, clipY2, fb);
      }
    }
  }

  // Keep saved places above the trail and below the route endpoints and rider.
  const bool hasFinish = routeLen > 1;
  drawSavedPlaceMarkers(clipX1, clipY1, clipX2, clipY2, hasFinish,
                        hasFinish ? route[routeLen - 1].lat : 0.0,
                        hasFinish ? route[routeLen - 1].lon : 0.0, projectLatLonF);
  if (hasFinish) {
    float sxF, syF, exF, eyF;
    projectLatLonF(route[0].lat, route[0].lon, sxF, syF);
    projectLatLonF(route[routeLen - 1].lat, route[routeLen - 1].lon, exF, eyF);
    int sx = (int)lroundf(sxF), sy = (int)lroundf(syF);
    int ex = (int)lroundf(exF), ey = (int)lroundf(eyF);
    if (sx >= clipX1 - 10 && sx <= clipX2 + 10 && sy >= clipY1 - 10 && sy <= clipY2 + 10) drawStartNodeIcon(display, sx - 10, sy - 10);
    if (ex >= clipX1 - 10 && ex <= clipX2 + 10 && ey >= clipY1 - 10 && ey <= clipY2 + 10) drawFinishNodeIcon(display, ex - 10, ey - 10);
  }

  // Center Navigation Marker (Frame 8 & SVG: 36x36 Blue Circle with Crisp White Heading Chevron)
  // In Course-Up mode (default): marker always renders straight UP (0.0f), while map below counter-rotates.
  // In North-Up mode: map is locked to North (rotHeading = 0.0f), and marker rotates to s_fusedHeading.
  float markerHeading = activityMapNorthUp ? s_fusedHeading : 0.0f;
  drawMapHeadingMarker(display, cardCenterX, cardCenterY, markerHeading);

  // Top-Right Floating Compass Coin (Frame 8)
  // In Course-Up mode: needle points to real Earth North (360 - s_fusedHeading).
  // In North-Up mode: compass needle locks straight UP to North (0.0f).
  float compassH = activityMapNorthUp ? 0.0f : fmodf(360.0f - s_fusedHeading + 360.0f, 360.0f);
  drawCompassCoin(display, 202, 54, compassH);

  // Erase any vector bleeding at the 4 rounded card corners (R=20)
  for (int dy = 0; dy < 20; dy++) {
    for (int dx = 0; dx < 20; dx++) {
      if ((19 - dx) * (19 - dx) + (19 - dy) * (19 - dy) > 400) {
        display.drawPixel(cardX + dx, cardY + dy, uiBg());
        display.drawPixel(cardX + cardW - 1 - dx, cardY + dy, uiBg());
        display.drawPixel(cardX + dx, cardY + cardH - 1 - dy, uiBg());
        display.drawPixel(cardX + cardW - 1 - dx, cardY + cardH - 1 - dy, uiBg());
      }
    }
  }

  // Re-stroke map border around viewport card
  display.drawRoundRect(cardX, cardY, cardW, cardH, cardR, mapBorder);

  // Turn-By-Turn Navigation HUD Overlay
  if (AsyncNavRouting::instance().isNavigating() || AsyncNavRouting::instance().isFetchingRoute()) {
    AsyncNavRouting::instance().renderTbtHud(display, cardX + 6, cardY + 6, cardW - 12, 30);
  }

  // Bottom Split HUD (Frame 30: SPEED & DISTANCE dual pills at y = 230..284)
  // Left Pill: SPEED (Dark cyan background, cyan text)
  uint16_t spdBg = darkTheme ? 0x09A5 : 0xCFF7;
  uint16_t spdFg = darkTheme ? 0x475F : 0x0395;
  display.fillRoundRect(8, 230, 108, 54, 27, spdBg);
  float curSpeed = speedAvailable() ? ride.speedKmh : 0.0f;
  if (curSpeed < 0.1f) curSpeed = 0.0f;
  String sp = speedAvailable() ? (isFootSport() ? paceText(curSpeed) : String(curSpeed, 1)) : (isFootSport() ? String("--:--") : String("--.-"));
  centeredLabel(8, 247, 108, sp, 3, spdFg);

  // Right Pill: DISTANCE (Dark card background, white text)
  display.fillRoundRect(124, 230, 108, 54, 27, darkTheme ? 0x18C3 : 0xDEFB);
  String distStr = (rideStarted || activityPoints ? String(ride.distanceKm, 2) : String("--"));
  centeredLabel(124, 247, 108, distStr, 3, uiFg());
}

static void drawEndConfirmScreen() {
  statusBar();
  uint16_t fgCol = uiFg();
  uint16_t cardBg = darkTheme ? 0x18C3 : 0xDEFB;

  if (activityShortDiscardConfirm) {
    // Warning Disc (Orange)
    display.fillCircle(120, 56, 22, ORANGE);
    display.fillRect(118, 44, 4, 15, 0xFFFF);
    display.fillCircle(120, 65, 2, 0xFFFF);

    centeredLabel(8, 88, 224, "Seems like you", 2, fgCol);
    centeredLabel(8, 110, 224, "weren't moving!", 2, fgCol);
    int distM = (int)lroundf(ride.distanceKm * 1000.0f);
    String subStr = String(distM) + "m recorded  |  < 200m";
    centeredLabel(8, 138, 224, subStr, 1, ORANGE);

    // Button 1: Save anyways (Teal capsule)
    display.fillRoundRect(8, 166, 224, 54, 27, 0x0CD5);
    centeredLabel(8, 184, 224, "Save anyways", 2, 0xFFFF);

    // Button 2: Dont Save (Red capsule)
    display.fillRoundRect(8, 230, 224, 54, 27, 0xF800);
    centeredLabel(8, 248, 224, "Dont Save", 2, 0xFFFF);
    return;
  }

  // Prominent Red Stop / Warning Badge Disc
  display.fillCircle(120, 64, 24, 0xF800);
  display.fillRect(118, 50, 4, 18, 0xFFFF);
  display.fillCircle(120, 74, 2, 0xFFFF);

  // Large Bold Title
  centeredLabel(8, 98, 224, (sportMode == SPORT_WALK ? "END WALK?" : ((sportMode == SPORT_RUN) ? "END RUN?" : "END RIDE?")), 3, fgCol);

  // Activity Summary Metrics Subtitle
  String summaryStr = durationText() + "  |  " + (rideStarted || activityPoints ? String(ride.distanceKm, 2) + " KM" : "0.00 KM");
  centeredLabel(8, 130, 224, summaryStr, 1, sportAccentCol());

  // Big Capsule Button 1: Save & Finish (Solid Red, 224x54, R=27)
  display.fillRoundRect(8, 166, 224, 54, 27, 0xF800);
  centeredLabel(8, 184, 224, "Save & Finish", 2, 0xFFFF);

  // Big Capsule Button 2: Resume Activity (Card Bg, 224x54, R=27)
  display.fillRoundRect(8, 230, 224, 54, 27, cardBg);
  centeredLabel(8, 248, 224, "Resume Activity", 2, fgCol);
}

static void drawActivityControlsScreen() {
  if (activityEndConfirm) {
    drawEndConfirmScreen();
    return;
  }
  statusBar();
  uint16_t fgCol = uiFg();
  uint16_t mutedCol = uiMuted();
  uint16_t cardBg = darkTheme ? 0x18C3 : 0xDEFB;

  // Row 1 (y = 38, h = 54): 224x54 pill with Sport icon + Duration
  display.fillRoundRect(8, 38, 224, 54, 27, cardBg);
  String durStr = durationText();
  int durTextW = textWidth(durStr, 3);
  int durBlockW = 30 + 10 + durTextW;
  int durStartX = 8 + (224 - durBlockW) / 2;
  drawCustomIcon(display, durStartX, 50, sportAccentCol(), currentSportIcon(), 30, 30);
  label(durStartX + 40, 55, durStr, 3, fgCol);

  // Row 2 (y = 102, h = 54): Auto Pause Activity toggle
  int ctrlSubYOff = (54 - textFont(0).cap) / 2;
  display.fillRoundRect(8, 102, 224, 54, 27, cardBg);
  label(24, 102 + ctrlSubYOff, "Auto Pause Activity", 0, fgCol);
  drawToggleSwitch(168, 129, autoPauseEnabled);

  // Row 3 (y = 166, h = 54): Pause / Resume Ride card (unified theme-matched pill)
  display.fillRoundRect(8, 166, 224, 54, 27, cardBg);
  const char* pauseLabel = ridePaused ? ((sportMode == SPORT_WALK) ? "Resume Walk" : ((sportMode == SPORT_RUN) ? "Resume Run" : "Resume Ride")) : ((sportMode == SPORT_WALK) ? "Pause Walk" : ((sportMode == SPORT_RUN) ? "Pause Run" : "Pause Ride"));
  label(24, 166 + ctrlSubYOff, pauseLabel, 0, fgCol);
  uint16_t ppBtnBg = darkTheme ? 0x2945 : 0xFFFF;
  uint16_t ppBtnRing = darkTheme ? 0x4A69 : 0xCE59;
  uint16_t pauseGlyphCol = darkTheme ? 0xF945 : 0xD800;
  uint16_t playGlyphCol = darkTheme ? 0x2FE8 : 0x0520;
  display.fillCircle(198, 193, 17, ppBtnBg);
  display.drawCircle(198, 193, 17, ppBtnRing);
  if (!ridePaused) {
    display.fillRect(193, 186, 3, 14, pauseGlyphCol);
    display.fillRect(199, 186, 3, 14, pauseGlyphCol);
  } else {
    display.fillTriangle(195, 186, 195, 200, 204, 193, playGlyphCol);
  }

  // Row 4 (y = 230, h = 54): REVERSE SLIDER "Swipe to end" (Exact mirror of Home Page slider)
  display.fillRoundRect(8, 230, 224, 54, 27, cardBg);
  int textW = textWidth("Swipe to end", 0);
  int trackStartX = 8 + (116 - textW) / 2;
  label(trackStartX, 230 + ctrlSubYOff, "Swipe to end", 0, mutedCol);

  int pillX = 124 + controlSliderOffset;
  display.fillRoundRect(pillX, 230, 108, 54, 27, 0xF800);
  drawCustomIconFlippedH(display, pillX + 27, 230 + 20, 0xFFFF, CustomIcon::goNextIcon, 14, 14);
  drawCustomIcon(display, pillX + 53, 230 + 13, 0xFFFF, currentSportIcon(), 28, 28);


}

static void drawManualResumePromptScreen() {
  statusBar();
  uint16_t cardBg = darkTheme ? 0x18C3 : 0xDEFB;

  // Upper Card: 224x164, R = 24 (y = 34..198)
  display.fillRoundRect(8, 34, 224, 164, 24, cardBg);

  // Big Disc with Sport Icon: center (120, 74), r = 26
  display.fillCircle(120, 74, 26, darkTheme ? 0x2A65 : 0xCE79);
  drawCustomIcon(display, 120 - 15, 74 - 15, 0xFA40, currentSportIcon(), 30, 30);

  // Centered Confirmation Text
  centeredLabel(8, 108, 224, "You seem to have", 2, uiFg());
  centeredLabel(8, 128, 224, "resumed your activity", 2, uiFg());

  int secLeft = max(0, 10 - (int)((millis() - s_manualResumePromptStartMs) / 1000UL));
  String timerStr = "Auto-dismiss in " + String(secLeft) + "s";
  centeredLabel(8, 156, 224, timerStr, 1, uiMuted());

  // Two Big Minimal Rounded Buttons
  // Button 1: "RESUME NOW" (y = 206..254, h = 48, R = 24)
  display.fillRoundRect(12, 206, 216, 48, 24, 0x0CD5); // Vibrant TEAL
  centeredLabel(12, 222, 216, "RESUME NOW", 2, 0xFFFF);

  // Button 2: "KEEP PAUSED" (y = 262..310, h = 48, R = 24)
  display.fillRoundRect(12, 262, 216, 48, 24, cardBg);
  display.drawRoundRect(12, 262, 216, 48, 24, darkTheme ? 0x2945 : 0xB596);
  centeredLabel(12, 278, 216, "KEEP PAUSED", 2, uiFg());
}

static void drawAutoPauseScreen() {
  statusBar();
  uint16_t cardBg = darkTheme ? 0x18C3 : 0xDEFB;

  // Upper Card: 224x182, R = 24 (y = 34..216)
  display.fillRoundRect(8, 34, 224, 182, 24, cardBg);

  // Big White Circle Disc: center (120, 106), r = 30
  display.fillCircle(120, 106, 30, 0xFFFF);
  display.fillRect(111, 94, 6, 24, 0xF800);
  display.fillRect(123, 94, 6, 24, 0xF800);

  // Centered label "Auto paused"
  centeredLabel(8, 160, 224, "Auto paused", 3, uiFg());

  // Lower Green Pill: 224x54, R = 27 (y = 228..282)
  uint16_t greenBg = darkTheme ? 0x3CE0 : 0x2CE0;
  display.fillRoundRect(8, 228, 224, 54, 27, greenBg);
  String ovrStr = "Override";
  int ovrTextW = textWidth(ovrStr, 3);
  int ovrBlockW = 30 + 10 + ovrTextW;
  int ovrStartX = 8 + (224 - ovrBlockW) / 2;
  drawCustomIcon(display, ovrStartX, 240, 0xFFFF, currentSportIcon(), 30, 30);
  label(ovrStartX + 40, 245, ovrStr, 3, 0xFFFF);
}

static void drawSplash() {
 display.showBrandLogo();
 delay(1800);
}

static void handleBannerJpg() {
  server.sendHeader("Cache-Control", "public, max-age=86400");
  server.send_P(200, "image/jpeg", (const char*)WEB_BANNER_JPG, WEB_BANNER_JPG_LEN);
}

static void handleRoot() {
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/html", "");
  server.sendContent_P(PSTR("<!doctype html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'><title>SpeedTracer</title><style>"));
  server.sendContent_P(WEB_COMMON_CSS);
  server.sendContent_P(PSTR("</style></head><body><div class='wrap'><div class='banner-card'><img src='/banner.jpg' alt='SpeedTracer'></div>"));
  server.sendContent_P(PSTR("<div class='stat-grid'>"
    "<div class='stat'><div class='k'>Speed</div><div class='v' id='stSpd'>--</div></div>"
    "<div class='stat'><div class='k'>GPS Sats</div><div class='v' id='stSat'>--</div></div>"
    "<div class='stat'><div class='k'>Battery</div><div class='v' id='stBat'>--</div></div>"
    "</div>"));
  server.sendContent_P(PSTR("<div class='pill-row'><a class='btn btn-full btn-orange' href='/activities'>"));
  server.sendContent_P(SVG_DOWNLOAD);
  server.sendContent_P(PSTR(" Export Activities (.FIT / .GPX)</a></div>"));

  // 1. Navigation & Route Card
  server.sendContent_P(PSTR("<div class='card'><div class='card-h'><div class='card-ht'>"));
  server.sendContent_P(SVG_PIN);
  server.sendContent_P(PSTR("<span>Navigation &amp; Route</span></div><span class='status-tag' id='navTag'>Ready</span></div>"
    "<label class='lbl'>Google Maps Link or Coordinates</label>"
    "<input id='navIn' placeholder='Paste Maps link or lat, lon' oninput='previewNav()'>"
    "<p class='mut' id='navMsg'>Paste a Google Maps share URL or lat, lon.</p>"
    "<button class='btn btn-full btn-orange' onclick='goNav()'>"));
  server.sendContent_P(SVG_NAV);
  server.sendContent_P(PSTR(" Navigate</button><div class='sep'></div>"
    "<input type='file' id='route' accept='.json,application/json' hidden onchange=\"rfLbl.textContent=this.files[0]?this.files[0].name:'Choose Route JSON...'\">"
    "<label for='route' class='btn btn-full btn-ghost' style='margin-bottom:8px'>"));
  server.sendContent_P(SVG_ROUTE);
  server.sendContent_P(PSTR(" <span id='rfLbl'>Choose Route JSON...</span></label>"
    "<button class='btn btn-full btn-ghost' onclick='upload()'>"));
  server.sendContent_P(SVG_UPLOAD);
  server.sendContent_P(PSTR(" Upload Route JSON</button>"
    "<div class='actions' style='margin-top:8px'><a class='btn btn-ghost' href='/export'>"));
  server.sendContent_P(SVG_ROUTE);
  server.sendContent_P(PSTR(" Live GPX</a><a class='btn btn-ghost' href='/log'>"));
  server.sendContent_P(SVG_DOWNLOAD);
  server.sendContent_P(PSTR(" Ride CSV</a></div></div>"));

  // 2. Strava Auth Card
  server.sendContent_P(PSTR("<div class='card'><div class='card-h'><div class='card-ht'>"));
  server.sendContent_P(SVG_STRAVA);
  server.sendContent_P(PSTR("<span>Strava Auth</span></div><span class='status-tag' id='strTag'>--</span></div>"
    "<label class='lbl'>Client ID</label><input id='strId' placeholder='e.g. 123456' autocomplete='off'>"
    "<label class='lbl'>Client Secret</label><input id='strSec' type='password' placeholder='Enter Client Secret' autocomplete='off'>"
    "<label class='lbl'>Refresh Token</label><input id='strTok' type='password' placeholder='Enter Refresh Token' autocomplete='off'>"
    "<label class='chk'><span>Auto-Sync Activity on Save</span><input type='checkbox' id='strAuto'></label>"
    "<p class='mut' id='strMsg'>OAuth token refreshes automatically on upload.</p>"
    "<button class='btn btn-full btn-orange' onclick='saveStrava()'>"));
  server.sendContent_P(SVG_SAVE);
  server.sendContent_P(PSTR(" Save Strava Auth</button></div>"));

  // 3. GPS Assist (AssistNow) Card
  server.sendContent_P(PSTR("<div class='card'><div class='card-h'><div class='card-ht'>"));
  server.sendContent_P(SVG_SAT);
  server.sendContent_P(PSTR("<span>GPS Assist</span></div><span class='status-tag' id='astTag'>--</span></div>"
    "<label class='lbl'>Thingstream ZTP Token</label><input id='ztpTok' placeholder='UUID from portal.thingstream.io' autocomplete='off'>"
    "<label class='lbl'>Chipcode (Optional &mdash; Auto via ZTP)</label><input id='ztpCc' placeholder='Leave blank for auto ZTP' autocomplete='off'>"
    "<label class='lbl'>Orbit Horizon</label><div class='seg'>"
    "<button type='button' class='btn btn-ghost' id='hd1' onclick='setHor(1)'>1 Day</button>"
    "<button type='button' class='btn btn-ghost' id='hd3' onclick='setHor(3)'>3 Days</button>"
    "<button type='button' class='btn btn-ghost' id='hd7' onclick='setHor(7)'>7 Days</button></div>"
    "<label class='chk'><span>Auto-Sync on Wi-Fi</span><input type='checkbox' id='astAuto'></label>"
    "<p class='mut' id='astMsg'>7-day offline satellite orbits for instant GPS lock.</p>"
    "<div class='actions'><button class='btn btn-blue' onclick='saveAssist(false)'>"));
  server.sendContent_P(SVG_SAVE);
  server.sendContent_P(PSTR(" Save Token</button><button class='btn btn-ghost' onclick='saveAssist(true)'>"));
  server.sendContent_P(SVG_SYNC);
  server.sendContent_P(PSTR(" Sync Orbits</button></div></div>"));

  // 4. BLE Sensors Card
  server.sendContent_P(PSTR("<div class='card'><div class='card-h'><div class='card-ht'>"));
  server.sendContent_P(SVG_BT);
  server.sendContent_P(PSTR("<span>BLE Sensors</span></div><span class='status-tag' id='bleTag'>Ready</span></div>"
    "<p class='mut' id='bleMsg'>Heart rate, cadence, and power meters.</p>"
    "<button class='btn btn-full btn-blue' onclick=\"bleAction('scan')\">"));
  server.sendContent_P(SVG_BT);
  server.sendContent_P(PSTR(" Scan for BLE Sensors</button>"
    "<div id='bleList' style='margin-top:8px'></div></div>"));

  // 5. Clock & Time Sync Card
  server.sendContent_P(PSTR("<div class='card'><div class='card-h'><div class='card-ht'>"));
  server.sendContent_P(SVG_CLOCK);
  server.sendContent_P(PSTR("<span>Clock &amp; Time Sync</span></div></div>"
    "<p class='mut' id='clockMsg'>Syncs your phone clock to device RTC.</p>"
    "<button class='btn btn-full btn-ghost' onclick='syncClock()'>"));
  server.sendContent_P(SVG_SYNC);
  server.sendContent_P(PSTR(" Sync Time Now</button></div>"));

  // 6. Bike & Rider Config Card
  server.sendContent_P(PSTR("<div class='card'><div class='card-h'><div class='card-ht'>"));
  server.sendContent_P(SVG_TUNE);
  server.sendContent_P(PSTR("<span>Bike &amp; Rider Config</span></div></div>"
    "<textarea id='conf' rows='3'>{\"gearRatio\":2.94,\"wheelCircumM\":2.096,\"mass\":75,\"targetDistanceKm\":50,\"vo2maxManual\":0}</textarea>"
    "<button class='btn btn-full btn-ghost' onclick='saveCfg()'>"));
  server.sendContent_P(SVG_SAVE);
  server.sendContent_P(PSTR(" Save Config</button></div>"
    "<pre id='out'>Loading telemetry...</pre></div>"));

  // Dynamic button SVG templates + Portal Script
  server.sendContent_P(PSTR("<script>"
    "const IC_CHK=\"<svg class='ico' viewBox='0 -960 960 960' fill='currentColor'><path d='m378-332 363-363q9-9 21-9t22 9q9 9 9 21t-9 22L399-267q-9 9-21 9t-21-9L175-449q-9-9-9-21t9-22q9-9 22-9t21 9l160 160Z'/></svg>\";"
    "const IC_DEL=\"<svg class='ico' viewBox='0 -960 960 960' fill='currentColor'><path d='M280-120q-33 0-56.5-23.5T200-200v-520q-17 0-28.5-11.5T160-760q0-17 11.5-28.5T200-800h160q0-17 11.5-28.5T400-840h160q17 0 28.5 11.5T600-800h160q17 0 28.5 11.5T800-760q0 17-11.5 28.5T760-720v520q0 33-23.5 56.5T680-120H280Zm400-600H280v520h400v-520ZM360-280h80v-360h-80v360Zm160 0h80v-360h-80v360Z'/></svg>\";"
    "let astDays=7;"
    "function setHor(d){astDays=d;[1,3,7].forEach(x=>{let b=document.getElementById('hd'+x);if(b)b.className='btn '+(x===d?'btn-sel':'btn-ghost')});}"
    "function parseMapsText(s){if(!s)return null;s=decodeURIComponent(s.trim());"
    "let m=s.match(/!3d([-+]?\\d+(?:\\.\\d+)?)!4d([-+]?\\d+(?:\\.\\d+)?)/)||"
    "s.match(/@([-+]?\\d+(?:\\.\\d+)?),\\s*([-+]?\\d+(?:\\.\\d+)?)/)||"
    "s.match(/[?&](?:q|ll|query|destination|center)=([-+]?\\d+(?:\\.\\d+)?)[,+ ]+([-+]?\\d+(?:\\.\\d+)?)/)||"
    "s.match(/\\/search\\/([-+]?\\d+(?:\\.\\d+)?)[,+ ]+([-+]?\\d+(?:\\.\\d+)?)/)||"
    "s.match(/geo:([-+]?\\d+(?:\\.\\d+)?),\\s*([-+]?\\d+(?:\\.\\d+)?)/)||"
    "s.match(/^\\s*([-+]?\\d+(?:\\.\\d+)?)[,\\s]+([-+]?\\d+(?:\\.\\d+)?)\\s*$/);"
    "if(!m)return null;let la=parseFloat(m[1]),lo=parseFloat(m[2]);"
    "if(!Number.isFinite(la)||!Number.isFinite(lo)||Math.abs(la)>90||Math.abs(lo)>180||(la===0&&lo===0))return null;"
    "return{lat:la,lon:lo};}"
    "function previewNav(){let v=navIn.value.trim(),p=parseMapsText(v);"
    "if(p){navMsg.textContent='Coords: '+p.lat.toFixed(6)+', '+p.lon.toFixed(6);navTag.textContent='Decoded';navTag.className='status-tag tag-ok';}"
    "else if(/maps\\.app\\.goo\\.gl|goo\\.gl\\/maps|g\\.co\\//i.test(v)){navMsg.textContent='Short link detected — device will resolve on Navigate';navTag.textContent='Short URL';navTag.className='status-tag tag-warn';}"
    "else{navMsg.textContent='Paste a Google Maps share URL or lat, lon.';navTag.textContent='Ready';navTag.className='status-tag';}}"
    "async function goNav(){let v=navIn.value.trim();if(!v){navMsg.textContent='Enter link or lat, lon first.';return;}"
    "let p=parseMapsText(v);navMsg.textContent=p?'Launching Maps...':'Resolving Maps link...';"
    "let payload=p?{lat:p.lat,lon:p.lon,openMaps:true}:{url:v,openMaps:true};"
    "try{let r=await fetch('/nav',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(payload)});"
    "let tx=await r.text();try{let j=JSON.parse(tx);navMsg.textContent='Navigating to '+Number(j.lat).toFixed(5)+', '+Number(j.lon).toFixed(5)+' ('+j.status+')';navTag.textContent='Active';navTag.className='status-tag tag-ok';}catch(_){navMsg.textContent=tx;}}catch(e){navMsg.textContent='Navigation request failed.'}}"
    "async function loadStrava(){try{let d=await(await fetch('/strava-auth')).json();"
    "strId.value=d.clientId||'';"
    "strSec.placeholder=d.secretSet?'Saved (leave blank to keep)':'Enter Client Secret';"
    "strTok.placeholder=d.refreshSet?'Saved (leave blank to keep)':'Enter Refresh Token';"
    "strAuto.checked=!!d.autoSync;"
    "strTag.textContent=d.configured?'Configured':'Not Set';strTag.className='status-tag '+(d.configured?'tag-ok':'tag-warn');}catch(e){}}"
    "async function saveStrava(){let body={clientId:strId.value.trim(),autoSync:strAuto.checked};"
    "if(strSec.value.trim())body.clientSecret=strSec.value.trim();"
    "if(strTok.value.trim())body.refreshToken=strTok.value.trim();"
    "try{let r=await fetch('/strava-auth',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)});"
    "strMsg.textContent=await r.text();strSec.value='';strTok.value='';loadStrava();}catch(e){strMsg.textContent='Save failed.';}}"
    "async function loadAssist(){try{let d=await(await fetch('/assist')).json();"
    "ztpTok.value=d.ztpToken||'';ztpCc.value=d.chipcode||'';astAuto.checked=!!d.autoSync;"
    "setHor(d.orbitDays||7);"
    "astTag.textContent=(d.downloads||0)+'/'+(d.maxDownloads||300);"
    "astTag.className='status-tag '+(d.hasCache||d.provisioned?'tag-ok':(d.configured?'tag-warn':''));"
    "if(d.status)astMsg.textContent=d.status;}catch(e){}}"
    "async function saveAssist(syncNow){let body={ztpToken:ztpTok.value.trim(),chipcode:ztpCc.value.trim(),orbitDays:astDays,autoSync:astAuto.checked,action:syncNow?'sync':'save'};"
    "try{let r=await fetch('/assist',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)});"
    "astMsg.textContent=await r.text();setTimeout(loadAssist,600);}catch(e){astMsg.textContent='Assist request failed.';}}"
    "async function syncClock(){try{let r=await fetch('/time',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({epoch:Math.floor(Date.now()/1000)})});clockMsg.textContent=await r.text()}catch(e){clockMsg.textContent='Sync failed.'}}syncClock();"
    "async function bleAction(a,i=-1){let r=await fetch('/ble',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({action:a,index:i})});bleMsg.textContent=await r.text()}"
    "async function bleRefresh(){try{let d=await(await fetch('/ble')).json();bleList.replaceChildren();if(d.result)bleMsg.textContent=d.result;"
    "bleTag.textContent=d.ready?(d.busy?'Scanning':'Ready'):'Offline';bleTag.className='status-tag '+(d.ready?'tag-ok':'tag-warn');"
    "for(let x of (d.found||[])){let b=document.createElement('button');b.className='btn btn-full btn-ghost';b.style.marginBottom='6px';b.textContent='Connect '+x.name;b.onclick=()=>bleAction('connect',x.index);bleList.append(b)}"
    "for(let x of (d.saved||[])){if(!x.address)continue;let row=document.createElement('div');row.className='actions';row.style.marginBottom='6px';row.style.alignItems='center';"
    "let lbl=document.createElement('span');lbl.className='mut';lbl.style.flex='1';lbl.textContent=x.name+' ('+(x.connected?'Connected':x.status)+')';"
    "let b=document.createElement('button');b.className='btn btn-ghost';b.style.flex='0 0 auto';b.innerHTML=IC_DEL+' Forget';b.onclick=()=>bleAction('forget',x.slot);row.append(lbl,b);bleList.append(row)}}catch(e){}}"
    "setInterval(bleRefresh,2500);bleRefresh();loadStrava();loadAssist();"
    "async function post(p,d){let r=await fetch(p,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(d)});out.textContent=await r.text()}"
    "async function saveCfg(){try{await post('/config',JSON.parse(conf.value));}catch(e){out.textContent='Invalid JSON config';}}"
    "async function upload(){if(route.files[0])post('/upload',JSON.parse(await route.files[0].text()))}"
    "setInterval(async()=>{try{let j=await(await fetch('/status')).json();stSpd.textContent=(j.speedKmh||0).toFixed(1)+' km/h';stSat.textContent=j.gpsFixed?'FIX':'WAIT';stBat.textContent=(j.batteryPercent!==null&&j.batteryPercent!==undefined)?j.batteryPercent+'%':'--';out.textContent=JSON.stringify(j,null,2)}catch(e){}},2000);"
    "</script></body></html>"));
}

static String urlEncodeParam(const String& s) {
  String out;
  const char* hex = "0123456789ABCDEF";
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = (uint8_t)s[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '/') out += (char)c;
    else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
  }
  return out;
}

static String htmlEsc(const String& s) {
  String out;
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '&') out += "&amp;";
    else if (c == '<') out += "&lt;";
    else if (c == '>') out += "&gt;";
    else if (c == '"') out += "&quot;";
    else out += c;
  }
  return out;
}

static void handleActivitiesPage() {
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/html", "");
  server.sendContent_P(PSTR("<!doctype html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'><title>SpeedTracer Activities</title><style>"));
  server.sendContent_P(WEB_COMMON_CSS);
  server.sendContent_P(PSTR("</style></head><body><div class='wrap'><div class='banner-card'><img src='/banner.jpg' alt='SpeedTracer'></div>"
    "<div class='top-bar'><h2 class='top-title'>Saved Activities</h2><a class='btn btn-ghost' href='/'>"));
  server.sendContent_P(SVG_BACK);
  server.sendContent_P(PSTR(" Portal</a></div><p class='mut'>Tap <b>Download .FIT</b> or <b>.GPX</b>, then open in <b>Staupload</b> to upload to Strava.</p>"));

  if (!sdOk) {
    server.sendContent("<div class='card'>SD card unavailable.</div></div></body></html>");
    return;
  }

  struct ActEntry { String base; bool hasFit; bool hasGpx; bool hasCsv; };
  const int MAX_ENT = 24;
  ActEntry entries[MAX_ENT];
  int cnt = 0;

  File dir = SD_MMC.open("/activities", FILE_READ);
  if (dir && dir.isDirectory()) {
    while (true) {
      File f = dir.openNextFile();
      if (!f) break;
      if (!f.isDirectory()) {
        String n = f.name();
        int sl = n.lastIndexOf('/'); if (sl >= 0) n = n.substring(sl + 1);
        String low = n; low.toLowerCase();
        String base = "";
        int kind = 0;
        if (low.endsWith(".fit")) { base = n.substring(0, n.length() - 4); kind = 1; }
        else if (low.endsWith(".gpx")) { base = n.substring(0, n.length() - 4); kind = 2; }
        else if (low.endsWith(".csv")) { base = n.substring(0, n.length() - 4); kind = 3; }
        if (kind > 0 && base.length() > 0) {
          int idx = -1;
          for (int i = 0; i < cnt; i++) if (entries[i].base == base) { idx = i; break; }
          if (idx < 0 && cnt < MAX_ENT) {
            idx = cnt++;
            entries[idx].base = base;
            entries[idx].hasFit = entries[idx].hasGpx = entries[idx].hasCsv = false;
          }
          if (idx >= 0) {
            if (kind == 1) entries[idx].hasFit = true;
            if (kind == 2) entries[idx].hasGpx = true;
            if (kind == 3) entries[idx].hasCsv = true;
          }
        }
      }
      f.close();
    }
    dir.close();
  }

  // Sort reverse alphabetically so newest dated activities appear first
  for (int i = 0; i < cnt - 1; i++) {
    for (int j = i + 1; j < cnt; j++) {
      if (entries[j].base > entries[i].base) {
        ActEntry tmp = entries[i]; entries[i] = entries[j]; entries[j] = tmp;
      }
    }
  }

  for (int i = 0; i < cnt; i++) {
    String sumPath = "/activities/" + entries[i].base + ".summary.json";
    String sp = "ride";
    float dkm = 0.0f;
    uint32_t sec = 0, steps = 0;
    bool hasSum = false;
    File sf = SD_MMC.open(sumPath, FILE_READ);
    if (sf) {
      JsonDocument doc;
      if (!deserializeJson(doc, sf)) {
        hasSum = true;
        sp = doc["sport"] | "ride";
        dkm = doc["distanceKm"] | 0.0f;
        sec = doc["seconds"] | 0;
        steps = doc["steps"] | 0;
      }
      sf.close();
    } else {
      String lb = entries[i].base; lb.toLowerCase();
      if (lb.startsWith("walk")) sp = "walk";
      else if (lb.startsWith("run")) sp = "run";
    }
    String badgeCls = (sp == "walk") ? "bg-walk" : ((sp == "run") ? "bg-run" : "bg-ride");
    const char* badgeSvg = (sp == "walk") ? SVG_WALK : ((sp == "run") ? SVG_RUN : SVG_BIKE);
    String titleNice = entries[i].base;
    titleNice.replace("_", " ");

    server.sendContent("<div class='card'><div class='act-head'><div class='badge " + badgeCls + "'>");
    server.sendContent_P(badgeSvg);
    server.sendContent("</div><div style='min-width:0;flex:1'><div class='act-title'>" + htmlEsc(titleNice) + "</div>");
    if (hasSum) {
      String meta = "<div class='act-meta'><span>" + String(dkm, 2) + " km</span><span>";
      server.sendContent(meta);
      server.sendContent_P(SVG_CLOCK);
      server.sendContent(" " + String(sec / 60) + " min</span>");
      if (steps > 0) {
        server.sendContent("<span>");
        server.sendContent_P(SVG_STEPS);
        server.sendContent(" " + String(steps) + "</span>");
      }
      server.sendContent("</div>");
    }
    server.sendContent("</div></div><div class='actions'>");
    if (entries[i].hasFit) {
      server.sendContent("<a class='btn btn-orange' href='/download?path=" + urlEncodeParam("/activities/" + entries[i].base + ".fit") + "'>");
      server.sendContent_P(SVG_DOWNLOAD);
      server.sendContent(" Download .FIT</a>");
    }
    if (entries[i].hasGpx) {
      server.sendContent("<a class='btn btn-blue' href='/download?path=" + urlEncodeParam("/activities/" + entries[i].base + ".gpx") + "'>");
      server.sendContent_P(SVG_DOWNLOAD);
      server.sendContent(" .GPX</a>");
    }
    if (entries[i].hasCsv) {
      server.sendContent("<a class='btn btn-ghost' href='/download?path=" + urlEncodeParam("/activities/" + entries[i].base + ".csv") + "'>");
      server.sendContent_P(SVG_DOWNLOAD);
      server.sendContent(" .CSV</a>");
    }
    server.sendContent("</div></div>");
  }
  if (cnt == 0) server.sendContent("<div class='card'>No saved activities found on SD card.</div>");

  // Also list /routes/*.gpx
  File rdir = SD_MMC.open("/routes", FILE_READ);
  if (rdir && rdir.isDirectory()) {
    bool hdrSent = false;
    while (true) {
      File f = rdir.openNextFile();
      if (!f) break;
      if (!f.isDirectory()) {
        String n = f.name();
        int sl = n.lastIndexOf('/'); if (sl >= 0) n = n.substring(sl + 1);
        String low = n; low.toLowerCase();
        if (low.endsWith(".gpx") || low.endsWith(".fit")) {
          if (!hdrSent) { server.sendContent("<div class='top-bar' style='margin-top:16px'><h3 style='margin:0'>Saved Routes</h3></div>"); hdrSent = true; }
          String p = "/routes/" + n;
          String niceR = n; niceR.replace("_", " ");
          server.sendContent("<div class='card'><div class='act-head'><div class='badge bg-route'>");
          server.sendContent_P(SVG_ROUTE);
          server.sendContent("</div><div class='act-title'>" + htmlEsc(niceR) + "</div></div><div class='actions'><a class='btn btn-blue' href='/download?path=" + urlEncodeParam(p) + "'>");
          server.sendContent_P(SVG_DOWNLOAD);
          server.sendContent(" Download</a></div></div>");
        }
      }
      f.close();
    }
    rdir.close();
  }

  server.sendContent("</div></body></html>");
}

static void handleDownloadFile() {
  String path = server.arg("path");
  if ((!path.startsWith("/activities/") && !path.startsWith("/routes/")) || path.indexOf("..") >= 0) {
    server.send(403, "text/plain", "Forbidden path");
    return;
  }
  if (!sdOk || !SD_MMC.exists(path)) {
    server.send(404, "text/plain", "File not found");
    return;
  }
  File f = SD_MMC.open(path, FILE_READ);
  if (!f) {
    server.send(500, "text/plain", "Failed to open file");
    return;
  }
  int sl = path.lastIndexOf('/');
  String fname = (sl >= 0) ? path.substring(sl + 1) : path;
  String low = fname; low.toLowerCase();
  const char* mime = low.endsWith(".gpx") ? "application/gpx+xml" : (low.endsWith(".csv") ? "text/csv" : "application/octet-stream");
  server.sendHeader("Content-Disposition", "attachment; filename=\"" + fname + "\"");
  server.streamFile(f, mime);
  f.close();
}

static void handleStatus() {
  JsonDocument doc;
  if (!batteryConnected) {
    doc["batteryStatus"]="unavailable";
    doc["batteryPercent"]=nullptr; doc["batteryConnected"]=false; doc["batteryCharging"]=false;
  } else {
    doc["batteryStatus"]=batteryCharging ? "charging" : (batteryPercent <= 10 ? "low" : "normal");
    doc["batteryPercent"]=batteryPercent; doc["batteryConnected"]=true; doc["batteryCharging"]=batteryCharging;
  }
  doc["missingReadingPolicy"]="0 means no data when readiness is false";
  doc["activityType"]=(sportMode == SPORT_WALK) ? "walking" : ((sportMode == SPORT_RUN) ? "running" : "cycling");
  doc["sportMode"]=(uint8_t)sportMode;
  doc["paceMinKm"]=isFootSport() && ride.speedKmh > 0.1f ? (60.0f / ride.speedKmh) : 0;
  doc["stepCount"]=ride.stepCount;
  doc["stepCadence"]=ride.stepCadenceSpm;
  doc["strideLength"]=ride.strideLengthM;
  doc["speedKmh"]        = ride.speedKmh;
  doc["distKm"]          = ride.distanceKm;
  doc["cadence"]         = ride.cadenceRpm;
  doc["power"]           = ride.powerW;
  doc["vo2maxManual"] = cfg.vo2maxManual;
  if(ride.vo2est>0)doc["vo2maxEstimate"]=ride.vo2est;else doc["vo2maxEstimate"]=nullptr;
  if(calorieSeconds)doc["caloriesEstimate"]=calorieEstimate;else doc["caloriesEstimate"]=nullptr;
  doc["calorieCoverageSeconds"]=calorieSeconds;
  doc["compassReady"]=compass.ready; doc["compassCalibrated"]=compass.calibrated; doc["compassCalibrating"]=compass.calibrating; doc["headingSource"]=compass.usable()?"magnetic-level-only":"GPS course"; doc["compassX"]=compass.raw[0]; doc["compassY"]=compass.raw[1]; doc["compassZ"]=compass.raw[2]; doc["touchReady"]=touchReady; doc["blePairingReady"]=bleReady; doc["bleConnected"]=bleCount(); doc["heartRate"]=bleHRReady?bleHR:0; doc["heartRateReady"]=bleHRReady; doc["powerMeasured"]=!isFootSport() && blePowerReady; doc["cadenceMeasured"]=!isFootSport() && bleCadReady; doc["speedMeasured"]=isFootSport()?ride.gpsFixed:bleSpeedReady; doc["barometerReady"]=isBaroAvailable; doc["barometerType"]=isBmp581 ? "BMP581" : (bmpOk ? "BMP390" : "none"); doc["gpsDataReady"]=gpsDataReady; doc["buttonsReady"]=buttonsOk; doc["imuReady"]=imu.isReady(); doc["imuPitch"]=imu.isReady()?imu.pitchDeg:0; doc["imuRoll"]=imu.isReady()?imu.rollDeg:0; doc["altitudeReady"]=altitudeAvailable();
  doc["heading"]         = ride.heading;
  doc["lat"]             = ride.gpsFixed ? ride.lat : 0.0;
  doc["lon"]             = ride.gpsFixed ? ride.lon : 0.0;
  doc["altM"]            = altitudeAvailable() ? ride.altM : 0.0f;
  doc["gradePercent"]    = ride.gradePercent;
  doc["elapsed"]         = ride.elapsedSec;
  doc["avgSpeedKmh"]     = ride.avgSpeedKmh;
  doc["maxSpeedKmh"]     = ride.maxSpeedKmh;
  doc["maxPowerW"]       = ride.maxPowerW;
  doc["gpsFixed"]        = ride.gpsFixed;
  doc["sdOk"]            = sdOk;
  doc["sdStatus"]        = sdStatus;
  doc["cadenceHW"]       = sensors.cadencePhysical;
  doc["speedHW"]         = sensors.speedPhysical;
  doc["targetDistKm"]    = cfg.targetDistanceKm;
  doc["altDynK"]         = cfg.altDynK;
  if (isBaroAvailable && isfinite(lastBaroTempC)) doc["baroTempC"] = lastBaroTempC;
  else doc["baroTempC"] = nullptr;
  String out; serializeJson(doc, out);
  server.send(200, "application/json", out);
}

static bool extractPairAfterPrefix(const String& s, int startIdx, double& outLat, double& outLon, char sep1 = ',', const char* sep2Prefix = nullptr) {
  auto parseDoubleAt = [&](int idx, int& nextIdx, double& val) -> bool {
    while (idx < (int)s.length() && (s[idx] == ' ' || s[idx] == '+')) idx++;
    int b = idx;
    if (idx < (int)s.length() && (s[idx] == '-' || s[idx] == '+')) idx++;
    bool hasDigit = false, hasDot = false;
    while (idx < (int)s.length()) {
      char c = s[idx];
      if (isdigit((unsigned char)c)) { hasDigit = true; idx++; }
      else if (c == '.' && !hasDot) { hasDot = true; idx++; }
      else break;
    }
    if (!hasDigit) return false;
    val = s.substring(b, idx).toDouble();
    nextIdx = idx;
    return isfinite(val);
  };
  int pos1 = 0;
  double lat = 0.0, lon = 0.0;
  if (!parseDoubleAt(startIdx, pos1, lat)) return false;
  int pos2 = pos1;
  if (sep2Prefix) {
    if (!s.substring(pos1).startsWith(sep2Prefix)) return false;
    pos2 = pos1 + (int)strlen(sep2Prefix);
  } else {
    while (pos2 < (int)s.length() && (s[pos2] == ' ' || s[pos2] == '+')) pos2++;
    if (pos2 >= (int)s.length() || (s[pos2] != sep1 && s[pos2] != ' ')) return false;
    if (s[pos2] == sep1) pos2++;
  }
  int pos3 = 0;
  if (!parseDoubleAt(pos2, pos3, lon)) return false;
  if (fabs(lat) > 90.0 || fabs(lon) > 180.0 || (lat == 0.0 && lon == 0.0)) return false;
  outLat = lat;
  outLon = lon;
  return true;
}

static bool extractLatLonFromText(String raw, double& outLat, double& outLon, bool allowPlainAtZero = true) {
  raw.trim();
  raw.replace("&amp;", "&");
  raw.replace("%2C", ",");
  raw.replace("%2c", ",");
  raw.replace("%20", " ");
  raw.replace("%2B", "+");
  raw.replace("%2b", "+");
  raw.replace("%3D", "=");
  raw.replace("%26", "&");
  // 1. Place pin markers !3dLAT!4dLON
  int idx = raw.lastIndexOf("!3d");
  if (idx >= 0 && extractPairAfterPrefix(raw, idx + 3, outLat, outLon, '!', "!4d")) return true;
  // 2. Viewport / Pin @LAT,LON (scan all '@' in case HTML has '@font' first)
  int atPos = 0;
  while ((atPos = raw.indexOf('@', atPos)) >= 0) {
    if (extractPairAfterPrefix(raw, atPos + 1, outLat, outLon, ',')) return true;
    atPos++;
  }
  // 3. Query / staticmap parameters
  const char* const keys[] = {"?q=", "&q=", "?ll=", "&ll=", "query=", "destination=", "center=", "markers=", "/search/", "geo:"};
  for (const char* k : keys) {
    int p = 0;
    while ((p = raw.indexOf(k, p)) >= 0) {
      if (extractPairAfterPrefix(raw, p + (int)strlen(k), outLat, outLon, ',')) return true;
      p += (int)strlen(k);
    }
  }
  // 4. Plain lat, lon
  return allowPlainAtZero && extractPairAfterPrefix(raw, 0, outLat, outLon, ',');
}

class NavCoordSink : public Stream {
public:
  bool allowPreviewCapture = true;
  bool found = false;
  bool hasFallback = false;
  double lat = 0.0, lon = 0.0;
  double fbLat = 0.0, fbLon = 0.0;
  String previewUrl;
  size_t totalRead = 0;
  String window;
  explicit NavCoordSink(bool capturePreview = true) : allowPreviewCapture(capturePreview) {
    window.reserve(2600);
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  size_t write(uint8_t b) override { return write(&b, 1); }
  size_t write(const uint8_t* buf, size_t len) override {
    if (!buf || len == 0 || found || totalRead >= 65536) return 0;
    size_t take = min(len, (size_t)(65536 - totalRead));
    totalRead += take;
    if (window.length() > 2200) window.remove(0, window.length() - 512);
    size_t prevLen = window.length();
    if (window.reserve(prevLen + take + 1)) {
      for (size_t i = 0; i < take; i++) window += (char)buf[i];
    }
    if (allowPreviewCapture && previewUrl.length() == 0) {
      int pIdx = window.indexOf("/maps/preview/place?");
      if (pIdx >= 0) {
        int qEnd = window.indexOf('"', pIdx);
        if (qEnd > pIdx) {
          previewUrl = window.substring(pIdx, qEnd);
          previewUrl.replace("&amp;", "&");
          return 0; // Follow preview JSON immediately instead of generic staticmap viewport
        }
        return take; // Wait for closing quote of preload URL
      }
    }
    if (extractLatLonFromText(window, lat, lon, false)) {
      if (!allowPreviewCapture) {
        found = true;
        return 0;
      }
      hasFallback = true;
      fbLat = lat;
      fbLon = lon;
      if (totalRead >= 8192) {
        found = true;
        return 0;
      }
    }
    return take;
  }
};

static bool expandMapsShortLink(const String& startUrl, double& outLat, double& outLon, int& outHttpCode) {
  outHttpCode = 0;
  if (WiFi.status() != WL_CONNECTED) return false;

  // Enforce public DNS (8.8.8.8 with secondary fallback) if current DNS returns dead/poisoned ISP IP (e.g. 49.44.x.x)
  IPAddress curIp;
  if (!WiFi.hostByName("maps.app.goo.gl", curIp) || (curIp[0] == 49 && curIp[1] == 44)) {
    AsyncNavRouting::instance().ensurePublicDns();
  }

  bool haveCoords = false;
  bool allowPreview = true;
  double fbLat = 0.0, fbLon = 0.0;
  bool hasFallback = false;
  String curUrl = startUrl;
  bool dnsRetried = false;
  for (int hop = 0; hop < 7 && !haveCoords; hop++) {
    // Normalize URLs like "https://maps.google.com?q=..." missing a path '/' before '?' (ESP32 HTTPClient needs '/')
    int sch = curUrl.indexOf("://");
    if (sch > 0) {
      int authStart = sch + 3;
      int sl = curUrl.indexOf('/', authStart);
      int qm = curUrl.indexOf('?', authStart);
      if (qm >= 0 && (sl < 0 || qm < sl)) {
        curUrl = curUrl.substring(0, qm) + "/" + curUrl.substring(qm);
      }
    }
    TlsSessionGuard tls(5000UL, 30720UL, 4);
    if (!tls.locked()) { outHttpCode = -1; break; }
    VerifiedClient client;
    client.setTimeout(10);
    HTTPClient http;
    http.setTimeout(10000);
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    http.setUserAgent("curl/8.5.0");
    http.addHeader("Accept-Encoding", "identity");
    const char* hdrKeys[] = {"Location", "location"};
    http.collectHeaders(hdrKeys, 2);
    if (!http.begin(client, curUrl)) { outHttpCode = -1; break; }
    int code = http.GET();
    outHttpCode = code;
    Serial.printf("[NAV] hop=%d code=%d url=%s\n", hop, code, curUrl.c_str());
    if (code < 0 && !dnsRetried) {
      dnsRetried = true;
      http.end();
      AsyncNavRouting::instance().ensurePublicDns();
      hop--;
      continue;
    }
    String loc = http.header("Location");
    if (!loc.length()) loc = http.header("location");
    if (loc.length() > 0) {
      Serial.printf("[NAV] redirect -> %s\n", loc.c_str());
      if (loc.startsWith("/")) loc = "https://www.google.com" + loc;
      haveCoords = extractLatLonFromText(loc, outLat, outLon, false);
      curUrl = loc;
      http.end();
      continue;
    }
    if (code == 200) {
      NavCoordSink sink(allowPreview);
      http.writeToStream(&sink);
      http.end();
      if (sink.hasFallback && !hasFallback) {
        hasFallback = true;
        fbLat = sink.fbLat;
        fbLon = sink.fbLon;
      }
      if (sink.previewUrl.length() > 0 && allowPreview) {
        Serial.printf("[NAV] following preview place (%u bytes scanned)\n", (unsigned)sink.totalRead);
        curUrl = "https://www.google.com" + sink.previewUrl;
        allowPreview = false;
        continue;
      }
      if (sink.found) {
        outLat = sink.lat;
        outLon = sink.lon;
        haveCoords = true;
      } else if (hasFallback) {
        outLat = fbLat;
        outLon = fbLon;
        haveCoords = true;
      }
      Serial.printf("[NAV] body scanned=%u found=%d (%.6f,%.6f)\n",
                    (unsigned)sink.totalRead, (int)haveCoords, outLat, outLon);
      break;
    }
    http.end();
    break;
  }

  if (!haveCoords && hasFallback) {
    outLat = fbLat;
    outLon = fbLon;
    haveCoords = true;
  }
  return haveCoords;
}

static void handleNavSet() {
  if (!server.hasArg("plain")) { server.send(400, "text/plain", "No body"); return; }
  JsonDocument doc;
  if (deserializeJson(doc, server.arg("plain"))) { server.send(400, "text/plain", "Bad JSON"); return; }

  double rawLat = 0.0, rawLon = 0.0;
  bool haveCoords = false;
  int lastHttpCode = 0;
  if (doc["lat"].is<double>() && doc["lon"].is<double>()) {
    rawLat = doc["lat"].as<double>();
    rawLon = doc["lon"].as<double>();
    haveCoords = isfinite(rawLat) && isfinite(rawLon) && fabs(rawLat) <= 90.0 && fabs(rawLon) <= 180.0 && (rawLat != 0.0 || rawLon != 0.0);
  }
  if (!haveCoords && doc["url"].is<const char*>()) {
    String urlStr = String(doc["url"].as<const char*>());
    urlStr.trim();
    haveCoords = extractLatLonFromText(urlStr, rawLat, rawLon);
    if (!haveCoords && (urlStr.indexOf("maps.app.goo.gl") >= 0 || urlStr.indexOf("goo.gl/maps") >= 0 || urlStr.indexOf("g.co/") >= 0)) {
      if (WiFi.status() == WL_CONNECTED) {
        haveCoords = expandMapsShortLink(urlStr, rawLat, rawLon, lastHttpCode);
      } else {
        server.send(400, "text/plain", "Connect device to Wi-Fi to expand short Maps link, or paste full Maps URL / lat, lon");
        return;
      }
    }
  }
  if (!haveCoords) {
    String err = "Failed to decode Maps link (HTTP " + String(lastHttpCode) + ")";
    server.send(400, "text/plain", err);
    return;
  }

  float dLat = (float)rawLat;
  float dLon = (float)rawLon;
  nav.destLat        = dLat;
  nav.destLon        = dLon;
  nav.hasDestination = true;
  nav.remainDistKm   = haversineKm(ride.lat, ride.lon, nav.destLat, nav.destLon);
  nav.bearingDeg     = bearingTo(ride.lat, ride.lon, nav.destLat, nav.destLon);

  mapDestLat         = rawLat;
  mapDestLon         = rawLon;
  mapHasDest         = true;
  mapViewerLat       = rawLat;
  mapViewerLon       = rawLon;
  mapViewerZoom      = 3;
  mapAutoFollow      = false;
  mapSelfLocOpen     = false;
  mapOptionsOpen     = false;
  mapSavePlaceKbOpen = false;
  mapSavedView       = 0;
  mapNavWaitingNet   = false;
  g_mapCache.updatePosition(mapViewerLat, mapViewerLon, 16);

  bool openMaps = doc["openMaps"] | true;
  if (openMaps) {
    if (screenBlanked) wakeScreenFromSleep("web_nav");
    screenLocked = false;
    shutdownDialog = false;
    gpsWaiting = false;
    gpsRadarInspector = false;
    quickOpen = false;
    quickDetail = 0;
    welcomeOpen = true;
    homePage = HOME_MAPS;
  }
  uiRevision++;

  bool requestRouting = doc["route"] | doc["autoRoute"] | true;
  if (requestRouting) {
    AsyncNavRouting::instance().requestRoute(dLat, dLon);
    String resp = "{\"status\":\"routing_queued\",\"lat\":" + String(dLat, 6) + ",\"lon\":" + String(dLon, 6) + "}";
    server.send(200, "application/json", resp);
  } else {
    server.send(200, "application/json", "{\"status\":\"destination_set\",\"lat\":" + String(dLat, 6) + ",\"lon\":" + String(dLon, 6) + "}");
  }
}

static void handleUploadRoute() {
  if (!server.hasArg("plain")) { server.send(400, "text/plain", "No body"); return; }
  JsonDocument doc;
  if (deserializeJson(doc, server.arg("plain"))) { server.send(400, "text/plain", "Bad JSON"); return; }
  if(!doc.is<JsonArray>()||doc.size()>MAX_ROUTE){server.send(400,"text/plain","Route must be an array with at most 512 points");return;}
  for(JsonObject pt:doc.as<JsonArray>())if(!pt["lat"].is<double>()||!pt["lon"].is<double>()||fabs(pt["lat"].as<double>())>90||fabs(pt["lon"].as<double>())>180){server.send(400,"text/plain","Invalid point");return;}
  routeLen = 0;
  for (JsonObject pt : doc.as<JsonArray>()) {
    if (routeLen >= MAX_ROUTE) break;
    route[routeLen++] = {pt["lat"].as<float>(), pt["lon"].as<float>()};
  }
  snapActiveRoute();
  if (routeLen > 0) {
    nav.hasDestination = true;
    nav.destLat = route[routeLen-1].lat;
    nav.destLon = route[routeLen-1].lon;
  }
  nav.routeIndex = 0;
  if (sdOk) {
    File f = SD_MMC.open("/route.json", "w");
    if (f) { serializeJson(doc, f); f.close(); }
  }
  server.send(200, "text/plain", "Route: " + String(routeLen) + " pts");
}

static void handleConfig() {
  if (!server.hasArg("plain")) { server.send(400, "text/plain", "No body"); return; }
  JsonDocument doc;
  if (deserializeJson(doc, server.arg("plain"))) { server.send(400, "text/plain", "Bad JSON"); return; }
  if(!doc["ageYears"].isNull())cfg.ageYears=doc["ageYears"];
  if(!doc["restingHR"].isNull())cfg.restingHR=doc["restingHR"];
  if(!doc["maximumHR"].isNull())cfg.maximumHR=doc["maximumHR"];
  if(!doc["calorieSex"].isNull())cfg.calorieSex=constrain(doc["calorieSex"].as<int>(),0,2);
  if(!doc["mass"].isNull())cfg.massConfirmed=true;
  if (!doc["gearRatio"].isNull())       cfg.gearRatio        = doc["gearRatio"];
  if (!doc["wheelCircumM"].isNull())    cfg.wheelCircumM     = doc["wheelCircumM"];
  if (!doc["mass"].isNull())            cfg.riderMassKg      = doc["mass"];
  if (!doc["bikeMassKg"].isNull())      cfg.bikeMassKg       = doc["bikeMassKg"];
  if (!doc["vpCda"].isNull())           cfg.vpCda            = doc["vpCda"];
  if (!doc["vpCrr"].isNull())           cfg.vpCrr            = doc["vpCrr"];
  if (!doc["vpLoss"].isNull())          cfg.vpLoss           = doc["vpLoss"];
  if (!doc["maxSpeedKmh"].isNull())     cfg.maxSpeedKmh      = doc["maxSpeedKmh"];
  if (!doc["maxPowerW"].isNull())       cfg.maxPowerW        = doc["maxPowerW"];
  if (!doc["maxCadenceRpm"].isNull())   cfg.maxCadRpm        = doc["maxCadenceRpm"];
  if (!doc["vo2maxManual"].isNull())    cfg.vo2maxManual     = doc["vo2maxManual"];
  if (!doc["targetDistanceKm"].isNull()) cfg.targetDistanceKm = doc["targetDistanceKm"];
  if (!doc["altDynK"].isNull())         cfg.altDynK          = doc["altDynK"];
  cfg.gearRatio=constrain(cfg.gearRatio,0.1f,10.0f);cfg.wheelCircumM=constrain(cfg.wheelCircumM,0.5f,3.0f);
  cfg.riderMassKg=constrain(cfg.riderMassKg,30.0f,200.0f);cfg.bikeMassKg=constrain(cfg.bikeMassKg,5.0f,35.0f);
  cfg.vpCda=constrain(cfg.vpCda,0.15f,0.80f);cfg.vpCrr=constrain(cfg.vpCrr,0.001f,0.050f);cfg.vpLoss=constrain(cfg.vpLoss,0.0f,0.25f);
  cfg.maxSpeedKmh=constrain(cfg.maxSpeedKmh,10.0f,150.0f);cfg.maxPowerW=constrain(cfg.maxPowerW,50.0f,2500.0f);
  cfg.altDynK=constrain(cfg.altDynK,0.0f,2.0f);
  applyVirtualPowerConfig();
  prefs.begin("cyclo", false);
  prefs.putFloat("age",cfg.ageYears);prefs.putFloat("restHR",cfg.restingHR);prefs.putFloat("maxHR",cfg.maximumHR);prefs.putInt("calSex",cfg.calorieSex);prefs.putBool("massSet",cfg.massConfirmed);
  prefs.putFloat("gearRatio",  cfg.gearRatio);
  prefs.putFloat("wheelCircum",cfg.wheelCircumM);
  prefs.putFloat("riderMass",  cfg.riderMassKg);
  prefs.putFloat("bikeMass",   cfg.bikeMassKg);
  prefs.putFloat("vpCda",      cfg.vpCda);
  prefs.putFloat("vpCrr",      cfg.vpCrr);
  prefs.putFloat("vpLoss",     cfg.vpLoss);
  prefs.putFloat("maxSpeed",   cfg.maxSpeedKmh);
  prefs.putFloat("maxPower",   cfg.maxPowerW);
  prefs.putFloat("maxCad",     cfg.maxCadRpm);
  prefs.putFloat("vo2max",     cfg.vo2maxManual);
  prefs.putFloat("targetDist", cfg.targetDistanceKm);
  prefs.putFloat("altDynK",    cfg.altDynK);
  prefs.putFloat("seaLevelPa", dynamicSeaLevelPa);
  prefs.end();
  server.send(200, "text/plain", "Config saved");
}

static void handleSensor() {
  if (!server.hasArg("plain")) { server.send(400, "text/plain", "No body"); return; }
  JsonDocument doc;
  if (deserializeJson(doc, server.arg("plain"))) { server.send(400, "text/plain", "Bad JSON"); return; }
  if (!doc["cadence"].isNull())    sensors.cadencePhysical = doc["cadence"].as<bool>();
  if (!doc["speed"].isNull())      sensors.speedPhysical   = doc["speed"].as<bool>();
  if (!doc["cadenceRpm"].isNull()) sensors.physCadenceRpm  = doc["cadenceRpm"];
  if (!doc["speedKmh"].isNull())   sensors.physSpeedKmh    = doc["speedKmh"];
  externalSensorMs=millis();
  server.send(200, "text/plain", "External bridge readings updated (not BLE pairing)");
}

static void handleExportGPX() {
  String gpx = "<?xml version=\"1.0\"?>\n<gpx version=\"1.1\" creator=\"CycloComp\">\n<trk><trkseg>\n";
  for (int i = 0; i < trackLen; i++) {
    gpx += "<trkpt lat=\""; gpx += String(track[i].lat, 6);
    gpx += "\" lon=\"";     gpx += String(track[i].lon, 6);
    gpx += "\"><ele>";       gpx += String(track[i].alt, 1);
    gpx += "</ele></trkpt>\n";

  }
  gpx += "</trkseg></trk>\n</gpx>";
  server.send(200, "application/gpx+xml", gpx);
}

// ═══════════════════════════════════════════════════════════════════════════════
//  setup()
// ═══════════════════════════════════════════════════════════════════════════════
void setup() {
  pinMode(6, INPUT_PULLUP);
  if(esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0) {
    uint32_t t = millis();
    while(digitalRead(6) == LOW && millis() - t < 1500) delay(10);
    if(digitalRead(6) != LOW) {
      esp_sleep_enable_ext0_wakeup(GPIO_NUM_6, 0);
      esp_deep_sleep_start();
    }
  }
  setenv("TZ", "IST-5:30", 1);
  tzset();
  Serial.setRxBufferSize(4096); // Allow acknowledged 2 KiB SD transfers across write stalls.
  Serial.begin(115200);

  // 1. Maintain battery power latch & display backlight pin
  pinMode(7, OUTPUT); digitalWrite(7, HIGH);
  pinMode(6, INPUT_PULLUP);
  pinMode(5, OUTPUT); digitalWrite(5, LOW);
  pinMode(BAT_ADC_PIN, INPUT);
  analogSetPinAttenuation(BAT_ADC_PIN, ADC_11db);
  updateBattery(true);

  // 2. Initialize PSRAM FIRST so 8MB external RAM is active for framebuffer and large buffers
  psramInit();
  if (psramFound()) {
    track = (TrackPoint*)ps_malloc(MAX_TRACK * sizeof(TrackPoint));
    if (track) memset(track, 0, MAX_TRACK * sizeof(TrackPoint));
    route = (RoutePoint*)ps_malloc(MAX_ROUTE * sizeof(RoutePoint));
    if (route) memset(route, 0, MAX_ROUTE * sizeof(RoutePoint));
    preview = (ArchivePoint*)ps_malloc(MAX_ROUTE * sizeof(ArchivePoint));
    if (preview) memset(preview, 0, MAX_ROUTE * sizeof(ArchivePoint));
    s_sharedRoadFills = (MapProjectedSeg*)ps_malloc(8192 * sizeof(MapProjectedSeg));
    if (s_sharedRoadFills) s_sharedRoadFillsCap = 8192;
  } else {
    track = (TrackPoint*)malloc(1024 * sizeof(TrackPoint));
    route = (RoutePoint*)malloc(MAX_ROUTE * sizeof(RoutePoint));
    preview = (ArchivePoint*)malloc(MAX_ROUTE * sizeof(ArchivePoint));
    s_sharedRoadFills = (MapProjectedSeg*)malloc(1024 * sizeof(MapProjectedSeg));
    if (s_sharedRoadFills) s_sharedRoadFillsCap = 1024;
  }

  if(prefs.begin("cyclo", true)){
    darkTheme = prefs.getBool("darkTheme", false);
    appsLayoutMode = prefs.getUChar("appsLayout", 255);
    if(appsLayoutMode > APPS_LAYOUT_HONEYCOMB) {
      appsListView = prefs.getBool("appsList", false);
      appsLayoutMode = appsListView ? APPS_LAYOUT_LIST : APPS_LAYOUT_GRID;
    } else {
      appsListView = (appsLayoutMode == APPS_LAYOUT_LIST);
    }
    autoPauseEnabled = prefs.getBool("autoPause", true);
    activeFontId = prefs.getUChar("fontId", FONT_METROPOLIS);
    if (activeFontId > FONT_TEKTUR) activeFontId = FONT_METROPOLIS;
    brightnessPercent = constrain((int)prefs.getInt("bright", 100), 5, 100);
    s_savedBrightnessPercent = brightnessPercent;
    prefs.end();
  }

  // Restore clock and load security settings
  restoreSystemTime();
  initSecuritySettings();

  // 3. Initialize Display & Turn ON Backlight IMMEDIATELY
  lcdSPI.begin(40, -1, 45, 42);
  lcdSPI.setFrequency(80000000);
  display.init(240, 320);
  display.setRotation(0);
  display.invertDisplay(true);
  analogWrite(5, (brightnessPercent * 255 + 50) / 100); // Screen turns ON at saved brightness!
  drawSplash();
  display.refresh();

  // 4. Sensors & I/O
  initQuickTouch();
  externalBusReady = Wire.begin(COMPASS_SDA, COMPASS_SCL);
  Wire.setTimeOut(30);
  RtcClock::instance().beginAndRestore();
  buttonsOk = externalPresent(0x20) && buttons.begin_I2C(0x20, &Wire);
  if(buttonsOk) for(int i = 0; i < 4; i++) buttons.pinMode(i, INPUT_PULLUP);
  bmpOk = isBaroAvailable = beginBarometer();
  if(externalPresent(0x0D)) compass.begin();
  if(externalPresent(0x6B) || externalPresent(0x6A)) {
    imuOk = imu.begin();
    Serial.printf("QMI8658 IMU init: %d\n", (int)imuOk);
  }
  gpsSerial.setRxBufferSize(4096);
  gpsSerial.begin(115200, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  geprcGps.configure(gpsSerial, (sportMode == SPORT_WALK) ? 3 : 0, 2000);

  server.on("/compass", HTTP_POST, [](){
    JsonDocument d; if(deserializeJson(d, server.arg("plain"))){ server.send(400, "text/plain", "Invalid JSON"); return; }
    String action = d["action"] | "";
    if(action == "start") compass.start();
    else if(action == "finish"){ if(!compass.finish()){ server.send(400, "text/plain", "Insufficient rotation: rotate entire device level through full circles"); return; } }
    else if(action == "alignment"){ float y = d["yawOffset"] | 0.f, dec = d["declination"] | 0.f; if(!isfinite(y)||!isfinite(dec)||fabs(y)>360||fabs(dec)>90){ server.send(400, "text/plain", "Invalid angle"); return; } compass.yawOffset = y; compass.declination = dec; compass.save(); }
    else { server.send(400, "text/plain", "Use action start, finish or alignment"); return; }
    server.send(200, "text/plain", "OK");
  });

  // 5. Safe MicroSD Initialization (never call end() if begin() failed)
  pinMode(SD_CS_PIN, OUTPUT);
  digitalWrite(SD_CS_PIN, HIGH);
  delay(50);
  const uint32_t sdClocksKHz[] = {20000, 4000, 400};
  if (SD_MMC.setPins(SD_SCK_PIN, SD_MOSI_PIN, SD_MISO_PIN)) {
    for (uint32_t khz : sdClocksKHz) {
      Serial.printf("SDMMC: mounting 1-bit at %lu kHz\n", (unsigned long)khz);
      if (SD_MMC.begin("/sd", true, false, khz, 9)) {
        if (SD_MMC.cardType() != CARD_NONE) {
          sdOk = true;
          break;
        }
        SD_MMC.end();
      }
      sdOk = false;
      delay(50);
    }
  }
  if (sdOk) {
    sdStatus = "Mounted: " + String((unsigned long)(SD_MMC.cardSize() / (1024 * 1024))) + " MiB";
    Serial.printf("SDMMC: filesystem %llu MiB, used %llu MiB\n",
      SD_MMC.totalBytes() / (1024 * 1024), SD_MMC.usedBytes() / (1024 * 1024));
    SD_MMC.mkdir("/maps");
    SD_MMC.mkdir("/saved_places");
    g_mapCache.begin();
    AsyncNavRouting::instance().loadCredentials();
    if (SD_MMC.exists("/route.json")) {
      File f = SD_MMC.open("/route.json", "r");
      if (f) {
        JsonDocument doc;
        if (!deserializeJson(doc, f)) {
          routeLen = 0;
          for (JsonObject pt : doc.as<JsonArray>()) {
            if (routeLen >= MAX_ROUTE) break;
            route[routeLen++] = {pt["lat"].as<float>(), pt["lon"].as<float>()};
          }
          snapActiveRoute();
          if (routeLen > 0) {
            nav.hasDestination = true;
            nav.destLat = route[routeLen-1].lat;
            nav.destLon = route[routeLen-1].lon;
          }
        }
        f.close();
      }
    }
  } else {
    sdStatus = "Mount failed: check seating / FAT32";
  }
  Serial.printf("SDMMC: %s\n", sdStatus.c_str());

  // 6. Load config from NVS
  prefs.begin("cyclo", false);
  cfg.ageYears         = prefs.getFloat("age", 0);
  cfg.restingHR        = prefs.getFloat("restHR", 0);
  cfg.maximumHR        = prefs.getFloat("maxHR", 0);
  cfg.calorieSex       = prefs.getInt("calSex", 0);
  cfg.massConfirmed    = prefs.getBool("massSet", false);
  cfg.gearRatio        = prefs.getFloat("gearRatio", cfg.gearRatio);
  cfg.wheelCircumM     = prefs.getFloat("wheelCircum", cfg.wheelCircumM);
  cfg.riderMassKg      = prefs.getFloat("riderMass", cfg.riderMassKg);
  cfg.bikeMassKg       = constrain(prefs.getFloat("bikeMass", cfg.bikeMassKg), 5.0f, 35.0f);
  cfg.vpCda            = constrain(prefs.getFloat("vpCda", cfg.vpCda), 0.15f, 0.80f);
  cfg.vpCrr            = constrain(prefs.getFloat("vpCrr", cfg.vpCrr), 0.001f, 0.050f);
  cfg.vpLoss           = constrain(prefs.getFloat("vpLoss", cfg.vpLoss), 0.0f, 0.25f);
  if (cfg.ageYears < 12.0f || cfg.ageYears > 90.0f) cfg.ageYears = 28.0f;
  applyVirtualPowerConfig();
  cfg.maxSpeedRide     = prefs.getFloat("maxSpdRide", 60.0f);
  cfg.maxSpeedRun      = prefs.getFloat("maxSpdRun", 20.0f);
  cfg.maxSpeedWalk     = prefs.getFloat("maxSpdWalk", 10.0f);
  sportMode            = (SportMode)prefs.getUChar("sportMode", SPORT_RIDE);
  if ((uint8_t)sportMode > 2) sportMode = SPORT_RIDE;
  runningMode          = (sportMode == SPORT_RUN);
  cfg.countdownSec     = prefs.getInt("cntdownSec", 3);
  if (cfg.countdownSec != 3 && cfg.countdownSec != 5 && cfg.countdownSec != 10) cfg.countdownSec = 3;
  homeHeroClock        = prefs.getBool("heroClock", false);
  activityMapNorthUp   = prefs.getBool("mapNorthUp", false);
  cfg.targetCalories   = prefs.getInt("tgtCalories", 1200);
  if (cfg.targetCalories < 100 || cfg.targetCalories > 10000) cfg.targetCalories = 1200;
  if (sportMode == SPORT_WALK) cfg.maxSpeedKmh = cfg.maxSpeedWalk;
  else if (sportMode == SPORT_RUN) cfg.maxSpeedKmh = cfg.maxSpeedRun;
  else cfg.maxSpeedKmh = cfg.maxSpeedRide;
  cfg.maxPowerW        = prefs.getFloat("maxPower", cfg.maxPowerW);
  cfg.maxCadRpm        = prefs.getFloat("maxCad", cfg.maxCadRpm);
  cfg.vo2maxManual     = prefs.getFloat("vo2max", cfg.vo2maxManual);
  cfg.targetDistanceKm = prefs.getFloat("targetDist", cfg.targetDistanceKm);
  cfg.altDynK          = prefs.isKey("altDynK") ? constrain(prefs.getFloat("altDynK", 0.0f), 0.0f, 2.0f) : 0.0f;
  dynamicSeaLevelPa    = prefs.getFloat("seaLevelPa", 0.0f);
  altCalibrated        = prefs.getBool("altCal", false);
  userAltCalibrated    = prefs.getBool("userAltCal", false);
  {
    uint8_t savedSrc   = prefs.isKey("seaSrc") ? prefs.getUChar("seaSrc", 0) : 0;
    int64_t savedEpoch = prefs.isKey("seaEpoch") ? prefs.getLong64("seaEpoch", 0LL) : 0LL;
    int64_t nowEp = 0;
    bool epValid = isWallClockValid(nowEp);
    s_altRef.restoreFromNvs(dynamicSeaLevelPa, altCalibrated, userAltCalibrated,
                            savedSrc, savedEpoch, nowEp, epValid, millis());
    syncLegacyAltitudeGlobals();
    if (s_altRef.hasDisplayBaseline()) {
      s_lastSavedSeaPa = dynamicSeaLevelPa;
      Serial.printf("Restored pressure baseline %.1f Pa (src=%s, calibrated=%d, stale=%d)\n",
                    dynamicSeaLevelPa,
                    speedtracer::baselineSourceName(s_altRef.source()),
                    (int)altCalibrated,
                    (int)s_altRef.isStale(nowEp, epValid, millis()));
    }
  }
  enduranceMode = prefs.getBool("endurance", false);
  bleEnabled    = prefs.getBool("bleEn", true);
  bool savedAntEn = prefs.getBool("antEn", true);
  antEnabled    = false; // Restored below unless last boot hit INT_WDT
  prefs.end();

  AssistNowService::instance().begin();
  StravaSyncService::instance().begin();
  {
    if (s_consecWdtMagic != 0x57445431u) {
      s_consecWdtMagic = 0x57445431u;
      s_consecWdtCount = 0;
    }
    esp_reset_reason_t rr = esp_reset_reason();
    if (rr == ESP_RST_INT_WDT) s_consecWdtCount++;
    else s_consecWdtCount = 0;
    // Only disable ANT+ on boot if 2+ consecutive INT_WDT resets occur back-to-back.
    antEnabled = (s_consecWdtCount >= 2) ? false : savedAntEn;
    String antTrace = antGetResetTraceSummary(rr == ESP_RST_INT_WDT);
    SystemLogs::instance().begin();
    SystemLogs::instance().logBoot(rr, antTrace);
    if (sdOk) recoverCheckpoints();
  }

  if (!s_tlsMutex) s_tlsMutex = xSemaphoreCreateMutex();
  WiFiClientSecure roots;
  roots.setCACertBundle(speedTrustRoots);
  // Initialize lwIP / esp_netif / tcpip mbox in WIFI_STA before WiFi.setSleep() and server.begin();
  // WiFi.mode(WIFI_OFF) runs right after server.begin() so esp32-ant gets a clean head start.
  WiFi.mode(WIFI_STA);
  snprintf(portalKey, sizeof(portalKey), "%08lX%04X", (unsigned long)esp_random(), unsigned(esp_random() & 65535));
  WiFi.setSleep(true);

  server.on("/",           HTTP_GET,  handleRoot);
  server.on("/banner.jpg", HTTP_GET,  handleBannerJpg);
  server.on("/time",   HTTP_POST, [](){
    JsonDocument d;
    if(deserializeJson(d, server.arg("plain")) || !d["epoch"].is<int64_t>()){ server.send(400, "text/plain", "Invalid time"); return; }
    int64_t epoch = d["epoch"].as<int64_t>();
    if(epoch < 1704067200LL || epoch > 4102444799LL){ server.send(400, "text/plain", "Time out of range"); return; }
    if(!(gps.date.isValid() && gps.time.isValid() && gps.date.age() < 3000 && gps.time.age() < 3000)){
      timeval tv = {}; tv.tv_sec = (time_t)epoch; settimeofday(&tv, nullptr);
      RtcClock::instance().writeUtc((time_t)epoch, true, true);
      persistSystemTime();
    }
    uiRevision++; server.send(200, "text/plain", "Clock synced: Kolkata IST (UTC+05:30)");
  });
  server.on("/ui",     HTTP_POST, [](){
    JsonDocument d; if(deserializeJson(d, server.arg("plain"))){ server.send(400, "text/plain", "Invalid JSON"); return; }
    if(d["screen"].is<int>()){ int n = d["screen"]; if(n >= 0 && n < SCR_COUNT) currentScreen = (Screen)n; }
    if(d["quick"].is<bool>()){ quickOpen = d["quick"]; quickDetail = 0; }
    if(d["dark"].is<bool>()) setDarkTheme(d["dark"].as<bool>());
    uiRevision++; server.send(200, "text/plain", "Display updated");
  });
  server.on("/status", HTTP_GET,  handleStatus);
  server.on("/nav",    HTTP_POST, handleNavSet);
  server.on("/strava-auth", HTTP_GET, [](){
    StravaSyncService& st = StravaSyncService::instance();
    JsonDocument doc;
    doc["configured"] = st.hasAuthConfig();
    doc["clientId"]   = st.getClientId();
    doc["secretSet"]  = st.getClientSecret().length() > 0;
    doc["refreshSet"] = st.getRefreshToken().length() > 0;
    doc["autoSync"]   = st.getAutoSync();
    String out; serializeJson(doc, out);
    server.send(200, "application/json", out);
  });
  server.on("/strava-auth", HTTP_POST, [](){
    if (!server.hasArg("plain")) { server.send(400, "text/plain", "No body"); return; }
    JsonDocument doc;
    if (deserializeJson(doc, server.arg("plain"))) { server.send(400, "text/plain", "Invalid JSON"); return; }
    StravaSyncService& st = StravaSyncService::instance();
    if (doc["clear"] | false) {
      st.setCredential(0, "");
      st.setCredential(1, "");
      st.setCredential(2, "");
      uiRevision++;
      server.send(200, "text/plain", "Strava Auth cleared");
      return;
    }
    if (doc["clientId"].is<const char*>()) {
      String v = String(doc["clientId"].as<const char*>()); v.trim();
      st.setCredential(0, v);
    }
    if (doc["clientSecret"].is<const char*>()) {
      String v = String(doc["clientSecret"].as<const char*>()); v.trim();
      if (v.length() > 0) st.setCredential(1, v);
    }
    if (doc["refreshToken"].is<const char*>()) {
      String v = String(doc["refreshToken"].as<const char*>()); v.trim();
      if (v.length() > 0) st.setCredential(2, v);
    }
    if (doc["autoSync"].is<bool>()) {
      st.setAutoSync(doc["autoSync"].as<bool>());
    }
    uiRevision++;
    server.send(200, "text/plain", st.hasAuthConfig() ? "Strava Auth saved & ready" : "Saved (enter remaining fields)");
  });
  server.on("/assist", HTTP_GET, [](){
    AssistNowService& svc = AssistNowService::instance();
    JsonDocument doc;
    doc["configured"]   = svc.isConfigured();
    doc["provisioned"]  = svc.isProvisioned();
    doc["tokenSet"] = svc.getZtpToken().length() > 0;
    doc["chipcodeSet"] = svc.getChipcode().length() > 0;
    doc["orbitDays"]    = svc.getOrbitDays();
    doc["autoSync"]     = svc.getAutoSync();
    doc["downloads"]    = svc.getMonthlyDownloads();
    doc["maxDownloads"] = 300;
    doc["hasCache"]     = svc.hasCache();
    doc["downloading"]  = svc.isDownloading();
    doc["wifiConnected"] = (WiFi.status() == WL_CONNECTED);
    doc["status"]       = svc.getUiStatusMsg();
    String out; serializeJson(doc, out);
    server.send(200, "application/json", out);
  });
  server.on("/assist", HTTP_POST, [](){
    if (!server.hasArg("plain")) { server.send(400, "text/plain", "No body"); return; }
    JsonDocument doc;
    if (deserializeJson(doc, server.arg("plain"))) { server.send(400, "text/plain", "Invalid JSON"); return; }
    AssistNowService& svc = AssistNowService::instance();
    String action = doc["action"] | "save";
    if (action == "clear") {
      svc.clearCredentials();
      uiRevision++;
      server.send(200, "text/plain", "GPS Assist cleared");
      return;
    }
    if (doc["ztpToken"].is<const char*>() && doc["ztpToken"].as<const char*>()[0]) {
      svc.setZtpToken(String(doc["ztpToken"].as<const char*>()));
    }
    if (doc["chipcode"].is<const char*>() && doc["chipcode"].as<const char*>()[0]) {
      svc.setChipcode(String(doc["chipcode"].as<const char*>()));
    }
    if (doc["orbitDays"].is<int>()) {
      int d = doc["orbitDays"].as<int>();
      if (d == 1 || d == 3 || d == 7) svc.setOrbitDays((uint8_t)d);
    }
    if (doc["autoSync"].is<bool>()) {
      svc.setAutoSync(doc["autoSync"].as<bool>());
    }
    uiRevision++;
    if (action == "sync") {
      if (!svc.isConfigured()) {
        server.send(400, "text/plain", "Enter ZTP Token first");
      } else if (WiFi.status() != WL_CONNECTED) {
        server.send(200, "text/plain", "Token saved (connect device to Wi-Fi to download orbits)");
      } else {
        svc.requestDownload(true);
        server.send(202, "text/plain", "Saved & Orbit Sync started");
      }
      return;
    }
    server.send(200, "text/plain", svc.isConfigured() ? "GPS Assist ZTP Token saved" : "GPS Assist settings saved");
  });
  server.on("/upload", HTTP_POST, handleUploadRoute);
  server.on("/config", HTTP_POST, handleConfig);
  server.on("/sensor", HTTP_POST, handleSensor);
  server.on("/export", HTTP_GET,  handleExportGPX);
  server.on("/activities", HTTP_GET, handleActivitiesPage);
  server.on("/download", HTTP_GET, handleDownloadFile);
  server.on("/log",    HTTP_GET,  [](){
    File f = SD_MMC.open("/ride.csv", "r"); if(!f){ server.send(404, "text/plain", "No SD log"); return; }
    server.sendHeader("Content-Disposition", "attachment; filename=ride.csv"); server.streamFile(f, "text/csv"); f.close();
  });
  server.on("/wifi", HTTP_GET, [](){
    JsonDocument doc;
    doc["connected"] = AsyncNavRouting::instance().isConnected();
    doc["state"] = (int)AsyncNavRouting::instance().getNetworkState();
    doc["status"] = AsyncNavRouting::instance().getStatusMessage();
    doc["routeStatus"] = AsyncNavRouting::instance().getRouteStatusMessage();
    doc["hotspotSsid"] = AsyncNavRouting::instance().getHotspotSsid();
    doc["ip"] = WiFi.localIP().toString();
    doc["rssi"] = WiFi.RSSI();
    String out; serializeJson(doc, out);
    server.send(200, "application/json", out);
  });
  server.on("/wifi/connect", HTTP_POST, [](){
    AsyncNavRouting::instance().requestConnectHotspot();
    server.send(200, "text/plain", "Connecting to hotspot...");
  });
  server.on("/wifi/disconnect", HTTP_POST, [](){
    AsyncNavRouting::instance().requestDisconnectHotspot();
    server.send(200, "text/plain", "Disconnected hotspot");
  });
  server.begin();
  // Turn Wi-Fi OFF before starting BLE/ANT+ so esp32-ant never collides with WIFI_STA (INT_WDT).
  // AsyncNavRouting brings WIFI_STA up after ANT+ head start or when Wi-Fi UI/transfer opens.
  WiFi.mode(WIFI_OFF);

  // 8. Start Bluetooth LE AFTER Wi-Fi & Display are up and running!
  bleBegin();
  bleHttp();

  // 9. Start Async Network Routing on Core 0
  AsyncNavRouting::instance().begin();
}

static uint32_t lastDispMs  = 0;


static File uploadFile;

static void handleSerialTransfer() {
  if (!Serial.available()) return;
  if (Serial.peek() != 'C' && Serial.peek() != 'S' && Serial.peek() != 'T') {
    while (Serial.available() && Serial.peek() != 'C' && Serial.peek() != 'S' && Serial.peek() != 'T') Serial.read();
    if (!Serial.available()) return;
  }
  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.startsWith("CMD:SYNC_TIME ") || line.startsWith("SYNC_TIME:") || line.startsWith("TIME:")) {
    int idx = line.indexOf(' ');
    if (idx < 0) idx = line.indexOf(':');
    time_t epoch = (time_t)strtoul(line.substring(idx + 1).c_str(), nullptr, 10);
    if (epoch > 1704067200) {
      struct timeval tv = { .tv_sec = epoch, .tv_usec = 0 };
      settimeofday(&tv, nullptr);
      RtcClock::instance().writeUtc(epoch, true, true);
      persistSystemTime(); // Instantly persist to RTC fast memory & NVS preferences
      struct tm local;
      localtime_r(&epoch, &local);
      Serial.printf("OK:TIME_SYNC %ld %02d:%02d:%02d\n",
                    (long)epoch, local.tm_hour, local.tm_min, local.tm_sec);
      uiRevision++;
    } else {
      Serial.println("ERR:INVALID_EPOCH");
    }
    return;
  }
  if (line == "CMD:PING") {
    Serial.println("PONG");
    return;
  }
  if (line == "CMD:BAT" || line == "CMD:BAT?" || line == "CMD:BAT_READ" || line.startsWith("CMD:BAT ") || line.startsWith("BAT:")) {
    String arg = line.startsWith("CMD:BAT ") ? line.substring(8) : (line.startsWith("BAT:") ? line.substring(4) : "");
    arg.trim();
    if (arg == "" || arg == "?" || arg == "READ") {
      updateBattery(true);
      Serial.printf("OK:BAT vbat=%.2fV pct=%d%% conn=%d chg=%d alert=%d raw_mv=%u\n",
                    batteryVoltage, batteryPercent, (int)batteryConnected, (int)batteryCharging, (int)batteryAlert,
                    analogReadMilliVolts(BAT_ADC_PIN));
      return;
    } else if (arg == "AUTO") {
      batteryManualOverride = false;
      updateBattery(true);
      Serial.printf("OK:BAT_AUTO vbat=%.2fV pct=%d%% conn=%d\n", batteryVoltage, batteryPercent, (int)batteryConnected);
    } else if (arg == "NONE" || arg == "DISCONNECT" || arg == "NO_BAT") {
      batteryManualOverride = true;
      batteryConnected = false;
      batteryCharging = false;
      batteryAlert = false;
      Serial.println("OK:BAT_NONE");
    } else if (arg == "CHG" || arg == "CHARGE") {
      batteryManualOverride = true;
      batteryConnected = true;
      batteryCharging = true;
      batteryAlert = false;
      Serial.println("OK:BAT_CHARGING");
    } else if (arg == "ALERT") {
      batteryManualOverride = true;
      batteryConnected = true;
      batteryCharging = false;
      batteryAlert = true;
      Serial.println("OK:BAT_ALERT");
    } else {
      int val = arg.toInt();
      batteryManualOverride = true;
      batteryConnected = true;
      batteryPercent = constrain(val, 0, 100);
      batteryCharging = false;
      batteryAlert = (batteryPercent <= 10);
      Serial.printf("OK:BAT_SET %d\n", batteryPercent);
    }
    uiRevision++;
    return;
  }
  if (line == "CMD:WEATHER" || line == "CMD:WEATHER?") {
    if (!(ride.gpsFixed && isfinite(ride.lat) && isfinite(ride.lon) && ride.lat != 0.0f)) {
      Serial.println("ERR:NO_GPS_FIX");
      return;
    }
    WeatherService::instance().fetchWeather((float)ride.lat, (float)ride.lon, true, true);
    const WeatherData& w = WeatherService::instance().getData();
    Serial.printf("OK:WEATHER valid=%d loc='%s' temp=%.1f feels=%.1f code=%d daily=%d\n",
                  (int)w.valid, w.locationName, w.curTemp, w.curFeelsLike, w.curWeatherCode, w.dailyCount);
    return;
  }
  if (line == "CMD:BENCH_RIDE") {
    if (rideStarted || activityFile || !sdOk || pendingFitSync.length() || shutdownDialog) {
      Serial.println("ERR:BENCH_BUSY"); return;
    }
    benchStarting = true;
    toggleRide();
    benchStarting = false;
    if (rideStarted && activityPath.startsWith("/bench-")) {
      benchRidePath = activityPath;
      Serial.printf("BENCH_START:%s\n", benchRidePath.c_str());
    } else Serial.println("ERR:BENCH_START");
    return;
  }
  if (line == "CMD:BENCH_DISCARD") {
    if (!rideStarted || !benchRidePath.startsWith("/bench-") || activityPath != benchRidePath) {
      Serial.println("ERR:NOT_BENCH"); return;
    }
    bool wasLocked = screenLocked;
    quickOpen = welcomeOpen = screenLocked = false;
    currentScreen = SCR_CONTROLS;
    activityEndConfirm = activityShortDiscardConfirm = true;
    quickTap(120,256);
    screenLocked = wasLocked;
    bool clean = !rideStarted && !SD_MMC.exists(benchRidePath) &&
      !SD_MMC.exists(companion(benchRidePath,".gpx")) &&
      !SD_MMC.exists(companion(benchRidePath,".csv")) &&
      !SD_MMC.exists(companion(benchRidePath,".journal"));
    Serial.printf("BENCH_DISCARDED:%d\n", int(clean));
    if (clean) benchRidePath = "";
    return;
  }
  if (line == "CMD:WIFI_TEST") {
    AsyncNavRouting::instance().requestTestInternet();
    return;
  }
  if (line == "CMD:BLE_SCAN") {
    Serial.printf("HRDBG scan=%d\n",bleRequest(1));return;
  }
  if (line == "CMD:BLE_WATCH" || line=="CMD:BLE_CAST") {
    int idx=-1,count=0;
    if(bleMutex){
      xSemaphoreTake(bleMutex,portMAX_DELAY);
      for(int j=0;j<bleFoundCount;j++)if((bleFound[j].profiles&1)&&bleApp(bleFound[j])==(line=="CMD:BLE_WATCH"?1:2)){idx=j;count++;}
      xSemaphoreGive(bleMutex);
    }
    Serial.printf("HRDBG matches=%d queued=%d\n",count,count==1 && bleRequest(2,idx));return;
  }
  if (line == "CMD:BLE_INFO") {
    if(!bleMutex)return;
    xSemaphoreTake(bleMutex,portMAX_DELAY);
    Serial.printf("HRDBG bleEn=%d antEn=%d antReady=%d busy=%d status=%s found=%d scan=%d adv=%d\n",
                  (int)bleEnabled,(int)antEnabled,(int)antReady,bleBusy,bleResult,bleFoundCount,
                  (int)(NimBLEDevice::getScan()?NimBLEDevice::getScan()->isScanning():0),
                  (int)(NimBLEDevice::getAdvertising()?NimBLEDevice::getAdvertising()->isAdvertising():0));
    for(int k=0;k<4;k++)if(sensCatBind[k].proto!=PROTO_NONE)Serial.printf("HRDBG bind[%d]=proto:%d name:%s antId:%u\n",k,(int)sensCatBind[k].proto,sensCatBind[k].name,(unsigned)sensCatBind[k].antDevNum);
    for(int j=0;j<bleFoundCount;j++)Serial.printf("HRDBG app=%d profile=%d\n",bleApp(bleFound[j]),bleFound[j].profiles);
    for(auto& s:bleSlots)if(s.peer.address[0])Serial.printf("HRDBG saved=%d link=%d pkts=%lu bpm=%d %s\n",bleApp(s.peer),s.connected,(unsigned long)s.hrPkts,s.connected&&bleFresh(s.hrMs)?s.hr:0,s.status);
    xSemaphoreGive(bleMutex);return;
  }
  if (line == "CMD:ANT_DBG") {
    Serial.printf("ANTPRIO fast=%d fresh=%u wifiPause=%d foot=%d\n",(int)antAcquiring.load(),freshAntMask(),(int)wifiAntPause.load(),isFootSport());
    Serial.printf("ANTDBG %s scan=%d adv=%d antChOpen=%d\n",
                  antGetDebugSummary().c_str(),
                  (int)(NimBLEDevice::getScan()?NimBLEDevice::getScan()->isScanning():0),
                  (int)(NimBLEDevice::getAdvertising()?NimBLEDevice::getAdvertising()->isAdvertising():0),
                  (int)sensScanCat);
    return;
  }
  if (line == "CMD:SYS_INFO") {
    Serial.printf("WIFI_LINK:%d TEST:%d RSSI:%d\n", WiFi.status()==WL_CONNECTED,
      int(AsyncNavRouting::instance().getHandshakeState()), (int)WiFi.RSSI());
    Serial.printf("LOOP_MAX_MS:%lu OVER_200MS:%lu CHECKPOINT:%lu SD_ERROR:%d DIM:%d MIN_INTERNAL:%u LARGEST_INTERNAL:%u STACK_FREE:%u\n",
      (unsigned long)maxLoopGapMs, (unsigned long)slowLoopCount, (unsigned long)checkpointSeq, int(recorderFault || journalFault),
      int(rideDimmed), (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
      (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
      (unsigned)uxTaskGetStackHighWaterMark(nullptr));
    Serial.printf("UPTIME_MS:%lu ANT_ENABLED:%d ANT_READY:%d\n", (unsigned long)millis(), (int)antEnabled, (int)antReady);
    Serial.printf("RESET_REASON:%d\n", (int)esp_reset_reason());
    Serial.printf("GPS_READY:%d\n", (int)gpsDataReady);
    Serial.printf("GPS_FIXED:%d\n", (int)ride.gpsFixed);
    Serial.printf("GPS_SATS:%u\n", startSatellites());
    Serial.printf("GPS_IN_VIEW:%u\n", (unsigned)geprcGps.satellitesInView);
    Serial.printf("GEPRC_SATS:%u\n", (unsigned)geprcGps.satellitesUsed);
    Serial.printf("GEPRC_PVT_AGE_MS:%lu\n", (unsigned long)(geprcGps.lastPvt ? (millis() - geprcGps.lastPvt) : 999999));
    Serial.printf("GEPRC_MSG_AGE_MS:%lu\n", (unsigned long)(geprcGps.lastMessage ? (millis() - geprcGps.lastMessage) : 999999));
    Serial.printf("TINYGPS_PASSED:%lu\n", (unsigned long)gps.passedChecksum());
    Serial.printf("TINYGPS_FAILED:%lu\n", (unsigned long)gps.failedChecksum());
    Serial.printf("COMPASS_READY:%d\n", (int)compass.ready);
    Serial.printf("COMPASS_HEADING:%.1f\n", compass.heading);
    Serial.printf("COMPASS_SAMPLE_AGE_MS:%lu\n", (unsigned long)(compass.lastSample ? (millis() - compass.lastSample) : 999999));
    Serial.printf("COMPASS_RAW:%d,%d,%d\n", compass.raw[0], compass.raw[1], compass.raw[2]);
    Serial.printf("IMU_READY:%d\n", (int)imu.isReady());
    Serial.printf("IMU_PITCH:%.2f\n", imu.pitchDeg);
    Serial.printf("IMU_GRADE_PERCENT:%.1f\n", imu.gradePercent);
    Serial.printf("BUTTONS_OK:%d\n", (int)buttonsOk);
    Serial.printf("CURRENT_SCREEN:%d\n", (int)currentScreen);
    Serial.printf("ALT_M:%.1f\n", ride.altM);
    Serial.printf("BARO_OK:%d\n", (int)isBaroAvailable);
    Serial.printf("SEA_LEVEL_PA:%.1f\n", dynamicSeaLevelPa);
    Serial.printf("ALT_MANUAL:%d PRESSURE_PA:%.1f AGE_MS:%lu\n", (int)userAltCalibrated, lastPressurePa, (unsigned long)(millis() - pressureSampleMs));
    Serial.printf("ALT_CALIBRATED:%d\n", (int)altCalibrated);
    Serial.printf("FREE_HEAP:%lu\n", (unsigned long)ESP.getFreeHeap());
    Serial.printf("FREE_PSRAM:%lu\n", (unsigned long)ESP.getFreePsram());
    Serial.printf("SCREEN_TIMEOUT_S:%d\n", screenTimeoutSec);
    Serial.printf("SCREEN_BLANKED:%d\n", (int)screenBlanked);
    Serial.printf("SCREEN_LOCKED:%d\n", (int)screenLocked);
    Serial.printf("RIDE_STARTED:%d\n", (int)rideStarted);
    Serial.printf("TOUCH_READY:%d TP_INT:%d IDLE_MS:%lu\n", (int)touchReady, digitalRead(4),
                  (unsigned long)(lastTouchActivityMs ? (millis() - lastTouchActivityMs) : 0));
    return;
  }
  if (line == "CMD:ALT_STATUS" || line == "ALT_STATUS") {
    int64_t ep = 0;
    bool epOk = isWallClockValid(ep);
    uint32_t nowMs = millis();
    uint32_t ageS = s_altRef.ageSeconds(ep, epOk, nowMs);
    float gpsAltOut = (ride.gpsFixed && gps.altitude.isValid() && gps.altitude.age() < 3000)
                        ? (float)gps.altitude.meters() : NAN;
    bool pvtFresh = geprcGps.lastPvt && (nowMs - geprcGps.lastPvt < 3000UL);
    float vAccOut = (pvtFresh && isfinite(geprcGps.vAccM) && geprcGps.vAccM < 500.0f) ? geprcGps.vAccM : NAN;
    float baroTempOut = (isBaroAvailable && isfinite(lastBaroTempC)) ? lastBaroTempC : NAN;
    Serial.printf("ALT_STATUS pressure=%.1f baseline=%.1f source=%s age_s=%ld stale=%d frozen=%d gps_alt=%.2f vAcc=%.2f sats=%u ride_alt=%.2f baro_temp_c=%.2f\n",
                  lastPressurePa,
                  s_altRef.seaLevelPa(),
                  speedtracer::baselineSourceName(s_altRef.source()),
                  (ageS == UINT32_MAX) ? -1L : (long)ageS,
                  (int)s_altRef.isStale(ep, epOk, nowMs),
                  (int)s_altRef.isFrozen(),
                  gpsAltOut,
                  vAccOut,
                  startSatellites(),
                  ride.altM,
                  baroTempOut);
    return;
  }
  if (line == "CMD:SEA_LEVEL_PA" || line == "SEA_LEVEL_PA") {
    Serial.printf("SEA_LEVEL_PA:%.1f\n", dynamicSeaLevelPa);
    return;
  }
  if (line == "CMD:IMU") {
    float ax, ay, az, gx, gy, gz;
    int16_t rax, ray, raz, rgx, rgy, rgz;
    imu.getPhysical(ax, ay, az, gx, gy, gz);
    imu.getRaw(rax, ray, raz, rgx, rgy, rgz);
    Serial.printf("IMU_READY:%d\n", (int)imu.isReady());
    Serial.printf("IMU_RAW_ACCEL:%d,%d,%d\n", rax, ray, raz);
    Serial.printf("IMU_RAW_GYRO:%d,%d,%d\n", rgx, rgy, rgz);
    Serial.printf("IMU_ACCEL_G:%.3f,%.3f,%.3f\n", ax, ay, az);
    Serial.printf("IMU_GYRO_DPS:%.2f,%.2f,%.2f\n", gx, gy, gz);
    Serial.printf("IMU_PITCH:%.2f\n", imu.pitchDeg);
    Serial.printf("IMU_ROLL:%.2f\n", imu.rollDeg);
    Serial.printf("IMU_OFFSET:%.2f,%.2f\n", imu.getPitchOffset(), imu.getRollOffset());
    Serial.printf("IMU_GRADE_PERCENT:%.1f\n", imu.gradePercent);
    return;
  }
  if (line == "CMD:IMU_ZERO" || line == "CMD:IMU_CALIBRATE") {
    bool ok = imu.calibrateLevel();
    Serial.printf("OK:IMU_CALIBRATE MODE:%s PITCH_OFFSET:%.2f ROLL_OFFSET:%.2f SUCCESS:%d\n",
                  imu.isFaceDown() ? "FACEDOWN" : "FACEUP",
                  imu.getPitchOffset(), imu.getRollOffset(), (int)ok);
    return;
  }
  if (line.startsWith("CMD:CAL_ALT") || line.startsWith("CMD:ALT_CAL") || line.startsWith("CMD:SET_ALT") || line == "CMD:CAL_ALT") {
    int split = line.indexOf(' ');
    String arg = split < 0 ? String("") : line.substring(split + 1);
    arg.trim();
    char *end = nullptr;
    float targetAlt = strtof(arg.c_str(), &end);
    if (!arg.length() || *end || rideStarted || !calibrateAltitudeTo(targetAlt)) {
      Serial.println("ERR:ALT_CAL check meters, active ride, pressure or storage");
      return;
    }
    Serial.printf("OK:ALT_CAL target=%.1fm alt=%.1fm seaLevelPa=%.1f\n", targetAlt, ride.altM, dynamicSeaLevelPa);
    uiRevision++;
    return;
  }
  if (line == "CMD:IMU_RESET") {
    imu.resetZero();
    Serial.printf("OK:IMU_RESET\n");
    return;
  }
  if (line == "CMD:I2C_SCAN") {
    Serial.println("I2C_SCAN_START");
    Serial.printf("Scanning Wire (SDA:%d, SCL:%d)...\n", COMPASS_SDA, COMPASS_SCL);
    int wireCount = 0;
    for (uint8_t a = 1; a < 127; a++) {
      Wire.beginTransmission(a);
      uint8_t err = Wire.endTransmission();
      if (err == 0) {
        Serial.printf("  Wire FOUND: 0x%02X\n", a);
        wireCount++;
      }
    }
    Serial.printf("Wire found %d devices\n", wireCount);

    Serial.printf("Scanning touchBus (SDA:%d, SCL:%d)...\n", 1, 3);
    int touchCount = 0;
    for (uint8_t a = 1; a < 127; a++) {
      touchBus.beginTransmission(a);
      uint8_t err = touchBus.endTransmission();
      if (err == 0) {
        Serial.printf("  touchBus FOUND: 0x%02X\n", a);
        touchCount++;
      }
    }
    Serial.printf("touchBus found %d devices\n", touchCount);
    // Probe 0x7E registers:
    Wire.beginTransmission(0x7E);
    Wire.write(0x00);
    uint8_t err7e = Wire.endTransmission();
    Serial.printf("0x7E write reg 0 err: %u\n", err7e);
    if (err7e == 0 && Wire.requestFrom(uint8_t(0x7E), uint8_t(1)) == 1) {
      Serial.printf("0x7E reg 0x00: 0x%02X\n", Wire.read());
    }

    Serial.printf("baroOk: %d (isBmp581:%d, bmpOk:%d)\n", (int)isBaroAvailable, (int)isBmp581, (int)bmpOk);
    Serial.println("I2C_SCAN_END");
    return;
  }
  if (line == "CMD:COMPASS_DEBUG") {
    float dbgPitchRad = 0.0f, dbgRollRad = 0.0f;
    bool dbgAtt = imu.getAttitudeRad(dbgPitchRad, dbgRollRad);
    Serial.printf("COMPASS_READY:%d\n", (int)compass.ready);
    Serial.printf("COMPASS_CALIBRATED:%d ZCAL:%d YAW_OFF:%.1f\n", (int)compass.calibrated, (int)compass.zCalibrated, compass.yawOffset);
    Serial.printf("COMPASS_HEADING:%.1f RAW_MAG:%.1f IMU_PR:%d (%.1f,%.1f)\n",
                  compass.heading, compass.lastRawMagHeading, (int)dbgAtt,
                  dbgPitchRad * (180.0f / PI), dbgRollRad * (180.0f / PI));
    Serial.printf("COMPASS_RAW:%d,%d,%d\n", compass.raw[0], compass.raw[1], compass.raw[2]);
    uint32_t sampleAge = compass.lastSample ? (millis() - compass.lastSample) : 999999;
    Serial.printf("COMPASS_SAMPLE_AGE_MS:%lu\n", (unsigned long)sampleAge);
    bool sysCheckOk = compass.ready && compass.lastSample && (sampleAge < 2000);
    Serial.printf("SYS_CHECK_OK:%d\n", (int)sysCheckOk);
    Wire.beginTransmission(0x0D);
    uint8_t probeErr = Wire.endTransmission();
    Serial.printf("I2C_PROBE_0x0D_ERR:%u\n", probeErr);
    Wire.beginTransmission(0x0D);
    Wire.write(0x06);
    Wire.endTransmission();
    if (Wire.requestFrom(uint8_t(0x0D), uint8_t(1)) == 1) {
      uint8_t st = Wire.read();
      Serial.printf("REG_0x06_STATUS:0x%02X (DRDY:%d OVL:%d DOR:%d)\n", st, st&1, (st>>1)&1, (st>>2)&1);
    } else {
      Serial.println("REG_0x06_READ_FAILED");
    }
    return;
  }
  if (line == "CMD:GPS_ID") {
    geprcGps.printChipInfo(gpsSerial, Serial);
    return;
  }
  if (line == "CMD:RTC_CHECK") {
    time_t rtcEp = 0; bool os = true;
    bool ok = RtcClock::instance().readUtc(rtcEp, os);
    time_t sysEp = time(nullptr);
    struct tm u = {}; gmtime_r(&sysEp, &u);
    Serial.printf("RTC_PRESENT:%d RTC_VALID:%d RTC_OS:%d RTC_BOOT_RESTORED:%d RTC_LIVE_TRUSTED:%d\n",
                  (int)RtcClock::instance().chipPresent, (int)ok, (int)os,
                  (int)RtcClock::instance().bootRestored, (int)RtcClock::instance().liveUtcTrusted);
    Serial.printf("RTC_UTC_EPOCH:%ld SYS_UTC_EPOCH:%ld SYS_UTC:%04d-%02d-%02dT%02d:%02d:%02dZ\n",
                  (long)rtcEp, (long)sysEp, u.tm_year + 1900, u.tm_mon + 1, u.tm_mday,
                  u.tm_hour, u.tm_min, u.tm_sec);
    return;
  }
  if (line == "CMD:ASSIST_STATUS") {
    AssistNowService::instance().printStatus(Serial);
    return;
  }
  if (line == "CMD:ASSIST_SYNC") {
    AssistNowService::instance().requestDownload(true);
    Serial.println("OK:ASSIST_SYNC_QUEUED");
    return;
  }
  if (line == "CMD:ASSIST_INJECT") {
    AssistNowService::instance().requestInject();
    Serial.println("OK:ASSIST_INJECT_QUEUED");
    return;
  }
  if (line.startsWith("CMD:ASSIST_CONFIG ")) {
    String rest = line.substring(18);
    rest.trim();
    int sp = rest.indexOf(' ');
    String ztp = (sp > 0) ? rest.substring(0, sp) : rest;
    String cc  = (sp > 0) ? rest.substring(sp + 1) : "";
    ztp.trim(); cc.trim();
    if (ztp != "-") AssistNowService::instance().setZtpToken(ztp);
    if (cc.length() > 0 && cc != "-") AssistNowService::instance().setChipcode(cc);
    Serial.printf("OK:ASSIST_CONFIG cfg=%d cc=%d\n",
                  (int)AssistNowService::instance().isConfigured(),
                  (int)AssistNowService::instance().isProvisioned());
    return;
  }
  if (line == "CMD:ASSIST_CLEAR") {
    AssistNowService::instance().clearCredentials();
    Serial.println("OK:ASSIST_CLEARED");
    return;
  }
  if (line.startsWith("CMD:ASSIST_SET_DL ")) {
    int cnt = constrain(line.substring(18).toInt(), 0, 65535);
    AssistNowService::instance().setMonthlyDownloads((uint16_t)cnt);
    Serial.printf("OK:ASSIST_DL_COUNT:%u/300\n", (unsigned)AssistNowService::instance().getMonthlyDownloads());
    return;
  }
  if (line == "CMD:GPS_LOG" || line.startsWith("CMD:GPS_LOG")) {
    Serial.println("START_GPS_LOG");
    uint32_t t0 = millis();
    while (millis() - t0 < 6000) {
      while (gpsSerial.available()) {
        uint8_t c = (uint8_t)gpsSerial.read();
        Serial.write(c);
        geprcGps.feed(c, gps);
      }
      if (Serial.available()) {
        while (Serial.available()) Serial.read();
        break;
      }
      delay(1);
    }
    Serial.println("\nEND_GPS_LOG");
    return;
  }
  if (line.startsWith("CMD:LIST_FILES ")) {
    String dir = line.substring(15);
    File d = SD_MMC.open(dir);
    if (!d || !d.isDirectory()) {
      Serial.println("ERR:NOT_DIR");
      return;
    }
    Serial.println("START_LIST");
    File entry = d.openNextFile();
    while (entry) {
      Serial.printf("%s %u\n", entry.name(), (unsigned int)entry.size());
      entry = d.openNextFile();
    }
    Serial.println("END_LIST");
    d.close();
    return;
  }
  if (line.startsWith("CMD:DELETE_FILE ")) {
    String path = line.substring(16);
    if (SD_MMC.remove(path)) {
      Serial.println("OK:DELETED");
      uiRevision++;
    } else {
      Serial.println("ERR:DELETE_FAILED");
    }
    return;
  }
  if (line.startsWith("CMD:READ_FILE ")) {
    String path = line.substring(14);
    File f = SD_MMC.open(path, FILE_READ);
    if (!f) {
      Serial.println("ERR:FILE_NOT_FOUND");
    } else {
      Serial.println("START_FILE");
      while (f.available()) {
        uint8_t b[256];
        int n = f.read(b, sizeof(b));
        Serial.write(b, n);
      }
      f.close();
      Serial.println("\nEND_FILE");
    }
    return;
  }
  if (line.startsWith("CMD:FILE_OPEN ")) {
    String path = line.substring(14);
    if (uploadFile) { uploadFile.flush(); uploadFile.close(); }
    int p = path.lastIndexOf('/');
    if (p > 0) {
      String dir = path.substring(0, p);
      SD_MMC.mkdir(dir);
    }
    SD_MMC.remove(path);
    uploadFile = SD_MMC.open(path, FILE_WRITE);
    if (!uploadFile) {
      Serial.println("ERR:OPEN_FAILED");
    } else {
      Serial.println("OK:OPEN");
    }
    return;
  }
    if (line.startsWith("CMD:HEX ")) {
    if (!uploadFile) {
      Serial.println("ERR:NO_FILE");
      return;
    }
    const char *hex = line.c_str() + 8;
    int hexLen = strlen(hex);
    uint8_t outBuf[256];
    int outLen = 0;
    auto hexVal = [](char c) -> int {
      if (c >= '0' && c <= '9') return c - '0';
      if (c >= 'a' && c <= 'f') return c - 'a' + 10;
      if (c >= 'A' && c <= 'F') return c - 'A' + 10;
      return -1;
    };
    for (int i = 0; i + 1 < hexLen && outLen < (int)sizeof(outBuf); i += 2) {
      int h1 = hexVal(hex[i]);
      int h2 = hexVal(hex[i + 1]);
      if (h1 >= 0 && h2 >= 0) {
        outBuf[outLen++] = (uint8_t)((h1 << 4) | h2);
      }
    }
    if (outLen > 0) {
      uploadFile.write(outBuf, outLen);
      Serial.println("K");
    } else {
      Serial.println("ERR:HEX");
    }
    return;
  }
  if (line.startsWith("CMD:CHUNK ")) {
    int length = line.substring(10).toInt();
    if (!uploadFile) {
      Serial.println("ERR:NO_FILE");
      return;
    }
    Serial.println("READY");
    int readBytes = 0;
    uint8_t buf[1024];
    uint32_t startMs = millis();
    while (readBytes < length && millis() - startMs < 3000) {
      int avail = Serial.available();
      if (avail > 0) {
        int toRead = min((uint32_t)avail, (uint32_t)(length - readBytes));
        toRead = min((uint32_t)toRead, (uint32_t)sizeof(buf));
        int n = Serial.readBytes((char*)buf, toRead);
        if (n > 0) {
          uploadFile.write(buf, n);
          readBytes += n;
          startMs = millis();
        }
      } else {
        delay(1);
      }
    }
    if (readBytes == length) {
      Serial.println("K");
    } else {
      Serial.printf("ERR:CHUNK %d/%d\n", readBytes, length);
    }
    return;
  }
  if (line == "CMD:WIFI_CONNECT") {
    AsyncNavRouting::instance().requestConnectHotspot();
    Serial.println("OK:WIFI_CONNECTING");
    return;
  }
  if (line == "CMD:WIFI_DISCONNECT") {
    AsyncNavRouting::instance().requestDisconnectHotspot();
    Serial.println("OK:WIFI_DISCONNECTED");
    return;
  }
  if (line.startsWith("CMD:WIFI_CONFIG ")) {
    String rest = line.substring(16);
    int sp = rest.indexOf(' ');
    String ssid = (sp >= 0) ? rest.substring(0, sp) : rest;
    String pass = (sp >= 0) ? rest.substring(sp + 1) : "";
    AsyncNavRouting::instance().setHotspotCredentials(ssid.c_str(), pass.c_str());
    Serial.println("OK:WIFI_CONFIG_SAVED");
    return;
  }
  if (line.startsWith("CMD:NAV_ROUTE ")) {
    String rest = line.substring(14);
    int sp = rest.indexOf(' ');
    if (sp > 0) {
      float dLat = rest.substring(0, sp).toFloat();
      float dLon = rest.substring(sp + 1).toFloat();
      AsyncNavRouting::instance().requestRoute(dLat, dLon);
      Serial.printf("OK:NAV_ROUTING %.6f,%.6f\n", dLat, dLon);
    }
    return;
  }
  if (line == "CMD:NAV_STATUS") {
    Serial.printf("NAV_STATUS: net=%d tbt_nav=%d turns=%d cur_turn=%d dist=%.1fm msg='%s'\n",
                  (int)AsyncNavRouting::instance().getNetworkState(),
                  (int)AsyncNavRouting::instance().isNavigating(),
                  (int)AsyncNavRouting::instance().getTotalTurns(),
                  (int)AsyncNavRouting::instance().getCurrentTurnIndex(),
                  AsyncNavRouting::instance().getDistanceToNextTurnM(),
                  AsyncNavRouting::instance().getStatusMessage());
    return;
  }
  if (line.startsWith("CMD:NAV_TEST ")) {
    String u = line.substring(13); u.trim();
    double la = 0.0, lo = 0.0;
    int hc = 0;
    bool ok = extractLatLonFromText(u, la, lo);
    if (!ok) ok = expandMapsShortLink(u, la, lo, hc);
    Serial.printf("NAV_TEST: ok=%d http=%d lat=%.6f lon=%.6f\n", (int)ok, hc, la, lo);
    return;
  }
  if (line == "CMD:STRAVA_STATUS") {
    StravaSyncService::instance().printDebugStatus(Serial);
    return;
  }
  if (line.startsWith("CMD:STRAVA_TEST ")) {
    String p = line.substring(16); p.trim();
    bool started = StravaSyncService::instance().startUpload(p);
    Serial.printf("STRAVA_TEST_STARTED: %d path=%s\n", (int)started, p.c_str());
    return;
  }
  if (line == "CMD:FILE_CLOSE") {
    if (uploadFile) {
      uploadFile.flush();
      uploadFile.close();
    }
    uiRevision++;
    Serial.println("OK:CLOSED");
    return;
  }
}

void loop() {
  static uint32_t lastLoopMs = 0;
  uint32_t loopMs = millis();
  if (lastLoopMs && rideStarted) {
    uint32_t gap = loopMs - lastLoopMs;
    maxLoopGapMs = max(maxLoopGapMs, gap);
    if (gap > 200) ++slowLoopCount;
  }
  lastLoopMs = loopMs;
  static uint32_t s_lastTimePersist = 0;
  if (millis() - s_lastTimePersist >= 300000UL) {
    s_lastTimePersist = millis();
    persistSystemTime();
  }

  static uint32_t s_lastCrashCtxMs = 0;
  if (millis() - s_lastCrashCtxMs >= 1000UL) {
    s_lastCrashCtxMs = millis();
    SystemLogs::recordCrashCtx((uint8_t)homePage, (uint8_t)currentScreen, rideStarted,
                               (uint8_t)WiFi.getMode(), WiFi.status() == WL_CONNECTED,
                               antReady, s_activeTlsTag.load());
  }
  handleSerialTransfer();

  // Core 1 Sync with Core 0 Network Routing pipeline
  AsyncNavRouting::instance().updateCore1Sync();
  AsyncNavRouting::instance().expireTurnAlert();
  static uint32_t s_lastTimeReq = 0;
  if (time(nullptr) < 1704067200 && millis() - s_lastTimeReq >= 2000UL) {
    s_lastTimeReq = millis();
    if (Serial) {
      Serial.println("REQ:TIME_SYNC");
    }
  }
  // Power-aware Wi-Fi control (keep SoftAP & background scans off during offline workouts and GPS cold start)
  // Only bring up SoftAP (WIFI_AP_STA) on explicit portal / Mobile Hotspot QR screens.
  // Keeping SoftAP off during StravaSync Direct Upload / FIT picker / Home Wi-Fi QR saves ~25 KB internal SRAM
  // and avoids WIFI_AP_STA transitions colliding with esp32-ant (INT_WDT).
  bool softApPage = (quickOpen && quickDetail == 6) ||
      (welcomeOpen && !screenBlanked && !screenLocked &&
       ((homePage == HOME_SETTINGS && settingsPage == SET_PORTAL) ||
        ((homePage == HOME_STRAVSYNC || archiveShareOpen) && archiveShareMode == 1 && !isPhoneHotspotConnected())));
  bool portalPage = softApPage ||
      (welcomeOpen && !screenBlanked && !screenLocked &&
       ((homePage == HOME_STRAVSYNC || archiveShareOpen) && (archiveShareMode == 1 || archiveShareMode == 2)));
  softApRequested = softApPage;
  if (portalPage && !screenLocked && !screenBlanked) openPortal();
  if (portalUntil && !portalActive()) { portalUntil = 0; softApRequested = false; }
  bool wifiUiOpen = (quickOpen && quickDetail == 1) || (welcomeOpen && !screenBlanked &&
      (homePage == HOME_WEATHER || homePage == HOME_GPS_ASSIST || homePage == HOME_STRAVSYNC || homePage == HOME_MAP_SEARCH));
  static uint32_t networkUseMs = 0;
  if (wifiUiOpen || (!rideStarted && WiFi.status() == WL_CONNECTED)) networkUseMs = millis();
  if (pendingFitSync.length()) {
    if (rideStarted || millis() - syncRequestedMs > 60000UL) {
      SystemLogs::instance().logWarning("Sync deferred - retry in Strava");
      pendingFitSync = "";
    } else if (WiFi.status() == WL_CONNECTED && !StravaSyncService::instance().isUploading()) {
      StravaSyncService::instance().startUpload(pendingFitSync);
      pendingFitSync = "";
    }
  }
  bool transfer = pendingFitSync.length() || AsyncNavRouting::instance().isFetchingRoute() ||
      WeatherService::instance().isFetching() || StravaSyncService::instance().isUploading() ||
      AssistNowService::instance().isDownloading();
  bool bootWifiPending = !rideStarted && !freshAntMask() && !antUiWantsScan() &&
                         AsyncNavRouting::instance().isBootAutoConnectPending();
  bool idleTimeout = millis() - networkUseMs > 60000UL;
  bool quiet = !transfer && !portalActive() && !wifiUiOpen && !bootWifiPending &&
               (rideStarted || antUiWantsScan() || freshAntMask() || idleTimeout ||
                ((gpsWaiting || screenBlanked) && !networkUseMs));
  AsyncNavRouting::instance().setWorkoutQuietRadio(quiet);

  // Keep CPU at steady 240 MHz so I2C touch / LEDC backlight / UI wake transitions never glitch
  bool activeHeroAnim = (welcomeOpen && !quickOpen && homePage == HOME_SENSORS && sensorsGuideSubpage >= 1 && sensorsGuideSubpage <= 4 &&
                         sensCatBind[sensorsGuideSubpage - 1].proto != PROTO_NONE && sensorsDetailPage == 0);
  uint32_t loopDelayMs = 10;
  if (screenBlanked || (screenLocked && lockScreenMode == LOCK_HERO)) {
    loopDelayMs = (screenBlanked && !rideStarted && digitalRead(4) != LOW) ? 32 : 12;
  } else if (touchScrolling || isScrollingActive() || gpsWaiting || gpsRadarInspector ||
             countdownStart || countdownGoStart || (digitalRead(4) == LOW) || activeHeroAnim) {
    loopDelayMs = 1;
  }
  delay(loopDelayMs);
  bleReadings();
  SystemLogs::instance().logSensorAcquisition(freshAntMask(),
    bleSlotHrReady | (bleSlotSpeedReady<<1) | (bleSlotCadReady<<2) | (bleSlotPowerReady<<3));
  if (sensScanCat > 0 && (!welcomeOpen || quickOpen || homePage != HOME_SENSORS || sensorsGuideSubpage != sensScanCat || screenBlanked || screenLocked)) {
    sensorsStopAutoScan();
  }
  pollPowerUi();
  {
    float estMa = 80.0f;
    if (!screenBlanked) {
      estMa += 15.0f + ((rideDimmed ? min(15, int(brightnessPercent)) : int(brightnessPercent)) * 0.85f);
      if (!screenLocked && (rideStarted || isScrollingActive())) estMa += 45.0f;
    }
    wifi_mode_t wm = WiFi.getMode();
    if (wm != WIFI_OFF) {
      estMa += ((wm & WIFI_MODE_STA) && (WiFi.status() == WL_CONNECTED || AsyncNavRouting::instance().isFetchingRoute())) ? 105.0f : 70.0f;
    }
    if (gpsDataReady || gpsWaiting) estMa += 30.0f;
    if (bleCount() > 0 || blePhoneConnected()) estMa += 15.0f;
    s_batEstimatedLoadMa = estMa;
  }
  updateBattery();
  SystemLogs::instance().update();
  saveBrightnessIfNeeded();
  // GPS feed
  while (gpsSerial.available()){gpsByteMs=millis();geprcGps.feed(gpsSerial.read(),gps);}
  static uint32_t lastNmeaCount=0, validGpsMs=0;
  if(gps.passedChecksum()!=lastNmeaCount){lastNmeaCount=gps.passedChecksum();validGpsMs=millis();}
  bool sessionPaused = rideStarted && (ridePaused || autoPaused);
  // Only the activity pipeline and acquisition screen need 5 Hz.
  bool gpsHighRateNeeded = AsyncNavRouting::instance().isNavigating() || gpsWaiting || gpsRadarInspector || (rideStarted && !sessionPaused);
  bool handheld = AsyncNavRouting::instance().isNavigating() ||
      (welcomeOpen && !screenBlanked && (homePage == HOME_MAPS || homePage == HOME_MAP_SEARCH));
  uint16_t gpsRateMs = gpsHighRateNeeded ? 200 : ((sessionPaused || handheld) ? 1000 :
                          (screenBlanked ? 5000 : 2000));
  uint32_t gpsFreshMs = max<uint32_t>(3000UL, (uint32_t)gpsRateMs * 2UL + 1500UL);

  gpsDataReady=(validGpsMs && millis()-validGpsMs<gpsFreshMs) ||
    (geprcGps.lastMessage && millis()-geprcGps.lastMessage<gpsFreshMs);
  // Seed the system clock from fresh GPS UTC, then let it keep ticking through signal loss.
  static uint32_t clockSyncMs=0;
  if(gps.date.isValid() && gps.time.isValid() && gps.date.age()<gpsFreshMs && gps.time.age()<gpsFreshMs &&
     (clockSyncMs==0 || millis()-clockSyncMs>=60000) && gps.date.year()>=2024){
    int64_t ep = RtcClock::utcCalendarToEpoch(gps.date.year(), gps.date.month(), gps.date.day(),
                                              gps.time.hour(), gps.time.minute(), gps.time.second());
    if (ep >= 1704067200LL) {
      time_t epoch = (time_t)ep;
      timeval tv={};tv.tv_sec=epoch;settimeofday(&tv,nullptr);clockSyncMs=millis();
      RtcClock::instance().writeUtc(epoch, true, false);
      persistSystemTime();
    }
  }
  RtcClock::instance().pollSntpSync();
  AssistNowService::instance().update(
    WiFi.status() == WL_CONNECTED,
    AsyncNavRouting::instance().isFetchingRoute() || WeatherService::instance().isFetching(),
    rideStarted || gpsWaiting
  );
  uint8_t gpsDynModel = (sportMode == SPORT_WALK) ? 3 : 0;
  geprcGps.poll(gpsSerial, gpsDynModel, gpsRateMs);

  bool idleBlank = screenBlanked && !rideStarted && !gpsWaiting && !AsyncNavRouting::instance().isNavigating();
  bool imuWakeNeeded = !screenBlanked || compass.calibrating || (rideStarted && !sessionPaused);
  imu.setStandby(!imuWakeNeeded);
  if (imu.isReady()) {
    float curSpeedMps = (speedAvailable() ? ride.speedKmh : 0.0f) * (1000.0f / 3600.0f);
    bool curSpeedValid = speedAvailable();
    imu.update(curSpeedMps, curSpeedValid, sportMode == SPORT_RUN, rideStarted && !sessionPaused);
    if (imu.isReady()) {
      ride.gradePercent = imu.gradePercent;
      if (!sessionPaused) {
        ride.stepCount = imu.getStepCount();
        ride.stepCadenceSpm = imu.getCadenceSpm();
        ride.strideLengthM = imu.getStrideLengthM();
        ride.walkingPaceMinKm = imu.getPaceMinPerKm();
      }
    }
  }
  float imuPitchRad = 0.0f, imuRollRad = 0.0f;
  bool imuAttOk = imu.getAttitudeRad(imuPitchRad, imuRollRad);
  compass.update(!sessionPaused && !idleBlank, imuAttOk, imuPitchRad, imuRollRad);

  // Only one distance source per interval. Reset both anchors on handoff.
  static uint32_t previousSource = 0, previousTurns = 0;
  bool wheelActive = sportMode == SPORT_RIDE && wheelSource &&
                     cfg.wheelCircumM >= 0.5f && cfg.wheelCircumM <= 3.0f;
  uint32_t source = (rideStarted && !sessionPaused && wheelActive) ? wheelSource : 0;
  if (source != previousSource) {
    distAnchorLat = distAnchorLon = 0;
  } else if (source) {
    uint32_t turns = wheelTurns - previousTurns;
    if (turns && turns <= 500) {
      distAccum += turns * cfg.wheelCircumM * 0.001f;
      ride.distanceKm = distAccum;
    }
  }
  previousSource = source;
  previousTurns = wheelTurns;

  if (gps.location.isValid() && gps.location.isUpdated()) {
    uint32_t nowMs = millis();
    double rawLatD = (geprcGps.lastValidPvtMs && (nowMs - geprcGps.lastValidPvtMs < gpsFreshMs) && fabs(geprcGps.latDeg) > 0.0001)
                     ? geprcGps.latDeg : gps.location.lat();
    double rawLonD = (geprcGps.lastValidPvtMs && (nowMs - geprcGps.lastValidPvtMs < gpsFreshMs) && fabs(geprcGps.lonDeg) > 0.0001)
                     ? geprcGps.lonDeg : gps.location.lng();
    float nLat = (float)rawLatD, nLon = (float)rawLonD;

    // Strict outdoor fix quality gate: require PDOP/HDOP, hAccM, and >=4 satellites used
    bool goodFixQuality = true;
    if (geprcGps.lastPvt && (nowMs - geprcGps.lastPvt < gpsFreshMs)) {
      goodFixQuality = (geprcGps.pdop <= 3.6f) && (geprcGps.hAccM <= 22.0f) && (geprcGps.satellitesUsed >= 4);
    } else if (gps.hdop.isValid() && (gps.hdop.age() < gpsFreshMs)) {
      goodFixQuality = (gps.hdop.hdop() <= 3.5f) && (startSatellites() >= 4);
    } else {
      goodFixQuality = (startSatellites() >= 4);
    }

    if (!goodFixQuality) {
      if (lastGoodGpsMs > 0 && (nowMs - lastGoodGpsMs) > 6000UL) {
        gpsSettleCount = 0;
        trackDropoutPending = true;
      }
    } else {
      if (lastGoodGpsMs > 0 && (nowMs - lastGoodGpsMs) > 6000UL) {
        gpsSettleCount = 0;
        trackDropoutPending = true;
      }
      lastGoodGpsMs = nowMs;

      // Re-acquisition settling gate: require 2 coherent fixes (3 after a >6s dropout) within <=20m
      uint8_t reqSettle = trackDropoutPending ? 3 : 2;
      if (gpsSettleCount == 0) {
        pendingSettleLat = nLat;
        pendingSettleLon = nLon;
        gpsSettleCount = 1;
      } else if (gpsSettleCount < reqSettle) {
        float settleM = haversineKm(pendingSettleLat, pendingSettleLon, nLat, nLon) * 1000.0f;
        if (settleM <= 20.0f) {
          pendingSettleLat = nLat;
          pendingSettleLon = nLon;
          gpsSettleCount++;
        } else {
          pendingSettleLat = nLat;
          pendingSettleLon = nLon;
          gpsSettleCount = 1;
        }
      }
    }
    uint8_t reqSettleNow = trackDropoutPending ? 3 : 2;
    bool gpsSettled = goodFixQuality && (gpsSettleCount >= reqSettleNow);
    s_gpsQualityOk = goodFixQuality;
    s_gpsSettledNow = gpsSettled;

    // Physical movement envelope per sport (rejects indoor/urban multipath teleports & 56-94 km/h walk spikes)
    float maxSportJumpKmh = (sportMode == SPORT_WALK) ? 15.0f : ((sportMode == SPORT_RUN) ? 28.0f : 75.0f);
    float maxBurstM       = (sportMode == SPORT_WALK) ? 18.0f : ((sportMode == SPORT_RUN) ? 35.0f : 100.0f);

    if (ride.gpsFixed && gpsSettled) {
      AssistNowService::instance().recordFixLocation(nLat, nLon, gps.altitude.isValid() ? (float)gps.altitude.meters() : 0.0f);
    }

    if (rideStarted && !ridePaused && !autoPaused && gpsSettled) {
      static uint32_t lastDistCommitMs = 0;

      // Anchor holds its position until distance exceeds displacement threshold,
      // preventing fractional sub-metre noise while seamlessly capturing walking steps (~0.5 to 1.5 m/s).
      if (distAnchorLat == 0.0f || distAnchorLon == 0.0f) {
        distAnchorLat = nLat;
        distAnchorLon = nLon;
        lastDistCommitMs = nowMs;
        lastAltM = ride.altM;
      } else {
        float delta = haversineKm(distAnchorLat, distAnchorLon, nLat, nLon);
        uint32_t dtMs = nowMs - lastDistCommitMs;
        float dtSec = dtMs > 0 ? (dtMs / 1000.0f) : 1.0f;
        float impliedSpeedKmh = (dtSec > 0.05f) ? ((delta / dtSec) * 3600.0f) : 0.0f;

        if (trackDropoutPending && dtSec >= 30.0f && (delta * 1000.0f) >= 40.0f) {
          // Recovering far from pre-dropout exit across an indoor dead zone: re-anchor cleanly without fake teleport distance
          distAnchorLat = nLat;
          distAnchorLon = nLon;
          lastDistCommitMs = nowMs;
        } else {
          // Current speed check (GPS or BLE sensor)
          float curSpd = ride.speedKmh > 0.0f ? ride.speedKmh : (gps.speed.isValid() && gps.speed.age() < 3000 ? (float)gps.speed.kmph() : 0.0f);
          if (!isFootSport() && bleSpeedReady) curSpd = max(curSpd, bleSpeed);

          bool plausibleJump = (impliedSpeedKmh <= maxSportJumpKmh) && !(dtSec <= 4.5f && (delta * 1000.0f) > maxBurstM);
          bool hasMoved = (delta >= 0.0010f) && plausibleJump;
          float minMotionSpd = (sportMode == SPORT_WALK) ? 0.2f : ((sportMode == SPORT_RUN) ? 0.3f : 0.6f);
          bool isMotion = (curSpd >= minMotionSpd) || (impliedSpeedKmh >= minMotionSpd);

          if (hasMoved && isMotion) {
            if (!source) distAccum += delta;
            ride.distanceKm = distAccum;
            distAnchorLat = nLat;
            distAnchorLon = nLon;
            lastDistCommitMs = nowMs;

            // Grade: alt change / horizontal distance (only over >= 5m and when altitude is valid)
            if (delta >= 0.005f && altitudeAvailable()) {
              if (!isfinite(lastAltM)) {
                lastAltM = ride.altM;
              } else {
                float altDelta = ride.altM - lastAltM;
                float rawGrade = (altDelta / (delta * 1000.0f)) * 100.0f;
                ride.gradePercent = constrain((0.65f * ride.gradePercent) + (0.35f * rawGrade), -30.0f, 30.0f);
                lastAltM = ride.altM;
              }
            }

          } else if (dtMs > 3000) {
            // Keep time anchor fresh so dtSec does not explode while stationary
            lastDistCommitMs = nowMs;
          }
        }
      }
    }
    if (gpsSettled) {
      preciseLat = rawLatD;
      preciseLon = rawLonD;
      lastLat = ride.lat = nLat;
      lastLon = ride.lon = nLon;
    }
    ride.gpsFixed = gps.location.isValid() && (gps.location.age() < gpsFreshMs) && goodFixQuality;

    // Update nav
    if (gpsSettled && ride.gpsFixed && AsyncNavRouting::instance().isNavigating()) {
      // TinyGPS can still flag a pending NMEA update while UBX supplies the position.
      static uint32_t lastNavFixMs=0;
      uint32_t stamp=geprcGps.lastValidPvtMs && nowMs-geprcGps.lastValidPvtMs<gpsFreshMs
                     ? geprcGps.lastValidPvtMs : nowMs-gps.location.age();
      if(stamp!=lastNavFixMs){
        lastNavFixMs=stamp;
        AsyncNavRouting::instance().updateTBT(rawLatD,rawLonD);
      }
    } else if (gpsSettled && nav.hasDestination) {
      nav.remainDistKm = haversineKm(nLat, nLon, nav.destLat, nav.destLon);
      nav.bearingDeg   = bearingTo(nLat, nLon, nav.destLat, nav.destLon);
    }

    // Track breadcrumb every 3s via 1-point lookahead detour & physical-velocity filter
    if (rideStarted && !ridePaused && !autoPaused && gpsSettled && (nowMs - lastTrackMs > 3000)) {
      auto isSegmentImpossible = [&](float aLat, float aLon, uint32_t aMs, float bLat, float bLon, uint32_t bMs) -> bool {
        if (aMs == 0 || bMs <= aMs) return false;
        float dtS = (bMs - aMs) / 1000.0f;
        float dM  = haversineKm(aLat, aLon, bLat, bLon) * 1000.0f;
        float kmh = (dtS > 0.1f) ? ((dM / 1000.0f) / (dtS / 3600.0f)) : 0.0f;
        if (dtS <= 4.5f && dM > maxBurstM) return true;
        if (kmh > maxSportJumpKmh) return true;
        return false;
      };

      if (lastTrackCommitMs == 0) {
        lastTrackMs = nowMs;
        trackDropoutPending = false;
        commitTrackPoint(nLat, nLon, ride.altM, ride.elapsedSec, nowMs, false, time(nullptr));
      } else if (!candTrackValid) {
        if (!isSegmentImpossible(lastTrackLat, lastTrackLon, lastTrackCommitMs, nLat, nLon, nowMs)) {
          float dtPrevS = (nowMs - lastTrackCommitMs) / 1000.0f;
          float dPrevM  = haversineKm(lastTrackLat, lastTrackLon, nLat, nLon) * 1000.0f;
          candTrackValid = true;
          candTrackLat = nLat;
          candTrackLon = nLon;
          candTrackAlt = ride.altM;
          candTrackSec = ride.elapsedSec;
          candTrackMs = nowMs;
          candTrackEpoch = time(nullptr);
          candTrackBreakSeg = (trackDropoutPending && dtPrevS >= 30.0f && dPrevM >= 40.0f);
          lastTrackMs = nowMs;
        }
      } else {
        // Evaluate buffered candidate between last committed track point and incoming point
        float d_lc = haversineKm(lastTrackLat, lastTrackLon, candTrackLat, candTrackLon) * 1000.0f;
        float d_cp = haversineKm(candTrackLat, candTrackLon, nLat, nLon) * 1000.0f;
        float d_lp = haversineKm(lastTrackLat, lastTrackLon, nLat, nLon) * 1000.0f;
        float dt_lc = max(0.5f, (candTrackMs - lastTrackCommitMs) / 1000.0f);
        float dt_cp = max(0.5f, (nowMs - candTrackMs) / 1000.0f);
        float v_lc = (d_lc / 1000.0f) / (dt_lc / 3600.0f);
        float v_cp = (d_cp / 1000.0f) / (dt_cp / 3600.0f);

        bool detourSpike = (d_lc > 12.0f && d_cp > 12.0f && d_lp < 0.48f * (d_lc + d_cp));
        bool burstSpike  = (dt_lc <= 4.5f && d_lc > maxBurstM) || (v_lc > maxSportJumpKmh);
        bool bounceSpike = (v_cp > maxSportJumpKmh && (v_lc > (isFootSport() ? 8.0f : 25.0f) || d_lc > 40.0f));

        if (detourSpike || burstSpike || bounceSpike) {
          // Drop the erratic candidate; test incoming point cleanly against last committed point
          candTrackValid = false;
          candTrackBreakSeg = false;
          if (!isSegmentImpossible(lastTrackLat, lastTrackLon, lastTrackCommitMs, nLat, nLon, nowMs)) {
            float dtPrevS = (nowMs - lastTrackCommitMs) / 1000.0f;
            float dPrevM  = haversineKm(lastTrackLat, lastTrackLon, nLat, nLon) * 1000.0f;
            candTrackValid = true;
            candTrackLat = nLat;
            candTrackLon = nLon;
            candTrackAlt = ride.altM;
            candTrackSec = ride.elapsedSec;
            candTrackMs = nowMs;
            candTrackEpoch = time(nullptr);
            candTrackBreakSeg = (trackDropoutPending && dtPrevS >= 30.0f && dPrevM >= 40.0f);
            lastTrackMs = nowMs;
          }
        } else {
          // Verified by both neighbors -> commit buffered candidate and promote incoming point
          commitTrackPoint(candTrackLat, candTrackLon, candTrackAlt, candTrackSec, candTrackMs, candTrackBreakSeg, candTrackEpoch);
          trackDropoutPending = false;
          candTrackValid = false;
          candTrackBreakSeg = false;
          if (!isSegmentImpossible(lastTrackLat, lastTrackLon, lastTrackCommitMs, nLat, nLon, nowMs)) {
            candTrackValid = true;
            candTrackLat = nLat;
            candTrackLon = nLon;
            candTrackAlt = ride.altM;
            candTrackSec = ride.elapsedSec;
            candTrackMs = nowMs;
            candTrackEpoch = time(nullptr);
          }
          lastTrackMs = nowMs;
        }
      }
    }
  } else if (!gps.location.isValid()) {
    ride.gpsFixed = false;
    s_gpsQualityOk = false;
    s_gpsSettledNow = false;
  }

  ride.gpsFixed = gps.location.isValid() && (gps.location.age() < gpsFreshMs) && s_gpsQualityOk;
  float maxSportSpeedKmh = (sportMode == SPORT_WALK) ? 15.0f : ((sportMode == SPORT_RUN) ? 28.0f : 75.0f);
  bool gpsSpeedTrusted = ride.gpsFixed && s_gpsSettledNow &&
                         (!geprcGps.lastPvt || (millis() - geprcGps.lastPvt >= gpsFreshMs) || (geprcGps.sAccKmh <= (isFootSport() ? 6.0f : 15.0f)));
  float rawGpsSpeed = (gpsSpeedTrusted && gps.speed.isValid() && gps.speed.age() < gpsFreshMs) ? (float)gps.speed.kmph() : 0.0f;

  // Reject impossible sport velocity spikes or huge 1-sample multipath jumps
  if (rawGpsSpeed > maxSportSpeedKmh) {
    rawGpsSpeed = s_filteredGpsSpeed;
  } else if (s_filteredGpsSpeed > 0.0f && fabsf(rawGpsSpeed - s_filteredGpsSpeed) > (isFootSport() ? 8.0f : 20.0f)) {
    rawGpsSpeed = s_filteredGpsSpeed;
  }

  // GPS noise deadzones:
  // In outdoor ride / walk: stationary jitter up to ~0.35 km/h (walking), 0.6 km/h (running) or 1.2 km/h (cycling)
  float speedDeadzone = (sportMode == SPORT_WALK) ? 0.35f : ((sportMode == SPORT_RUN) ? 0.6f : 1.2f);
  if (rawGpsSpeed < speedDeadzone) {
    rawGpsSpeed = 0.0f;
  }

  // Low-pass EMA filter on GPS speed to reject sudden 1-sample noise spikes
  if (!gpsSpeedTrusted) {
    // Decay smoothly on brief signal dropout without letting garbage 56-94 km/h spikes leak in
    s_filteredGpsSpeed *= 0.85f;
    if (s_filteredGpsSpeed < speedDeadzone) s_filteredGpsSpeed = 0.0f;
  } else if (rawGpsSpeed <= 0.0f) {
    s_filteredGpsSpeed = 0.0f;
  } else {
    if (s_filteredGpsSpeed <= 0.0f) {
      s_filteredGpsSpeed = rawGpsSpeed;
    } else {
      s_filteredGpsSpeed = (0.65f * s_filteredGpsSpeed) + (0.35f * rawGpsSpeed);
    }
  }
  ride.speedKmh = s_filteredGpsSpeed;
  // Indoors / no-GPS fallback for Walk & Run using live IMU cadence/stride speed
  if ((!ride.gpsFixed || !gpsSpeedTrusted) && isFootSport() && rideStarted && !ridePaused && !autoPaused &&
      imu.isReady() && imu.getCadenceSpm() > 0 && imu.stepSpeedKmh >= 0.5f) {
    ride.speedKmh = imu.stepSpeedKmh;
  }
  syncExternalSensorMetrics();
  sampleSensorHistory();

  // Auto-Pause & Auto-Resume Detection (3-tier filter with speed hysteresis, temporal & spatial confirmation)
  if (rideStarted && !ridePaused && autoPauseEnabled && (!benchRidePath.length() || activityPath != benchRidePath)) {
    float pauseSpeedThreshold = (sportMode == SPORT_WALK) ? 0.3f : ((sportMode == SPORT_RUN) ? 0.4f : 1.0f);
    float resumeSpeedThreshold = (sportMode == SPORT_WALK) ? 0.5f : ((sportMode == SPORT_RUN) ? 0.7f : 1.4f);
    const float highSpeedThreshold = (sportMode == SPORT_WALK) ? 2.5f : ((sportMode == SPORT_RUN) ? 4.0f : 6.0f);
    float curSpd = speedAvailable() ? ride.speedKmh : 0.0f;

    if (!autoPaused) {
      if (curSpd < pauseSpeedThreshold && millis() > autoPauseOverrideGraceMs) {
        if (nearZeroSpeedStartMs == 0) {
          nearZeroSpeedStartMs = millis();
        } else if (millis() - nearZeroSpeedStartMs >= (isFootSport() ? 5000 : 4000)) { // 5s buffer in run/walk
          autoPaused = true;
          autoPauseStartMs = millis();
          nearZeroSpeedStartMs = 0;
          autoResumeMovementStartMs = 0;
          autoPauseAnchorLat = (ride.gpsFixed && gps.location.isValid()) ? (float)gps.location.lat() : 0.0f;
          autoPauseAnchorLon = (ride.gpsFixed && gps.location.isValid()) ? (float)gps.location.lng() : 0.0f;
          flushPendingTrackCandidate();
          fitEvent(4); // Pause FIT event
          if (activityFile) checkpointSample(true);
          uiRevision++;
        }
      } else {
        nearZeroSpeedStartMs = 0;
      }
    } else {
      // Auto-resume check:
      // Require HDOP to be reasonable to prevent indoor multipath false triggers
      bool hdopAcceptable = (!gps.hdop.isValid() || gps.hdop.hdop() <= 5.5f);
      bool movingNow = (curSpd >= resumeSpeedThreshold) && (hdopAcceptable || wheelActive);

      if (!movingNow) {
        autoResumeMovementStartMs = 0;
      } else {
        if (autoResumeMovementStartMs == 0) {
          autoResumeMovementStartMs = millis();
        } else {
          uint32_t moveDuration = millis() - autoResumeMovementStartMs;

          // Check physical displacement from the pause location (eliminates stationary chair drift)
          float dispMeters = 0.0f;
          if (autoPauseAnchorLat != 0.0f && autoPauseAnchorLon != 0.0f && ride.gpsFixed && gps.location.isValid()) {
            dispMeters = haversineKm(autoPauseAnchorLat, autoPauseAnchorLon, (float)gps.location.lat(), (float)gps.location.lng()) * 1000.0f;
          }
          bool displacementOk = (dispMeters >= 3.5f) || (autoPauseAnchorLat == 0.0f);

          // Fast resume if moving fast (>= highSpeedThreshold for 800ms), standard resume (>= 1.0s sustained with > 3.5m displacement),
          // or foot-sport displaced >= 2.5m sustained for >= 600ms (prevents Ride GPS jitter false-resumes).
          bool highSpeedConfirm = (curSpd >= highSpeedThreshold && moveDuration >= 800);
          bool normalConfirm = (moveDuration >= 1000 && (displacementOk || wheelActive));
          bool footDisplaceConfirm = isFootSport() && (dispMeters >= 2.5f && moveDuration >= 600);
          if (footDisplaceConfirm) normalConfirm = true;

          if (highSpeedConfirm || normalConfirm) {
            autoPaused = false;
            autoResumeMovementStartMs = 0;
            nearZeroSpeedStartMs = 0;
            if (autoPauseStartMs > 0) {
              rideStartMs += (millis() - autoPauseStartMs);
              autoPauseStartMs = 0;
            }
            distAnchorLat = distAnchorLon = 0.0f;
            autoPauseAnchorLat = autoPauseAnchorLon = 0.0f;
            fitEvent(0); // Resume FIT event
            uiRevision++;
          }
        }
      }
    }
  } else if (!autoPauseEnabled && autoPaused) {
    autoPaused = false;
    if (autoPauseStartMs > 0) {
      rideStartMs += (millis() - autoPauseStartMs);
      autoPauseStartMs = 0;
    }
    nearZeroSpeedStartMs = 0;
    autoResumeMovementStartMs = 0;
    distAnchorLat = distAnchorLon = 0.0f;
    autoPauseAnchorLat = autoPauseAnchorLon = 0.0f;
    uiRevision++;
  }

  // Manual Pause Auto-Resume Detection Engine
  if (rideStarted && ridePaused) {
    if (s_manualResumePromptOpen) {
      // Auto-cancel / keep paused after 10s if unconfirmed
      if (millis() - s_manualResumePromptStartMs >= 10000UL) {
        s_manualResumePromptOpen = false;
        s_manualPauseAnchorLat = (ride.gpsFixed && gps.location.isValid()) ? (float)gps.location.lat() : 0.0f;
        s_manualPauseAnchorLon = (ride.gpsFixed && gps.location.isValid()) ? (float)gps.location.lng() : 0.0f;
        s_manualPauseStepsAnchor = imu.getStepCount();
        uiRevision++;
      }
    } else {
      static uint32_t s_lastManualPauseCheckMs = 0;
      if (millis() - s_lastManualPauseCheckMs >= 1000UL) {
        s_lastManualPauseCheckMs = millis();
        bool moved = false;

        // Check GPS movement (displacement >= 12m or speed >= 1.8 km/h with displacement >= 5m)
        if (s_manualPauseAnchorLat != 0.0f && s_manualPauseAnchorLon != 0.0f && ride.gpsFixed && gps.location.isValid()) {
          float dispM = haversineKm(s_manualPauseAnchorLat, s_manualPauseAnchorLon, (float)gps.location.lat(), (float)gps.location.lng()) * 1000.0f;
          float curSpd = speedAvailable() ? ride.speedKmh : 0.0f;
          if (dispM >= 12.0f || (curSpd >= 1.8f && dispM >= 5.0f)) {
            moved = true;
          }
        } else if (s_manualPauseAnchorLat == 0.0f && ride.gpsFixed && gps.location.isValid()) {
          s_manualPauseAnchorLat = (float)gps.location.lat();
          s_manualPauseAnchorLon = (float)gps.location.lng();
        }

        // Check IMU pedometer step delta (>= 10 steps)
        uint32_t curSteps = imu.getStepCount();
        if (s_manualPauseStepsAnchor == 0 && curSteps > 0) {
          s_manualPauseStepsAnchor = curSteps;
        } else if (curSteps > s_manualPauseStepsAnchor && (curSteps - s_manualPauseStepsAnchor) >= 10) {
          moved = true;
        }

        if (moved) {
          s_manualResumePromptOpen = true;
          s_manualResumePromptStartMs = millis();
          uiRevision++;
        }
      }
    }
  } else {
    s_manualResumePromptOpen = false;
  }

  static float filteredGpsAlt = 0.0f;

  // Barometer reading + GPS pressure calibration (iPhone-grade fusion with 7Semi BMP581 & BMP3XX support)
  static bool slowBaro = false;
  if (isBaroAvailable && isBmp581 && slowBaro != idleBlank) {
    if (bmp581.setODRFrequency(idleBlank ? BMP5_ODR_01_HZ : BMP5_ODR_50_HZ) == BMP5_OK)
      slowBaro = idleBlank;
    else isBaroAvailable = false;
  }
  uint32_t baroInterval = idleBlank ? 2000 : (sessionPaused ? 1000 : 100);
  if(isBaroAvailable && millis()-sensorMs > baroInterval){
    sensorMs=millis();
    float currentPressure = 0.0f;
    float currentTempC = NAN;
    bool readSuccess = false;

    if (isBmp581) {
      bmp5_sensor_data bData = {0, 0};
      if (bmp581.getSensorData(&bData) == BMP5_OK && isfinite(bData.pressure) && bData.pressure >= 30000.0f && bData.pressure <= 125000.0f) {
        currentPressure = bData.pressure;
        if (isfinite(bData.temperature) && bData.temperature >= -45.0f && bData.temperature <= 95.0f) {
          currentTempC = bData.temperature;
        }
        readSuccess = true;
      }
    } else {
      if(bmp.performReading() && isfinite(bmp.pressure) && bmp.pressure >= 30000.0f && bmp.pressure <= 125000.0f){
        currentPressure = bmp.pressure;
        if (isfinite(bmp.temperature) && bmp.temperature >= -45.0f && bmp.temperature <= 95.0f) {
          currentTempC = (float)bmp.temperature;
        }
        readSuccess = true;
      }
    }

    if(readSuccess){
      baroFailStreak = 0;
      lastPressurePa = currentPressure;
      lastBaroTempC = currentTempC;
      pressureSampleMs = millis();
      float effectivePressure = applyDynamicPressureCompensation(currentPressure);

      // Freeze baseline while recording (rideStarted && !ridePaused); unfreeze otherwise
      if (rideStarted && !ridePaused) {
        if (!s_altRef.isFrozen()) s_altRef.freeze();
      } else if (s_altRef.isFrozen()) {
        s_altRef.unfreeze();
      }

      // Expire manual/weather baselines on schedule and drain any weather update queued on Core 0
      {
        int64_t ep = 0;
        bool epOk = isWallClockValid(ep);
        speedtracer::BaselineChangeInfo expInfo;
        if (s_altRef.expireIfNeeded(ep, epOk, pressureSampleMs, &expInfo)) {
          syncLegacyAltitudeGlobals();
          logBaselineChange(expInfo);
        }
        float pendingWeather = s_pendingWeatherMslPa.exchange(0.0f, std::memory_order_acquire);
        if (pendingWeather >= 87000.0f && pendingWeather <= 112000.0f) {
          speedtracer::BaselineChangeInfo wInfo;
          if (s_altRef.updateFromWeather(pendingWeather, ep, epOk, pressureSampleMs, &wInfo)) {
            syncLegacyAltitudeGlobals();
            logBaselineChange(wInfo);
            saveSeaLevelPressure(dynamicSeaLevelPa);
          }
        }
      }

      // Single consolidated GPS altitude reference feed
      if (ride.gpsFixed && gps.altitude.isValid() && gps.altitude.age() < 2500) {
        speedtracer::GpsBaselineSample gSamp;
        gSamp.pressurePa = effectivePressure;
        gSamp.gpsAltM = (float)gps.altitude.meters();
        gSamp.satellites = (int)startSatellites();
        bool pvtFresh = geprcGps.lastPvt && (pressureSampleMs - geprcGps.lastPvt < 3000UL);
        gSamp.hasPvtVAcc = pvtFresh && isfinite(geprcGps.vAccM) && geprcGps.vAccM > 0.0f && geprcGps.vAccM < 500.0f;
        gSamp.vAccM = gSamp.hasPvtVAcc ? geprcGps.vAccM : NAN;
        gSamp.hdop = (gps.hdop.isValid() && gps.hdop.age() < 3000) ? (float)gps.hdop.hdop() : 99.0f;
        gSamp.pdop = pvtFresh ? geprcGps.pdop : 99.0f;
        gSamp.epochValid = isWallClockValid(gSamp.epochSec);
        gSamp.monoMs = pressureSampleMs;
        speedtracer::BaselineChangeInfo gInfo;
        if (s_altRef.pushGpsSample(gSamp, &gInfo)) {
          syncLegacyAltitudeGlobals();
          logBaselineChange(gInfo);
          saveSeaLevelPressure(dynamicSeaLevelPa);
        } else {
          syncLegacyAltitudeGlobals();
        }
      }

      if (altCalibrated && dynamicSeaLevelPa >= 87000.0f) {
        float rawBaroAlt = speedtracer::altitudeFromPressure(effectivePressure, dynamicSeaLevelPa);
        // Reject isolated spikes but reacquire after sustained displacement.
        static float candidate = NAN;
        static unsigned consistent = 0;
        if (hasLastBaroAlt && fabsf(rawBaroAlt - lastBaroAltM) > 5.0f) {
          consistent = fabsf(rawBaroAlt - candidate) < 1.5f ? consistent + 1 : 1;
          candidate = rawBaroAlt;
          if (consistent >= 4) hasLastBaroAlt = false;
        } else consistent = 0;
        if (!hasLastBaroAlt || consistent == 0) {
          consistent = 0;
          lastBaroAltM = hasLastBaroAlt ? (0.80f * lastBaroAltM + 0.20f * rawBaroAlt) : rawBaroAlt;
          hasLastBaroAlt = true;
          ride.altM = lastBaroAltM;
          if (rideStarted && !ridePaused && !autoPaused) {
            s_altRef.markRideAltitudeRecorded();
          }
        }
        // Maintain independent fixed-baseline pressure altitude for ride elevation gain/descent
        if (rideStarted) {
          if (s_rideElevSeaLevelPa < 87000.0f) {
            s_rideElevSeaLevelPa = dynamicSeaLevelPa;
          }
          float rawElevAlt = speedtracer::altitudeFromPressure(effectivePressure, s_rideElevSeaLevelPa);
          if (isfinite(rawElevAlt)) {
            s_rideElevTrackAltM = s_hasRideElevTrackAlt ? (0.80f * s_rideElevTrackAltM + 0.20f * rawElevAlt) : rawElevAlt;
            s_hasRideElevTrackAlt = true;
          }
        }
      } else if (ride.gpsFixed && gps.altitude.isValid() && gps.altitude.age() < 3000) {
        float rawAlt = (float)gps.altitude.meters();
        filteredGpsAlt = (!isfinite(filteredGpsAlt) || filteredGpsAlt == 0.0f) ? rawAlt : (0.80f * filteredGpsAlt + 0.20f * rawAlt);
        ride.altM = filteredGpsAlt;
      } else {
        ride.altM = NAN;
      }
    } else {
      if (baroFailStreak < 255) baroFailStreak++;
      if (baroFailStreak >= 10) {
        isBaroAvailable = false;
        bmpOk = false;
        uiRevision++;
      }
    }
  }

  // Periodic sensor probe (every 5 seconds)
  static uint32_t retryMs=0;
  if(millis()-retryMs > (idleBlank ? 30000UL : 5000UL)){
    retryMs=millis();
    if(!isBaroAvailable) { slowBaro = false; isBaroAvailable = beginBarometer(); }
    bool present=externalPresent(0x20);
    if(!present)buttonsOk=false;
    else if(!buttonsOk){buttonsOk=externalPresent(0x20) && buttons.begin_I2C(0x20,&Wire);if(buttonsOk)for(int i=0;i<4;i++)buttons.pinMode(i,INPUT_PULLUP);}
    if(compass.ready && compass.lastSample && millis()-compass.lastSample > 8000) compass.ready=false;
    else if(!compass.ready && externalPresent(0x0D)) compass.begin();
    if(!imu.isInitialized() && (externalPresent(0x6B) || externalPresent(0x6A))) imu.begin();
    if(!touchReady)initQuickTouch();
  }

  // Filtered GPS altitude fallback when barometer is offline
  if(!isBaroAvailable) {
    if (ride.gpsFixed && gps.altitude.isValid() && gps.altitude.age() < 3000) {
      float rawAlt = (float)gps.altitude.meters();
      if (filteredGpsAlt == 0.0f || !isfinite(filteredGpsAlt)) {
        filteredGpsAlt = rawAlt;
      } else {
        // Low-pass exponential moving average to reject GPS vertical noise jitter
        filteredGpsAlt = (0.80f * filteredGpsAlt) + (0.20f * rawAlt);
      }
      ride.altM = filteredGpsAlt;
    } else {
      ride.altM = NAN;
    }
  }

  // Symmetric 2.5m climb/descent hysteresis filter using fixed ride-start barometric baseline when available
  float elevSampleAltM = (isBaroAvailable && s_rideElevSeaLevelPa >= 87000.0f && s_hasRideElevTrackAlt)
                           ? s_rideElevTrackAltM
                           : ride.altM;
  if (rideStarted && !ridePaused && !autoPaused && altitudeAvailable() && isfinite(elevSampleAltM) && elevSampleAltM > -100.0f) {
    altHadValid = true;
    if (!s_elevInit) {
      s_elevMin = s_elevMax = s_descMin = s_descMax = elevSampleAltM;
      s_elevInit = true;
    } else {
      if (elevSampleAltM < s_elevMin) {
        s_elevMin = s_elevMax = elevSampleAltM;
      } else if (elevSampleAltM > s_elevMax) {
        if (elevSampleAltM - s_elevMin >= 2.5f) {
          ride.elevationGainM += (elevSampleAltM - s_elevMin);
          s_elevMin = s_elevMax = elevSampleAltM;
        } else {
          s_elevMax = elevSampleAltM;
        }
      } else if (s_elevMax - elevSampleAltM >= 2.0f) {
        s_elevMin = s_elevMax = elevSampleAltM;
      }

      if (elevSampleAltM > s_descMax) {
        s_descMax = s_descMin = elevSampleAltM;
      } else if (elevSampleAltM < s_descMin) {
        if (s_descMax - elevSampleAltM >= 2.5f) {
          ride.elevationLossM += (s_descMax - elevSampleAltM);
          s_descMax = s_descMin = elevSampleAltM;
        } else {
          s_descMin = elevSampleAltM;
        }
      } else if (elevSampleAltM - s_descMin >= 2.0f) {
        s_descMax = s_descMin = elevSampleAltM;
      }
    }
  }

  // Zero out GPS-derived slope jitter when stationary or moving under 2.0 km/h and no IMU is present
  if (!imu.isReady()) {
    if (ride.speedKmh < 2.0f) {
      ride.gradePercent = 0.0f;
    }
    if (!ride.gpsFixed) {
      ride.gradePercent = 0.0f;
    }
  }
  if(!ride.gpsFixed) {ride.lat=0;ride.lon=0;preciseLat=0.0;preciseLon=0.0;if(!AsyncNavRouting::instance().isNavigating())nav.remainDistKm=0;lastLat=0;lastLon=0;}

  static uint32_t lastVpTickMs = 0;
  uint32_t vpNowMs = millis();
  if (vpNowMs - lastVpTickMs >= 250UL) {
    float vpDtSec = lastVpTickMs ? ((vpNowMs - lastVpTickMs) * 0.001f) : 0.25f;
    lastVpTickMs = vpNowMs;
    if (!isFootSport() && !blePowerReady) {
      if (pressureSampleMs > 0 && lastPressurePa >= 50000.0f) {
        virtualPower.setAtmosphere(lastPressurePa);
      }
      float vpSpeedMps = speedAvailable() ? max(0.0f, ride.speedKmh * (1.0f / 3.6f)) : 0.0f;
      if (sensors.speedPhysical && vpNowMs - externalSensorMs < 5000) vpSpeedMps = max(0.0f, sensors.physSpeedKmh * (1.0f / 3.6f));
      if (bleSpeedReady) vpSpeedMps = max(0.0f, bleSpeed * (1.0f / 3.6f));

      // Derive road gradient strictly from barometric altitude delta over >= 10 m horizontal travel
      if (vpSpeedMps >= 0.8f && altitudeAvailable() && isfinite(ride.altM)) {
        vpHorizDistM += vpSpeedMps * min(vpDtSec, 2.0f);
        if (!isfinite(lastVpBaroAltM)) {
          lastVpBaroAltM = ride.altM;
          vpHorizDistM = 0.0f;
        } else if (vpHorizDistM >= 10.0f) {
          float rawBaroGrade = constrain(((ride.altM - lastVpBaroAltM) / vpHorizDistM) * 100.0f, -25.0f, 25.0f);
          baroRoadGradePct = (0.70f * baroRoadGradePct) + (0.30f * rawBaroGrade);
          lastVpBaroAltM = ride.altM;
          vpHorizDistM = 0.0f;
        }
      } else if (vpSpeedMps < 0.5f) {
        baroRoadGradePct *= 0.90f;
        if (fabsf(baroRoadGradePct) < 0.2f) baroRoadGradePct = 0.0f;
      }

      int vpCad = bleCadReady ? bleCad : ((sensors.cadencePhysical && vpNowMs - externalSensorMs < 5000) ? sensors.physCadenceRpm : 0);
      virtualPower.update(vpSpeedMps, baroRoadGradePct, vpCad, vpDtSec);
    } else if (isFootSport()) {
      virtualPower.reset();
    }
  }

  syncExternalSensorMetrics();
  sampleSensorHistory();
  ride.vo2est = cfg.maximumHR>cfg.restingHR && cfg.restingHR>=30 ? 15.3f*cfg.maximumHR/cfg.restingHR : 0; // HR-ratio population estimate, not a live measurement.

  if (activityRecording()) ride.elapsedSec = (millis() - rideStartMs) / 1000;
  // Sample only fresh, measured data, at one-second intervals.
  if(millis()-statsMs>=1000){uint32_t dt=millis()-statsMs;statsMs=millis();
    if(rideStarted && !ridePaused && !autoPaused){
      updateMaxSpeed(ride.speedKmh);
      // Sample sensor fields now, independently of the slower GPX lookahead filter.
      bool positionOk = ride.gpsFixed && s_gpsSettledNow && gps.location.age() < 1500;
      uint32_t previousPoints = activityPoints;
      fitPoint(positionOk ? preciseLat : NAN, positionOk ? preciseLon : NAN);
      if (activityPoints != previousPoints || !activityFile) archiveWriteCsvSample();
      if (activityFile && !checkpointSeq && !journalFault) checkpointSample();

      if(dt<=2000){
        float wKg = constrain(cfg.riderMassKg, 30.0f, 200.0f);
        float age = (cfg.ageYears >= 12.0f && cfg.ageYears <= 90.0f) ? cfg.ageYears : 28.0f;
        float addKcal = 0.0f;
        bool calTickOk = false;
        if(bleHRReady && bleHR >= 40 && bleHR <= 230){
          float kjM = -55.0969f + 0.6309f * bleHR + 0.1988f * wKg + 0.2017f * age;
          float kjF = -20.4022f + 0.4472f * bleHR - 0.1263f * wKg + 0.074f * age;
          float kj = (cfg.calorieSex == 1) ? kjM : ((cfg.calorieSex == 2) ? kjF : 0.5f * (kjM + kjF));
          addKcal = max(0.0f, kj / 4.184f) * ((float)dt / 60000.0f);
          calTickOk = true;
        } else if(!isFootSport() && (blePowerReady || virtualPowerActive) && ride.powerW > 0){
          // Mechanical work to metabolic burn (~24% gross human cycling efficiency => ~1 kcal per kJ)
          addKcal = (((float)ride.powerW / 1000.0f) + 0.018f) * ((float)dt / 1000.0f);
          calTickOk = true;
        } else if(speedAvailable() && ride.speedKmh >= 0.8f){
          float met = (sportMode == SPORT_WALK) ? constrain(2.0f + 0.65f * ride.speedKmh, 2.3f, 6.5f)
                    : ((sportMode == SPORT_RUN) ? constrain(4.0f + 0.90f * ride.speedKmh, 6.0f, 15.0f)
                                                : constrain(3.5f + 0.30f * ride.speedKmh, 3.5f, 12.0f));
          addKcal = (met * 3.5f * wKg / 200.0f) * ((float)dt / 60000.0f);
          calTickOk = true;
        }
        if(calTickOk){
          calorieEstimate += addKcal;
          calorieSeconds += dt / 1000;
        }
      }
      if(bleHRReady && bleHR > 0 && bleHR < 255){hrSum+=bleHR;hrSamples++;hrMax=max(hrMax,(int)bleHR);hrMin=min(hrMin,(int)bleHR);}
      if(!isFootSport() && (blePowerReady || virtualPowerActive) && ride.powerW >= 0){powerSum+=ride.powerW;powerSamples++;}
      if(isFootSport() && imu.isReady() && ride.stepCadenceSpm > 0){
        footCadSum += (uint64_t)ride.stepCadenceSpm;
        footCadSamples++;
        if(ride.stepCadenceSpm > footCadMax) footCadMax = ride.stepCadenceSpm;
      }
      if(!isFootSport() && (bleCadReady || (sensors.cadencePhysical && millis()-externalSensorMs<5000)) && ride.cadenceRpm > 0){
        bikeCadSum += (uint64_t)ride.cadenceRpm;
        bikeCadSamples++;
        if(ride.cadenceRpm > bikeCadMax) bikeCadMax = ride.cadenceRpm;
        if(dt <= 2000) bikeTotalCycles += ((float)ride.cadenceRpm * (float)dt) / 60000.0f;
      }
    }
  }

  if (activityRecording() && activityFile && millis()-checkpointMs >= 5000UL) checkpointSample();
  // Ride timer
  if (rideStarted && !ridePaused && !autoPaused) {
    ride.elapsedSec = (millis() - rideStartMs) / 1000;
    if (ride.elapsedSec > 0)
      ride.avgSpeedKmh = (distAccum / (float)ride.elapsedSec) * 3600.0f;
  }
  if (ride.powerW   > ride.maxPowerW)   ride.maxPowerW   = ride.powerW;

  // Intelligent Heading Fusion (Filtered Compass -> Locked GPS Course Over Ground)
  updateFusedHeading();

  // ── Buttons ───────────────────────────────────────────────────────────────

  updateBtn(rmtUp);  updateBtn(rmtDn);  updateBtn(rmtLt);  updateBtn(rmtRt);

  if (rmtLt.pressed || rmtRt.pressed || rmtUp.pressed || rmtDn.pressed) {
    lastTouchActivityMs = millis();
    if (screenBlanked) {
      wakeScreenFromSleep();
      rmtLt.pressed = rmtRt.pressed = rmtUp.pressed = rmtDn.pressed = false;
      return;
    }
  }

  // SEL (body) → switch screen

  // Remote LEFT → prev screen, Remote RIGHT → next screen
  if (buttonsOk) {
    if (rmtLt.pressed) { rmtLt.pressed = false; currentScreen = (Screen)(((int)currentScreen - 1 + SCR_COUNT) % SCR_COUNT); }
    if (rmtRt.pressed) { rmtRt.pressed = false; currentScreen = (Screen)(((int)currentScreen + 1) % SCR_COUNT); }
  } else {
    rmtLt.pressed = rmtRt.pressed = false;
  }

  // Remote UP/DN → zoom (map) or future use on dash
  if (rmtUp.pressed) {
    rmtUp.pressed = false;
    if (currentScreen == SCR_MAP) mapZoom = min((int)mapZoom+1, 5);
    else if (quickOpen && isLibrary() && librarySelection.length()) {
      archiveScroll = max(0, archiveScroll - 40);
      uiRevision++;
    }
  }
  if (rmtDn.pressed) {
    rmtDn.pressed = false;
    if (currentScreen == SCR_MAP) mapZoom = max((int)mapZoom-1, 1);
    else if (quickOpen && isLibrary() && librarySelection.length()) {
      int maxS = (homePage == HOME_ROUTES) ? 128 : ARCHIVE_MAX_SCROLL;
      archiveScroll = min(maxS, archiveScroll + 40);
      uiRevision++;
    }
  }

  // Body UP/DN → zoom on map too (mirrored for one-handed use)

  updateRideCountdown();

  // Preserve GNSS and map cadence. Dim only the backlight after inactivity.
  static uint32_t pauseBegan = 0;
  if (!sessionPaused) pauseBegan = 0;
  else if (!pauseBegan) pauseBegan = millis();
  bool dim = rideStarted && !screenBlanked && !quickOpen && !shutdownDialog &&
             !activityEndConfirm && !s_manualResumePromptOpen && !recorderFault && !journalFault && activityFile &&
             !AsyncNavRouting::instance().isTurnAlertActive() &&
             ((pauseBegan && millis()-pauseBegan > 30000UL) || (enduranceMode && currentScreen != SCR_MAP)) &&
             (millis() - lastTouchActivityMs > 30000UL) && (millis() - rideStartMs > 30000UL);
  if (dim != rideDimmed) {
    rideDimmed = dim;
    if (!screenBlanked) analogWrite(5, ((dim ? min(15, int(brightnessPercent)) : int(brightnessPercent))*255+50)/100);
  }

  // Web server
  if (portalActive() && !rideStarted && WiFi.getMode() != WIFI_OFF) server.handleClient();
  serviceAppRefresh();
  pollQuickTouch();
  serviceKineticScroll();

  if (rideStarted && activityPath.length() && !activityFile) recordingError();
  // Event-driven display refresh (halted completely while screenBlanked so LCD SPI sleeps without halting processes)
  bool liveMap = rideStarted && !quickOpen && !welcomeOpen && !screenLocked && currentScreen == SCR_MAP;
  bool fastAnim = touchScrolling || isScrollingActive() || gpsWaiting || gpsRadarInspector ||
                  countdownStart || countdownGoStart || StravaSyncService::instance().isUploading() ||
                  (welcomeOpen && !quickOpen && (homePage == HOME_COMPASS || homePage == HOME_HEARTRATE ||
                   (homePage == HOME_SENSORS && (sensScanPhase != SCAN_IDLE || bleIsWaiting() || sensorSliderDragging ||
                    (sensorsGuideSubpage >= 1 && sensorsGuideSubpage <= 4 && sensorsDetailPage == 0)))));
  // Leave CPU time for logging between expensive rotating vector redraws and idle screens.
  uint32_t frameMs = liveMap && !touchScrolling && !g_mapCache.hasPendingTiles ? 100 :
                     (screenLocked && lockScreenMode == LOCK_HERO ? 200 :
                      (fastAnim || g_mapCache.hasPendingTiles ? 16 : 50));
  if (!screenBlanked && millis() - lastDispMs >= frameMs) {
    lastDispMs = millis();

    float arcMinSpd = (sportMode == SPORT_WALK) ? 0.5f : ((sportMode == SPORT_RUN) ? 0.6f : 0.8f);
    float targetArcSpd = (ride.speedKmh >= arcMinSpd && activityRecording()) ? ride.speedKmh : 0.0f;
    bool dashActiveView = (!welcomeOpen && !quickOpen && !screenLocked && !autoPaused && !s_manualResumePromptOpen && rideStarted && currentScreen == SCR_DASH);
    uint32_t arcNow = millis();
    if (s_dashArcLastMs == 0) s_dashArcLastMs = arcNow;
    if (!dashActiveView) {
      s_dashArcSpeed = targetArcSpd;
      s_dashArcLastMs = arcNow;
    } else if (fabsf(s_dashArcSpeed - targetArcSpd) <= 0.08f) {
      s_dashArcSpeed = targetArcSpd;
      s_dashArcLastMs = arcNow;
    } else if (arcNow - s_dashArcLastMs >= 30) {
      float dtSec = (arcNow - s_dashArcLastMs) * 0.001f;
      float alpha = constrain(dtSec / 0.055f, 0.25f, 1.0f);
      s_dashArcSpeed += (targetArcSpd - s_dashArcSpeed) * alpha;
      if (fabsf(s_dashArcSpeed - targetArcSpd) <= 0.08f) s_dashArcSpeed = targetArcSpd;
      s_dashArcLastMs = arcNow;
    }
    bool arcAnimating = dashActiveView && (s_dashArcSpeed != targetArcSpd);

    struct UIState {
      uint32_t radarTick;
      uint32_t blinkTick;
      uint32_t minuteTick;
      uint32_t uiRev;
      uint32_t elapsedSec;
      uint32_t stepCount;
      float speedKmh, distanceKm, altM, destLat, destLon;
      int32_t latE6, lonE6, vLatE6, vLonE6;
      int cadence, power, heading, routeL, trackL;
      int16_t arcStep, promptSec, scrollPos;
      uint16_t hrVal, calKcal, navDist5;
      uint8_t screen, zoom, vZoom, theme, ble, wifiMode, wifiStatus, gpsFixed, gpsReady, sats;
      uint8_t aPaused, rPaused, endConf, batPct, batChg, batPhase;
      uint8_t locked, lockMode, lockM3, blanked, sensorMask, navActive, navTurn, tilePend, cadPhase;
      int8_t ctrlSlider;
    };
    int cHeading = (compass.ready && isfinite(compass.heading)) ? (int)roundf(compass.heading) : ride.heading;
    int16_t activeScroll = (int16_t)(quickOpen ? quickScroll : (welcomeOpen ? (homePage == HOME_APPS ? appsScroll : (homePage == HOME_SETTINGS ? settingsScroll : (homePage == HOME_ACTIVITY_SETTINGS ? activitySettingsScroll : archiveScroll))) : 0));
    float gaugeMax = (sportMode == SPORT_WALK) ? cfg.maxSpeedWalk : ((sportMode == SPORT_RUN) ? cfg.maxSpeedRun : cfg.maxSpeedRide);
    int16_t arcStep = (gaugeMax > 0.1f && activityRecording()) ? (int16_t)lroundf(1080.0f * constrain(s_dashArcSpeed / gaugeMax, 0.0f, 1.0f)) : 0;
    int16_t promptSec = (s_manualResumePromptOpen && rideStarted && ridePaused)
                      ? (int16_t)max(0, 10 - (int)((millis() - s_manualResumePromptStartMs) / 1000UL))
                      : -1;
    if (kbPressedKey >= 0 && (millis() - kbPressedMs >= 160UL)) {
      kbPressedKey = -1;
      uiRevision++;
    }
    if (bleQuickScanMs > 0 && (millis() - bleQuickScanMs >= 5000UL)) {
      bleQuickScanMs = 0;
      uiRevision++;
    }
    if (antQuickScanMs > 0 && (millis() - antQuickScanMs >= 5000UL)) {
      antQuickScanMs = 0;
      uiRevision++;
    }
    if (mapSaveToastMs > 0 && (millis() - mapSaveToastMs >= 2400UL)) {
      mapSaveToastMs = 0;
      mapSaveToastMsg = "";
      uiRevision++;
    }
    if (mapNavWaitingNet && AsyncNavRouting::instance().hasNoConnectableNetwork()) {
      AsyncNavRouting::instance().clearNoConnectableNetwork();
      mapNavWaitingNet = false;
      if (welcomeOpen && !quickOpen && homePage == HOME_MAPS && mapSavedView == 0) {
        mapOptionsOpen = false;
        mapSavePlaceKbOpen = false;
        mapSavedView = 3;
        uiRevision++;
      }
    } else if (mapNavWaitingNet && !AsyncNavRouting::instance().isFetchingRoute() &&
               (AsyncNavRouting::instance().isNavigating() || WiFi.status() == WL_CONNECTED)) {
      mapNavWaitingNet = false;
    }
    if (s_consecWdtCount && millis() > 30000UL) s_consecWdtCount = 0;
    bool needFastUi = (gpsWaiting || gpsRadarInspector || countdownStart || countdownGoStart ||
                       StravaSyncService::instance().isUploading() ||
                       ((welcomeOpen || quickOpen) && (homePage == HOME_COMPASS || homePage == HOME_HEARTRATE ||
                       (homePage == HOME_SENSORS && (sensScanPhase != SCAN_IDLE || bleIsWaiting() || sensorSliderDragging)))) ||
                       isScrollingActive());
    bool tbtFlashing = AsyncNavRouting::instance().isTurnAlertActive();
    bool needBlink = (batteryAlert || (rideStarted && !ridePaused && !autoPaused) || !ride.gpsFixed || !bleReady || tbtFlashing);
    uint32_t sensNow = millis();
    uint8_t sensorMask =
      (bleHRReady ? 1 : 0) |
      (bleSpeedReady ? 2 : 0) |
      (bleCadReady ? 4 : 0) |
      (blePowerReady ? 8 : 0) |
      ((blePhoneConnected() || bleCount() > 0) ? 16 : 0) |
      ((antReady && ((antHRMs && sensNow - antHRMs < 5000) || (antSpeedMs && sensNow - antSpeedMs < 5000) || (antCadMs && sensNow - antCadMs < 5000) || (antPowerMs && sensNow - antPowerMs < 5000))) ? 32 : 0);
    bool showSpatial = (!welcomeOpen && currentScreen == SCR_MAP) ||
                       (welcomeOpen && !quickOpen && (homePage == HOME_MAPS || homePage == HOME_COMPASS));
    bool showAlt = (!welcomeOpen && (currentScreen == SCR_DASH || currentScreen == SCR_METRICS)) ||
                   (welcomeOpen && !quickOpen && homePage == HOME_COMPASS) ||
                   (screenLocked && lockScreenMode == LOCK_HERO && rideStarted);
    UIState curState = {
      (uint32_t)(needFastUi ? (millis() / 32) : (arcAnimating ? (millis() / 30) : (g_mapCache.hasPendingTiles ? (millis() / 32) : 0))),
      (uint32_t)(needBlink ? (millis() / (tbtFlashing ? 200 : 500)) : 0),
      (uint32_t)(time(nullptr) / 60),
      uiRevision,
      ride.elapsedSec,
      ride.stepCount,
      bleSpeedReady ? bleSpeed : ride.speedKmh, ride.distanceKm, showAlt ? floorf(ride.altM + 0.5f) : 0.0f, nav.destLat, nav.destLon,
      showSpatial ? (int32_t)llround(preciseLat * 1e6) : 0, showSpatial ? (int32_t)llround(preciseLon * 1e6) : 0,
      showSpatial ? (int32_t)llround(mapViewerLat * 1e6) : 0, showSpatial ? (int32_t)llround(mapViewerLon * 1e6) : 0,
      bleCadReady ? bleCad : ride.cadenceRpm, blePowerReady ? blePower : ride.powerW, showSpatial ? cHeading : 0, routeLen, trackLen,
      arcStep, promptSec, activeScroll,
      (uint16_t)(bleHRReady ? bleHR : 0),
      (uint16_t)(calorieSeconds > 0 ? lroundf(calorieEstimate) : 0),
      (uint16_t)(AsyncNavRouting::instance().getDistanceToNextTurnM() / 5.0f),
      (uint8_t)(welcomeOpen ? (int)homePage : (int)currentScreen), (uint8_t)mapZoom, (uint8_t)mapViewerZoom,
      (uint8_t)darkTheme, (uint8_t)bleCount(),
      (uint8_t)WiFi.getMode(), (uint8_t)WiFi.status(), (uint8_t)ride.gpsFixed, (uint8_t)gpsDataReady, (uint8_t)startSatellites(),
      (uint8_t)autoPaused, (uint8_t)ridePaused, (uint8_t)(activityEndConfirm ? (activityShortDiscardConfirm ? 2 : 1) : 0),
      (uint8_t)batteryPercent, (uint8_t)batteryCharging,
      (uint8_t)(batteryCharging ? ((millis() / 600) % 5) : 0),
      (uint8_t)screenLocked, (uint8_t)lockScreenMode, (uint8_t)lockMetric3, (uint8_t)screenBlanked, sensorMask,
      (uint8_t)AsyncNavRouting::instance().isNavigating(),
      AsyncNavRouting::instance().getCurrentTurnIndex(),
      (uint8_t)g_mapCache.hasPendingTiles,
      (uint8_t)((quickOpen || (!welcomeOpen && currentScreen == SCR_DASH && !isFootSport())) ? cadenceAnimPhase() : 0),
      (int8_t)controlSliderOffset
    };
    static UIState prevState = {};
    if (memcmp(&curState, &prevState, sizeof(UIState)) == 0) return;
    prevState = curState;
    if(drawLifecycleScreen()){
      if (!lifecycleUnchanged) { drawGlobalNav(); drawAppRefresh(); display.refresh(); }
      return;
    }
    if(quickOpen){drawQuickSettings();drawGlobalNav();drawAppRefresh();display.refresh();return;}
    if(s_manualResumePromptOpen && rideStarted && ridePaused){
      drawManualResumePromptScreen();
      drawGlobalNav();
      drawAppRefresh();
      display.refresh();
      return;
    }
    if(autoPaused && rideStarted){
      drawAutoPauseScreen();
      drawGlobalNav();
      drawAppRefresh();
      display.refresh();
      return;
    }
    switch (currentScreen) {
      case SCR_DASH:     drawDashScreen();             break;
      case SCR_METRICS:  drawMetricsScreen();          break;
      case SCR_MAP:      drawMapScreen();              break;
      case SCR_CONTROLS: drawActivityControlsScreen(); break;
      default: break;
    }
    drawGlobalNav();
    drawAppRefresh();
    if (rideStarted && (recorderFault || journalFault || !activityFile)) {
      display.fillRect(0, 0, 240, 25, 0xB800);
      centeredLabel(0, 6, 240, !activityFile ? "NOT RECORDING" : recorderFault ? "SD STREAM ERROR" : "SD CHECKPOINT ERROR", 1, 0xFFFF);
    }
    display.refresh();
  }
}
