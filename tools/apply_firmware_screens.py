import os

def update_firmware():
    for base in ['firmware/src', 'schematikIO-Export/src']:
        fw_path = os.path.join(base, 'firmware.cpp')
        with open(fw_path, 'r', encoding='utf-8') as f:
            fw = f.read()

        # 1. State variables near line 377
        old_vars = '''static float    distAccum    = 0;
float           distAnchorLat = 0.0f, distAnchorLon = 0.0f;'''

        new_vars = '''static float    distAccum    = 0;
float           distAnchorLat = 0.0f, distAnchorLon = 0.0f;
bool            autoPauseEnabled = true;
bool            autoPaused = false;
uint32_t        autoPauseStartMs = 0;
uint32_t        nearZeroSpeedStartMs = 0;
uint32_t        autoPauseOverrideGraceMs = 0;
int             controlSliderOffset = 0;
bool            controlSliderDragging = false;
int             controlSliderStartX = 0;'''

        if old_vars in fw:
            fw = fw.replace(old_vars, new_vars, 1)
            print(f'1. Added state variables in {fw_path}')
        else:
            print(f'Warning: old_vars not found in {fw_path}')

        # 2. Forward declaration
        old_decl = '''static void  drawDashScreen();
static void  drawMapScreen();'''

        new_decl = '''static void  drawDashScreen();
static void  drawMetricsScreen();
static void  drawMapScreen();
static void  drawActivityControlsScreen();
static void  drawAutoPauseScreen();'''

        if old_decl in fw:
            fw = fw.replace(old_decl, new_decl, 1)
            print(f'2. Added forward declarations in {fw_path}')
        else:
            print(f'Warning: old_decl not found in {fw_path}')

        # 3. saveActivity() and activityRecording()
        old_save = '''static void saveActivity() {
  if(activityFile){bool ok=fitFinish();archiveFinish(ok);activityMessage=ok?"Saved "+String(activityPoints)+" FIT points":"FIT save failed";}
  else activityMessage="No open activity to save";
  rideStarted=false;
  resetMaxSpeedTracker();
  resetFusedHeading();
  uiRevision++;
}
static bool activityEndConfirm = false;
#include "quick_settings.h"
static bool activityRecording(){return rideStarted && !ridePaused;}'''

        new_save = '''static void saveActivity() {
  if(activityFile){bool ok=fitFinish();archiveFinish(ok);activityMessage=ok?"Saved "+String(activityPoints)+" FIT points":"FIT save failed";}
  else activityMessage="No open activity to save";
  rideStarted=false;
  autoPaused=false;
  controlSliderOffset=0;
  controlSliderDragging=false;
  resetMaxSpeedTracker();
  resetFusedHeading();
  uiRevision++;
}
static bool activityEndConfirm = false;
#include "quick_settings.h"
static bool activityRecording(){return rideStarted && !ridePaused && !autoPaused;}'''

        if old_save in fw:
            fw = fw.replace(old_save, new_save, 1)
            print(f'3. Updated saveActivity and activityRecording in {fw_path}')
        else:
            print(f'Warning: old_save not found in {fw_path}')

        # 4. Replace drawDashScreen() and drawMetricsScreen() up to drawMapScreen()
        # Let's find the exact text from `static void drawDashScreen() {` to `static const float zoomRadiusKm[]`
        dash_start = fw.find('static void drawDashScreen() {')
        map_marker = fw.find('static const float zoomRadiusKm[] = {0, 4.0f, 1.5f, 0.5f, 0.2f, 0.08f};')
        if dash_start != -1 and map_marker != -1:
            new_dash_and_metrics = '''static void drawDashScreen() {
  statusBar();

  // Floating values layout (Frame 27 - AMOLED black background)
  uint16_t fgCol = uiFg();
  uint16_t mutedCol = uiMuted();

  // Top Row: AVG (Left) and MAX (Right)
  label(18, 38, "AVG", 1, mutedCol);
  label(18, 48, (ride.elapsedSec ? (runningMode ? paceText(ride.avgSpeedKmh) : String(ride.avgSpeedKmh, 1)) : String("--")), 2, fgCol);
  label(192, 38, "MAX", 1, mutedCol);
  label(180, 48, (ride.elapsedSec ? (runningMode ? paceText(ride.maxSpeedKmh) : String(ride.maxSpeedKmh, 1)) : String("--")), 2, fgCol);

  // Center Circular Arc Gauge (cx = 120, cy = 103, radius = 62, 270 deg sweep)
  const int cx = 120, cy = 103;
  uint16_t arcBg = darkTheme ? 0x2945 : 0xCE79;
  for (int d = 135; d <= 405; d++) {
    float a = radians((float)d);
    float ca = cosf(a), sa = sinf(a);
    for (int r = 59; r <= 64; r++) {
      display.drawPixel(cx + (int)lroundf(r * ca), cy + (int)lroundf(r * sa), arcBg);
    }
  }

  // Active Progress Arc
  float spVal = ride.speedKmh;
  float gaugeMax = runningMode ? cfg.maxSpeedRun : cfg.maxSpeedRide;
  int fillSpan = (int)(270.0f * constrain(spVal / gaugeMax, 0.0f, 1.0f));
  for (int d = 135; d <= 135 + fillSpan; d++) {
    float a = radians((float)d);
    float ca = cosf(a), sa = sinf(a);
    for (int r = 59; r <= 64; r++) {
      display.drawPixel(cx + (int)lroundf(r * ca), cy + (int)lroundf(r * sa), TEAL);
    }
  }

  // Bike / Run Icon inside Arc
  if (runningMode) drawCustomIcon(display, 107, 58, TEAL, CustomIcon::runIcon, 26, 18);
  else drawBikeIcon(display, 107, 58, TEAL);

  // Large Speed Digits & Unit inside Arc
  String sp = speedAvailable() ? (runningMode ? paceText(ride.speedKmh) : String(ride.speedKmh, 1)) : (runningMode ? String("0:00") : String("0.0"));
  centeredLabel(40, 84, 160, sp, 3, fgCol);
  centeredLabel(40, 122, 160, (ride.gpsFixed || (!runningMode && (bleSpeedReady || (sensors.speedPhysical && millis() - externalSensorMs < 5000)))) ? (runningMode ? "MIN/KM" : "KM/H") : "NO DATA", 1, mutedCol);

  // Complications Row (Frame 27: 3 columns at y = 158..180)
  // Col 1: Distance
  String distStr = (rideStarted || activityPoints ? String(ride.distanceKm, 2) : String("--"));
  centeredLabel(10, 158, 64, distStr, 2, fgCol);
  centeredLabel(10, 175, 64, "DISTANCE (KM)", 0, mutedCol);

  // Col 2: Total Time
  centeredLabel(78, 158, 84, durationText(), 2, fgCol);
  centeredLabel(78, 175, 84, "TOTAL TIME", 0, mutedCol);

  // Col 3: Gradient
  String gradStr = (ride.gpsFixed && trackLen > 1 ? String(ride.gradePercent, 0) + "%" : String("--"));
  centeredLabel(166, 158, 64, gradStr, 2, fgCol);
  centeredLabel(166, 175, 64, "GRADIENT", 0, mutedCol);

  // Heart Rate Row (Frame 27: y = 201..245)
  label(18, 208, "AVG", 1, mutedCol);
  label(18, 222, (hrSamples ? String(hrSum / hrSamples) : String("--")), 2, fgCol);

  // Center HR Pill (w = 116, h = 44, R = 22)
  int hrVal = bleHRReady ? bleHR : 0;
  int zone = calcHrZone(hrVal);
  const HrZoneColors &zc = HR_ZONE_PALETTES[zone - 1];
  uint16_t hrPillBg = darkTheme ? 0x0A20 : 0xDFF0;
  uint16_t hrPillFg = darkTheme ? 0x7FE0 : 0x0540;
  display.fillRoundRect(62, 201, 116, 44, 22, hrPillBg);
  drawHeartIcon(display, 76, 214, hrPillFg);
  label(104, 212, bleHRReady ? String(hrVal) : "--", 3, hrPillFg);

  label(192, 208, "MAX", 1, mutedCol);
  label(188, 222, (hrSamples ? String(hrMax) : String("--")), 2, fgCol);

  // Zone text and pointer
  uint16_t zoneCol = darkTheme ? zc.textDark : zc.textLight;
  centeredLabel(60, 255, 120, "ZONE " + String(zone), 1, zoneCol);

  int segCenters[5] = {35, 78, 120, 162, 205};
  int ptrX = segCenters[constrain(zone - 1, 0, 4)];
  display.fillTriangle(ptrX - 4, 267, ptrX + 4, 267, ptrX, 272, zoneCol);

  // 5-Segment Colored Bar at y = 278..282
  display.fillRoundRect(17, 278, 38, 4, 2, 0x4208); // Zone 1: Grey
  display.fillRoundRect(59, 278, 39, 4, 2, 0x0353); // Zone 2: Blue
  display.fillRoundRect(101, 278, 39, 4, 2, 0x7FE0); // Zone 3: Green
  display.fillRoundRect(143, 278, 39, 4, 2, 0xFA60); // Zone 4: Amber
  display.fillRoundRect(186, 278, 38, 4, 2, 0xF800); // Zone 5: Red
}

static void drawMetricsScreen() {
  statusBar();
  uint16_t fgCol = uiFg();
  uint16_t mutedCol = uiMuted();
  uint16_t cardBg = darkTheme ? 0x18C3 : 0xEF5D;

  // Row 1 (y = 38, h = 54): Two 108x54 pills
  uint16_t spdBg = darkTheme ? 0x09A5 : 0xCFF7;
  uint16_t spdFg = darkTheme ? 0x475F : 0x0395;
  display.fillRoundRect(8, 38, 108, 54, 27, spdBg);
  String sp = speedAvailable() ? (runningMode ? paceText(ride.speedKmh) : String(ride.speedKmh, 1)) : (runningMode ? String("0:00") : String("0.0"));
  centeredLabel(8, 50, 108, sp, 3, spdFg);

  int hrVal = bleHRReady ? bleHR : 0;
  int zone = calcHrZone(hrVal);
  const HrZoneColors &zc = HR_ZONE_PALETTES[zone - 1];
  uint16_t hrPillBg = darkTheme ? zc.bgDark : zc.bgLight;
  uint16_t hrPillFg = darkTheme ? zc.textDark : zc.textLight;
  display.fillRoundRect(124, 38, 108, 54, 27, hrPillBg);
  drawHeartIcon(display, 138, 54, hrPillFg);
  label(162, 50, bleHRReady ? String(hrVal) : "--", 3, hrPillFg);

  // Row 2 (y = 102, h = 54): Calories Card (224x54)
  display.fillRoundRect(8, 102, 224, 54, 27, cardBg);
  const int calCx = 38, calCy = 129;
  uint16_t ringBg = darkTheme ? 0x31A6 : 0xD69A;
  for (int d = 0; d < 360; d += 6) {
    float a = radians((float)d);
    float ca = cosf(a), sa = sinf(a);
    for (int r = 13; r <= 15; r++) display.drawPixel(calCx + (int)(r * ca), calCy + (int)(r * sa), ringBg);
  }
  float calRatio = constrain(calorieEstimate / 1200.0f, 0.0f, 1.0f);
  int calSweep = (int)(360.0f * calRatio);
  for (int d = -90; d <= -90 + calSweep; d += 3) {
    float a = radians((float)d);
    float ca = cosf(a), sa = sinf(a);
    for (int r = 13; r <= 15; r++) display.drawPixel(calCx + (int)(r * ca), calCy + (int)(r * sa), ORANGE);
  }
  drawFlameIcon(display, calCx - 6, calCy - 8, ORANGE);
  label(68, 115, String((int)calorieEstimate) + "/1200", 3, fgCol);
  label(186, 122, "KCAL", 1, mutedCol);

  // Row 3 (y = 166, h = 54): Two 108x54 pills
  display.fillRoundRect(8, 166, 108, 54, 27, cardBg);
  String distStr = (rideStarted || activityPoints ? String(ride.distanceKm, 2) : String("0.00"));
  centeredLabel(8, 178, 108, distStr, 3, fgCol);

  display.fillRoundRect(124, 166, 108, 54, 27, cardBg);
  drawLightningIcon(display, 138, 178, 0xFEE0);
  String pwrStr = runningMode ? paceText(ride.speedKmh) : (blePowerReady ? String(ride.powerW) : "104");
  label(160, 178, pwrStr, 3, fgCol);

  // Row 4 (y = 230, h = 54): 224x54 pill with Bike icon + Duration
  display.fillRoundRect(8, 230, 224, 54, 27, cardBg);
  drawCustomIcon(display, 28, 244, TEAL, runningMode ? CustomIcon::runIcon : CustomIcon::bikeIcon, 26, 18);
  centeredLabel(50, 242, 170, durationText(), 3, fgCol);
}

'''
            fw = fw[:dash_start] + new_dash_and_metrics + fw[map_marker:]
            print(f'4. Replaced drawDashScreen & drawMetricsScreen in {fw_path}')
        else:
            print(f'Warning: dash_start or map_marker not found in {fw_path}')

        # 5. Update drawMapScreen viewport and bottom HUD (Frame 30)
        old_map_viewport = '''  // Outer Map Viewport Card (Frame 8)
  const int cardX = 6, cardY = 30, cardW = 228, cardH = 190, cardR = 16;'''
        new_map_viewport = '''  // Outer Map Viewport Card (Frame 30)
  const int cardX = 8, cardY = 30, cardW = 224, cardH = 190, cardR = 20;'''

        if old_map_viewport in fw:
            fw = fw.replace(old_map_viewport, new_map_viewport, 1)
            print(f'5a. Updated map viewport dimensions in {fw_path}')
        else:
            print(f'Warning: old_map_viewport not found in {fw_path}')

        old_map_hud_start = fw.find('  // Bottom Split HUD (Frame 8: SPEED & DISTANCE dual cards)')
        splash_start = fw.find('static void drawSplash() {')
        if old_map_hud_start != -1 and splash_start != -1:
            new_map_and_controls = '''  // Bottom Split HUD (Frame 30: SPEED & DISTANCE dual pills at y = 230..284)
  // Left Pill: SPEED (Dark cyan background, cyan text)
  uint16_t spdBg = darkTheme ? 0x09A5 : 0xCFF7;
  uint16_t spdFg = darkTheme ? 0x475F : 0x0395;
  display.fillRoundRect(8, 230, 108, 54, 27, spdBg);
  float curSpeed = speedAvailable() ? ride.speedKmh : 0.0f;
  if (curSpeed < 0.1f) curSpeed = 0.0f;
  String sp = runningMode ? paceText(curSpeed) : String(curSpeed, 1);
  centeredLabel(8, 242, 108, sp, 3, spdFg);

  // Right Pill: DISTANCE (Dark card background, white text)
  display.fillRoundRect(124, 230, 108, 54, 27, darkTheme ? 0x18C3 : 0xEF5D);
  String distStr = (rideStarted || activityPoints ? String(ride.distanceKm, 2) : String("0.00"));
  centeredLabel(124, 242, 108, distStr, 3, uiFg());
}

static void drawActivityControlsScreen() {
  statusBar();
  uint16_t fgCol = uiFg();
  uint16_t mutedCol = uiMuted();
  uint16_t cardBg = darkTheme ? 0x18C3 : 0xEF5D;

  // Row 1 (y = 38, h = 54): 224x54 pill with Bike icon + Duration
  display.fillRoundRect(8, 38, 224, 54, 27, cardBg);
  drawCustomIcon(display, 28, 52, TEAL, runningMode ? CustomIcon::runIcon : CustomIcon::bikeIcon, 26, 18);
  centeredLabel(50, 50, 170, durationText(), 3, fgCol);

  // Row 2 (y = 102, h = 54): Auto Pause Activity toggle
  display.fillRoundRect(8, 102, 224, 54, 27, cardBg);
  label(24, 120, "Auto Pause Activity", 1, fgCol);
  uint16_t swBg = autoPauseEnabled ? (darkTheme ? 0x3CE0 : 0x2CE0) : (darkTheme ? 0x31A6 : 0xD69A);
  display.fillRoundRect(168, 114, 48, 30, 15, swBg);
  display.fillCircle(autoPauseEnabled ? 201 : 183, 129, 11, 0xFFFF);

  // Row 3 (y = 166, h = 54): Pause Ride warm amber card
  uint16_t amberCardBg = darkTheme ? 0x4220 : 0xFFE0;
  uint16_t amberText = darkTheme ? 0xFEE0 : 0x8C00;
  display.fillRoundRect(8, 166, 224, 54, 27, amberCardBg);
  label(24, 184, ridePaused ? "Resume Ride" : "Pause Ride", 2, amberText);
  display.fillCircle(198, 193, 17, 0xFFFF);
  if (!ridePaused) {
    display.fillRect(193, 186, 3, 14, 0xF800);
    display.fillRect(199, 186, 3, 14, 0xF800);
  } else {
    display.fillTriangle(195, 186, 195, 200, 204, 193, 0x05E0);
  }

  // Row 4 (y = 230, h = 54): REVERSE SLIDER "Swipe to end"
  display.fillRoundRect(8, 230, 224, 54, 27, cardBg);
  label(32, 251, "Swipe to end", 1, mutedCol);

  int pillX = 124 + controlSliderOffset;
  display.fillRoundRect(pillX, 230, 108, 54, 27, 0xE800);
  drawCustomIconFlippedH(display, pillX + 22, 248, 0xFFFF, CustomIcon::goNextIcon, 16, 16);
  drawCustomIcon(display, pillX + 58, 245, 0xFFFF, runningMode ? CustomIcon::runIcon : CustomIcon::bikeIcon, 26, 18);

  // Modal Dialog: End Activity Confirmation
  if (activityEndConfirm) {
    card(14, 76, 212, 148, uiCard());
    display.drawRoundRect(14, 76, 212, 148, 8, RED);
    display.drawRoundRect(15, 77, 210, 146, 7, RED);

    centeredLabel(14, 92, 212, "END ACTIVITY?", 2, RED);
    centeredLabel(14, 120, 212, "Save FIT & finish session?", 1, uiFg());

    card(26, 154, 90, 48, RED);
    centeredLabel(26, 169, 90, "CONFIRM", 2, 0xFFFF);

    card(124, 154, 90, 48, darkTheme ? 0x39E7 : 0xBDD7);
    centeredLabel(124, 169, 90, "CANCEL", 2, uiFg());
  }
}

static void drawAutoPauseScreen() {
  statusBar();
  uint16_t cardBg = darkTheme ? 0x18C3 : 0xEF5D;

  // Upper Card: 224x182, R = 24 (y = 34..216)
  display.fillRoundRect(8, 34, 224, 182, 24, cardBg);

  // Big White Circle Disc: center (120, 106), r = 30
  display.fillCircle(120, 106, 30, 0xFFFF);
  display.fillRect(111, 94, 6, 24, 0xF800);
  display.fillRect(123, 94, 6, 24, 0xF800);

  // Centered label "Auto paused"
  centeredLabel(8, 162, 224, "Auto paused", 3, uiFg());

  // Lower Green Pill: 224x54, R = 27 (y = 228..282)
  uint16_t greenBg = darkTheme ? 0x3CE0 : 0x2CE0;
  display.fillRoundRect(8, 228, 224, 54, 27, greenBg);
  drawCustomIcon(display, 42, 242, 0xFFFF, runningMode ? CustomIcon::runIcon : CustomIcon::bikeIcon, 30, 22);
  label(88, 243, "Override", 3, 0xFFFF);
}

'''
            fw = fw[:old_map_hud_start] + new_map_and_controls + fw[splash_start:]
            print(f'5b. Updated map bottom HUD, activity controls, and auto-pause screen in {fw_path}')
        else:
            print(f'Warning: old_map_hud_start or splash_start not found in {fw_path}')

        # 6. Load autoPause preference in setup()
        old_pref_load = 'appsListView = prefs.getBool("appsList", false);'
        new_pref_load = '''appsListView = prefs.getBool("appsList", false);
    autoPauseEnabled = prefs.getBool("autoPause", true);'''

        if old_pref_load in fw:
            fw = fw.replace(old_pref_load, new_pref_load, 1)
            print(f'6. Added autoPause preference load in {fw_path}')
        else:
            print(f'Warning: old_pref_load not found in {fw_path}')

        # 7. GPS Distance Accumulation & Teleport Rejection Fix
        old_gps_dist = '''    if (rideStarted && !ridePaused) {
      static uint32_t lastDistCommitMs = 0;

      // Anchor holds its position until distance exceeds displacement threshold,
      // preventing fractional sub-metre walking movement from being wiped on each sample.
      if (distAnchorLat == 0.0f || distAnchorLon == 0.0f) {
        distAnchorLat = nLat;
        distAnchorLon = nLon;
        lastDistCommitMs = millis();
        lastAltM = ride.altM;
      } else {
        float delta = haversineKm(distAnchorLat, distAnchorLon, nLat, nLon);
        uint32_t dtMs = millis() - lastDistCommitMs;
        float dtSec = dtMs > 0 ? (dtMs / 1000.0f) : 1.0f;
        float impliedSpeedKmh = (dtSec > 0.1f) ? ((delta / dtSec) * 3600.0f) : 0.0f;

        // Current speed check (GPS or BLE sensor)
        float curSpd = ride.speedKmh > 0.0f ? ride.speedKmh : (gps.speed.isValid() && gps.speed.age() < 3000 ? (float)gps.speed.kmph() : 0.0f);
        if (!runningMode && bleSpeedReady) curSpd = max(curSpd, bleSpeed);

        // Movement conditions:
        // Accumulate once displaced at least 2.5 meters (0.0025 km) from anchor,
        // which filters stationary GPS noise while seamlessly capturing walking steps (~0.8 to 1.5 m/s).
        // Implied speed cap (< 130 km/h) and step distance cap (< 150m) reject GPS teleport jumps.
        bool hasMoved = (delta >= 0.0025f && delta < 0.150f && impliedSpeedKmh < 130.0f);
        bool isMotion = (curSpd >= 0.8f) || (impliedSpeedKmh >= 0.8f);

        if (goodFixQuality && hasMoved && isMotion) {
          distAccum += delta;
          ride.distanceKm = distAccum;
          distAnchorLat = nLat;
          distAnchorLon = nLon;
          lastDistCommitMs = millis();

          // Grade: alt change / horizontal distance (only over >= 5m to avoid division noise)
          if (delta >= 0.005f) {
            float altDelta = ride.altM - lastAltM;
            float rawGrade = (altDelta / (delta * 1000.0f)) * 100.0f;
            ride.gradePercent = constrain((0.65f * ride.gradePercent) + (0.35f * rawGrade), -30.0f, 30.0f);
            lastAltM = ride.altM;
          }

          // Advance route waypoint
          if (routeLen > 0 && nav.routeIndex < routeLen - 1) {
            float wd = haversineKm(nLat, nLon, route[nav.routeIndex+1].lat, route[nav.routeIndex+1].lon);
            if (wd < 0.025f) nav.routeIndex++;
            int next = min(nav.routeIndex + 1, routeLen - 1);
            nav.remainDistKm = haversineKm(nLat, nLon, route[next].lat, route[next].lon);
            for (int k = next; k < routeLen - 1; k++) nav.remainDistKm += haversineKm(route[k].lat, route[k].lon, route[k+1].lat, route[k+1].lon);
            nav.bearingDeg = bearingTo(nLat, nLon, route[next].lat, route[next].lon);
          }
        } else if (impliedSpeedKmh > 130.0f || delta >= 0.150f) {
          // Reject multipath teleport jump: reset anchor to current point without accumulating
          distAnchorLat = nLat;
          distAnchorLon = nLon;
          lastDistCommitMs = millis();
        }
      }
    }'''

        new_gps_dist = '''    if (rideStarted && !ridePaused && !autoPaused) {
      static uint32_t lastDistCommitMs = 0;

      // Anchor holds its position until distance exceeds displacement threshold,
      // preventing fractional sub-metre noise while seamlessly capturing walking steps (~0.5 to 1.5 m/s).
      if (distAnchorLat == 0.0f || distAnchorLon == 0.0f) {
        distAnchorLat = nLat;
        distAnchorLon = nLon;
        lastDistCommitMs = millis();
        lastAltM = ride.altM;
      } else {
        float delta = haversineKm(distAnchorLat, distAnchorLon, nLat, nLon);
        uint32_t dtMs = millis() - lastDistCommitMs;
        float dtSec = dtMs > 0 ? (dtMs / 1000.0f) : 1.0f;
        float impliedSpeedKmh = (dtSec > 0.05f) ? ((delta / dtSec) * 3600.0f) : 0.0f;

        // Current speed check (GPS or BLE sensor)
        float curSpd = ride.speedKmh > 0.0f ? ride.speedKmh : (gps.speed.isValid() && gps.speed.age() < 3000 ? (float)gps.speed.kmph() : 0.0f);
        if (!runningMode && bleSpeedReady) curSpd = max(curSpd, bleSpeed);

        // Movement conditions:
        // Accumulate once displaced at least 1.5 meters (0.0015 km) from anchor,
        // capturing walking steps (~0.5 to 1.5 m/s) and runs/rides cleanly.
        bool hasMoved = (delta >= 0.0015f && delta < 0.200f && impliedSpeedKmh < 130.0f);
        float minMotionSpd = runningMode ? 0.5f : 0.8f;
        bool isMotion = (curSpd >= minMotionSpd) || (impliedSpeedKmh >= minMotionSpd);

        if (goodFixQuality && hasMoved && isMotion) {
          distAccum += delta;
          ride.distanceKm = distAccum;
          distAnchorLat = nLat;
          distAnchorLon = nLon;
          lastDistCommitMs = millis();

          // Grade: alt change / horizontal distance (only over >= 5m to avoid division noise)
          if (delta >= 0.005f) {
            float altDelta = ride.altM - lastAltM;
            float rawGrade = (altDelta / (delta * 1000.0f)) * 100.0f;
            ride.gradePercent = constrain((0.65f * ride.gradePercent) + (0.35f * rawGrade), -30.0f, 30.0f);
            lastAltM = ride.altM;
          }

          // Advance route waypoint
          if (routeLen > 0 && nav.routeIndex < routeLen - 1) {
            float wd = haversineKm(nLat, nLon, route[nav.routeIndex+1].lat, route[nav.routeIndex+1].lon);
            if (wd < 0.025f) nav.routeIndex++;
            int next = min(nav.routeIndex + 1, routeLen - 1);
            nav.remainDistKm = haversineKm(nLat, nLon, route[next].lat, route[next].lon);
            for (int k = next; k < routeLen - 1; k++) nav.remainDistKm += haversineKm(route[k].lat, route[k].lon, route[k+1].lat, route[k+1].lon);
            nav.bearingDeg = bearingTo(nLat, nLon, route[next].lat, route[next].lon);
          }
        } else if (impliedSpeedKmh > 130.0f || delta >= 0.200f) {
          // Reject multipath teleport jump: reset anchor to current point without accumulating
          distAnchorLat = nLat;
          distAnchorLon = nLon;
          lastDistCommitMs = millis();
        } else if (dtMs > 3000) {
          // Keep time anchor fresh so dtSec does not explode while stationary
          lastDistCommitMs = millis();
        }
      }
    }'''

        if old_gps_dist in fw:
            fw = fw.replace(old_gps_dist, new_gps_dist, 1)
            print(f'7. Updated GPS distance accumulation in {fw_path}')
        else:
            print(f'Warning: old_gps_dist not found in {fw_path}')

        # 8. Breadcrumb track and auto-pause detection
        old_track = '    if (rideStarted && !ridePaused && millis() - lastTrackMs > 3000) {'
        new_track = '    if (rideStarted && !ridePaused && !autoPaused && millis() - lastTrackMs > 3000) {'
        if old_track in fw:
            fw = fw.replace(old_track, new_track, 1)
            print(f'8a. Updated breadcrumb condition in {fw_path}')

        # Add auto-pause detection right after speed calculation
        old_speed_calc = '''  ride.speedKmh = filteredGpsSpeed;'''
        new_speed_calc = '''  ride.speedKmh = filteredGpsSpeed;

  // Auto-Pause & Auto-Resume Detection
  if (rideStarted && !ridePaused && autoPauseEnabled) {
    float deadzone = runningMode ? 0.8f : 1.0f;
    float resumeThreshold = runningMode ? 1.4f : 1.8f;
    float curSpd = speedAvailable() ? ride.speedKmh : 0.0f;

    if (!autoPaused) {
      if (curSpd < deadzone && millis() > autoPauseOverrideGraceMs) {
        if (nearZeroSpeedStartMs == 0) {
          nearZeroSpeedStartMs = millis();
        } else if (millis() - nearZeroSpeedStartMs >= 4000) { // 4 seconds idle buffer
          autoPaused = true;
          autoPauseStartMs = millis();
          nearZeroSpeedStartMs = 0;
          fitEvent(4); // Pause FIT event
          uiRevision++;
        }
      } else {
        nearZeroSpeedStartMs = 0;
      }
    } else {
      // Auto-resume check: movement detected for >= 2 consecutive readings
      if (curSpd >= resumeThreshold) {
        static uint8_t motionFixCount = 0;
        motionFixCount++;
        if (motionFixCount >= 2) {
          autoPaused = false;
          motionFixCount = 0;
          nearZeroSpeedStartMs = 0;
          if (autoPauseStartMs > 0) {
            rideStartMs += (millis() - autoPauseStartMs);
            autoPauseStartMs = 0;
          }
          distAnchorLat = distAnchorLon = 0.0f;
          fitEvent(0); // Resume FIT event
          uiRevision++;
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
    distAnchorLat = distAnchorLon = 0.0f;
    uiRevision++;
  }'''

        if old_speed_calc in fw:
            fw = fw.replace(old_speed_calc, new_speed_calc, 1)
            print(f'8b. Added auto-pause detection in {fw_path}')
        else:
            print(f'Warning: old_speed_calc not found in {fw_path}')

        # 9. Update statsMs and timer loop to check !autoPaused
        old_stats_timer = '''    if(rideStarted&&!ridePaused){
      updateMaxSpeed(ride.speedKmh);
      if(samplesFile){samplesFile.print(ride.elapsedSec);samplesFile.print(',');if(bleHRReady)samplesFile.print(bleHR);samplesFile.print(',');if(speedAvailable())samplesFile.print(ride.speedKmh,2);samplesFile.println();}
      if(bleHRReady&&cfg.massConfirmed&&cfg.ageYears>=18&&cfg.ageYears<=80&&cfg.calorieSex&&dt<=2000){
        float kj=cfg.calorieSex==1 ? -55.0969f+0.6309f*bleHR+0.1988f*cfg.riderMassKg+0.2017f*cfg.ageYears : -20.4022f+0.4472f*bleHR-0.1263f*cfg.riderMassKg+0.074f*cfg.ageYears;
        calorieEstimate+=max(0.0f,kj/4.184f)*dt/60000.0f;calorieSeconds+=dt/1000;
      }
    }
    if(rideStarted && !ridePaused && bleHRReady){hrSum+=bleHR;hrSamples++;hrMax=max(hrMax,(int)bleHR);}
    if(rideStarted && !runningMode && !ridePaused && blePowerReady){powerSum+=blePower;powerSamples++;}
  }

  // Ride timer
  if (rideStarted && !ridePaused) {'''

        new_stats_timer = '''    if(rideStarted && !ridePaused && !autoPaused){
      updateMaxSpeed(ride.speedKmh);
      if(samplesFile){samplesFile.print(ride.elapsedSec);samplesFile.print(',');if(bleHRReady)samplesFile.print(bleHR);samplesFile.print(',');if(speedAvailable())samplesFile.print(ride.speedKmh,2);samplesFile.println();}
      if(bleHRReady&&cfg.massConfirmed&&cfg.ageYears>=18&&cfg.ageYears<=80&&cfg.calorieSex&&dt<=2000){
        float kj=cfg.calorieSex==1 ? -55.0969f+0.6309f*bleHR+0.1988f*cfg.riderMassKg+0.2017f*cfg.ageYears : -20.4022f+0.4472f*bleHR-0.1263f*cfg.riderMassKg+0.074f*cfg.ageYears;
        calorieEstimate+=max(0.0f,kj/4.184f)*dt/60000.0f;calorieSeconds+=dt/1000;
      }
    }
    if(rideStarted && !ridePaused && !autoPaused && bleHRReady){hrSum+=bleHR;hrSamples++;hrMax=max(hrMax,(int)bleHR);}
    if(rideStarted && !runningMode && !ridePaused && !autoPaused && blePowerReady){powerSum+=blePower;powerSamples++;}
  }

  // Ride timer
  if (rideStarted && !ridePaused && !autoPaused) {'''

        if old_stats_timer in fw:
            fw = fw.replace(old_stats_timer, new_stats_timer, 1)
            print(f'9. Updated statsMs and timer loop in {fw_path}')
        else:
            print(f'Warning: old_stats_timer not found in {fw_path}')

        # 10. UIState and render loop
        old_uistate = '''      uint8_t screen, zoom, theme, ble, wifiMode, wifiStatus, gpsFixed, gpsReady, sats;
      int routeL, trackL;
      float destLat, destLon;
    };
    int cHeading = (compass.ready && isfinite(compass.heading)) ? (int)roundf(compass.heading) : ride.heading;
    UIState curState = {
      (uint32_t)((gpsWaiting || gpsRadarInspector || countdownStart || countdownGoStart || (welcomeOpen && homePage == HOME_COMPASS)) ? (millis() / 80) : 0),
      (uint32_t)(millis() / 500),
      uiRevision,
      ride.elapsedSec / 60,
      ride.speedKmh,
      ride.distanceKm,
      ride.lat, ride.lon, ride.altM,
      ride.cadenceRpm, ride.powerW, cHeading,
      (uint8_t)(welcomeOpen ? (int)homePage : (int)currentScreen), (uint8_t)mapZoom, (uint8_t)darkTheme, (uint8_t)bleCount(),
      (uint8_t)WiFi.getMode(), (uint8_t)WiFi.status(), (uint8_t)ride.gpsFixed, (uint8_t)gpsDataReady, (uint8_t)startSatellites(),
      routeLen, trackLen,
      nav.destLat, nav.destLon
    };
    static UIState prevState = {};
    if (memcmp(&curState, &prevState, sizeof(UIState)) == 0) return;
    prevState = curState;
    if(drawLifecycleScreen()){drawGlobalNav();drawAppRefresh();display.refresh();return;}
    if(quickOpen){drawQuickSettings();drawGlobalNav();drawAppRefresh();display.refresh();return;}
    switch (currentScreen) {
      case SCR_DASH:     drawDashScreen();             break;
      case SCR_METRICS:  drawMetricsScreen();          break;
      case SCR_MAP:      drawMapScreen();              break;
      case SCR_CONTROLS: drawActivityControlsScreen(); break;
      default: break;
    }'''

        new_uistate = '''      uint8_t screen, zoom, theme, ble, wifiMode, wifiStatus, gpsFixed, gpsReady, sats;
      int routeL, trackL;
      float destLat, destLon;
      uint8_t aPaused;
      int8_t ctrlSlider;
    };
    int cHeading = (compass.ready && isfinite(compass.heading)) ? (int)roundf(compass.heading) : ride.heading;
    UIState curState = {
      (uint32_t)((gpsWaiting || gpsRadarInspector || countdownStart || countdownGoStart || (welcomeOpen && homePage == HOME_COMPASS) || autoPaused) ? (millis() / 80) : 0),
      (uint32_t)(millis() / 500),
      uiRevision,
      ride.elapsedSec / 60,
      ride.speedKmh,
      ride.distanceKm,
      ride.lat, ride.lon, ride.altM,
      ride.cadenceRpm, ride.powerW, cHeading,
      (uint8_t)(welcomeOpen ? (int)homePage : (int)currentScreen), (uint8_t)mapZoom, (uint8_t)darkTheme, (uint8_t)bleCount(),
      (uint8_t)WiFi.getMode(), (uint8_t)WiFi.status(), (uint8_t)ride.gpsFixed, (uint8_t)gpsDataReady, (uint8_t)startSatellites(),
      routeLen, trackLen,
      nav.destLat, nav.destLon,
      (uint8_t)autoPaused,
      (int8_t)controlSliderOffset
    };
    static UIState prevState = {};
    if (memcmp(&curState, &prevState, sizeof(UIState)) == 0) return;
    prevState = curState;
    if(drawLifecycleScreen()){drawGlobalNav();drawAppRefresh();display.refresh();return;}
    if(quickOpen){drawQuickSettings();drawGlobalNav();drawAppRefresh();display.refresh();return;}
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
    }'''

        if old_uistate in fw:
            fw = fw.replace(old_uistate, new_uistate, 1)
            print(f'10. Updated UIState and render loop in {fw_path}')
        else:
            print(f'Warning: old_uistate not found in {fw_path}')

        # Normalize line endings to LF
        fw = fw.replace('\r\n', '\n')
        with open(fw_path, 'w', encoding='utf-8', newline='\n') as f:
            f.write(fw)
        print(f'Saved {fw_path}')

update_firmware()
