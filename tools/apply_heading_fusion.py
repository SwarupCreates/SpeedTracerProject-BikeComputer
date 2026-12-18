with open('firmware/src/firmware.cpp', 'r', encoding='utf-8', newline='') as f:
    text = f.read()

# 1. Add updateFusedHeading before updateMaxSpeed
fusion_code = '''// ═══════════════════════════════════════════════════════════════════════════════
//  INTELLIGENT HEADING FUSION (Compass & GPS Course Over Ground)
// ═══════════════════════════════════════════════════════════════════════════════
static float s_fusedHeading = 0.0f;
static bool  s_fusedHeadingInit = false;
static uint32_t s_gpsMovingStartMs = 0;
static bool  s_gpsHeadingLocked = false;
static float s_lastStableMovingHeading = 0.0f;

static void resetFusedHeading() {
  s_gpsHeadingLocked = false;
  s_gpsMovingStartMs = 0;
}

static void updateFusedHeading() {
  // GPS course is valid and speed exceeds moving threshold
  bool gpsMoving = (ride.gpsFixed && ride.speedKmh >= 2.0f && gps.course.isValid() && gps.course.age() < 2500);

  float targetHeading = s_fusedHeading;
  float filterAlpha = 0.15f;

  if (gpsMoving) {
    if (s_gpsMovingStartMs == 0) s_gpsMovingStartMs = millis();
    // After moving with valid GPS course for ~1.5s, lock onto GPS heading
    if (millis() - s_gpsMovingStartMs >= 1500) {
      s_gpsHeadingLocked = true;
      targetHeading = (float)gps.course.deg();
      s_lastStableMovingHeading = targetHeading;
      filterAlpha = 0.25f; // Responsive tracking while moving
    }
  } else {
    s_gpsMovingStartMs = 0;
    if (s_gpsHeadingLocked) {
      // Stopped / stationary: HOLD last stable moving heading!
      // Eliminates stationary EMF noise and spinning arrow completely.
      targetHeading = s_lastStableMovingHeading;
      filterAlpha = 0.20f;
    } else {
      // Prior to first movement: show filtered compass heading if available
      if (compass.ready && isfinite(compass.heading) && (millis() - compass.lastSample < 1500)) {
        targetHeading = compass.heading;
        filterAlpha = 0.10f; // Heavy low-pass to absorb magnetic EMF noise
      }
    }
  }

  if (!s_fusedHeadingInit) {
    s_fusedHeading = targetHeading;
    s_fusedHeadingInit = true;
  } else {
    float diff = targetHeading - s_fusedHeading;
    while (diff < -180.0f) diff += 360.0f;
    while (diff > 180.0f)  diff -= 360.0f;
    s_fusedHeading = fmodf(s_fusedHeading + diff * filterAlpha + 360.0f, 360.0f);
  }

  ride.heading = (int)lroundf(s_fusedHeading) % 360;
}

'''

target_max_speed = 'static void updateMaxSpeed(float currentSpeed) {'
assert target_max_speed in text, 'target_max_speed not found'
text = text.replace(target_max_speed, fusion_code + target_max_speed, 1)

# 2. Add resetFusedHeading in saveActivity
target_save = 'resetMaxSpeedTracker();'
assert target_save in text, 'target_save not found'
text = text.replace(target_save, 'resetMaxSpeedTracker();\n  resetFusedHeading();', 1)

# 3. Update center navigation pin in drawMapScreen
target_old_pin = '''  // Center Navigation Pin (Frame 8: Blue Circle with Crisp White Heading Chevron)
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
  display.fillTriangle(tipX, tipY, rX, rY, nX, nY, 0xFFFF);'''

target_old_pin_clean = target_old_pin.replace('\r\n', '\n')
if '\r\n' in text:
    target_old_pin_clean = target_old_pin_clean.replace('\n', '\r\n')

new_pin = '''  // Center Navigation Marker (Frame 8 & SVG: 36x36 Blue Circle with Crisp White Heading Chevron)
  drawMapHeadingMarker(display, cardCenterX, cardCenterY, s_fusedHeading);'''
if '\r\n' in text:
    new_pin = new_pin.replace('\n', '\r\n')

assert target_old_pin_clean in text, 'target_old_pin not found'
text = text.replace(target_old_pin_clean, new_pin, 1)

# 4. Replace heading update in main loop
target_loop_heading = '''  // Compass
  // Calibrated compass heading is level-only; IMU tilt compensation remains pending.
  if(ride.gpsFixed && ride.speedKmh>3 && gps.course.isValid())ride.heading=gps.course.deg();
  if(compass.usable())ride.heading=lroundf(compass.heading)%360;'''

target_loop_heading_clean = target_loop_heading.replace('\r\n', '\n')
if '\r\n' in text:
    target_loop_heading_clean = target_loop_heading_clean.replace('\n', '\r\n')

new_loop_heading = '''  // Intelligent Heading Fusion (Filtered Compass -> Locked GPS Course Over Ground)
  updateFusedHeading();'''
if '\r\n' in text:
    new_loop_heading = new_loop_heading.replace('\n', '\r\n')

assert target_loop_heading_clean in text, 'target_loop_heading not found'
text = text.replace(target_loop_heading_clean, new_loop_heading, 1)

with open('firmware/src/firmware.cpp', 'w', encoding='utf-8', newline='') as f:
    f.write(text)

print('Successfully applied heading fusion to firmware.cpp!')
