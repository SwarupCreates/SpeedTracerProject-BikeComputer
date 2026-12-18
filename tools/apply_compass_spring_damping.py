import re

def update_compass_spring():
    # 1. Update quick_settings.h in both trees
    for qpath in ['firmware/src/quick_settings.h', 'schematikIO-Export/src/quick_settings.h']:
        with open(qpath, 'r', encoding='utf-8') as f:
            content = f.read()

        old_block = """  // Current heading with smooth low-pass interpolation
  static float s_smoothCompassH = 0.0f;
  static bool s_compassInit = false;
  static uint32_t s_lastCompassFrameMs = 0;
  uint32_t nowCompassMs = millis();
  float dtCompass = (s_lastCompassFrameMs > 0) ? constrain((nowCompassMs - s_lastCompassFrameMs) * 0.001f, 0.001f, 0.05f) : 0.016f;
  s_lastCompassFrameMs = nowCompassMs;

  float rawH = (compass.ready && isfinite(compass.heading)) ? compass.heading : (ride.gpsFixed ? (float)ride.heading : 0.0f);
  if (!s_compassInit) {
    s_smoothCompassH = rawH;
    s_compassInit = true;
  } else {
    float diff = rawH - s_smoothCompassH;
    while (diff < -180.0f) diff += 360.0f;
    while (diff > 180.0f) diff -= 360.0f;
    if (fabsf(diff) > 0.35f) {
      float alpha = 1.0f - expf(-dtCompass * 12.0f);
      s_smoothCompassH += diff * alpha;
    }
    while (s_smoothCompassH < 0.0f) s_smoothCompassH += 360.0f;
    while (s_smoothCompassH >= 360.0f) s_smoothCompassH -= 360.0f;
  }
  float h = s_smoothCompassH;"""

        new_block = """  // Current heading with spring-damped physical animation
  static float s_smoothCompassH = 0.0f;
  static float s_compassVelocity = 0.0f;
  static bool s_compassInit = false;
  static uint32_t s_lastCompassFrameMs = 0;
  uint32_t nowCompassMs = millis();
  float dtCompass = (s_lastCompassFrameMs > 0) ? constrain((nowCompassMs - s_lastCompassFrameMs) * 0.001f, 0.001f, 0.05f) : 0.016f;
  s_lastCompassFrameMs = nowCompassMs;

  float rawH = (compass.ready && isfinite(compass.heading)) ? compass.heading : (ride.gpsFixed ? (float)ride.heading : 0.0f);
  if (!s_compassInit) {
    s_smoothCompassH = rawH;
    s_compassVelocity = 0.0f;
    s_compassInit = true;
  } else {
    float diff = rawH - s_smoothCompassH;
    while (diff < -180.0f) diff += 360.0f;
    while (diff > 180.0f) diff -= 360.0f;

    float absDiff = fabsf(diff);

    // Adaptive spring damping (eliminates fractional EMI micro-jitter while preserving 100% full turn sensitivity):
    // For fractional differences (< 1.5 deg), heavy viscous damping (zeta up to 1.75) dampens high-frequency twitching.
    // For intentional turns (> 2.0 deg), zeta relaxes to 1.05 (responsive, critically damped swing).
    float t = constrain((absDiff - 0.35f) / 1.65f, 0.0f, 1.0f);
    float zeta = 1.75f - 0.70f * t;
    const float omega = 7.5f;
    float kSpring = omega * omega;
    float kDamping = 2.0f * zeta * omega;

    float accel = kSpring * diff - kDamping * s_compassVelocity;
    s_compassVelocity += accel * dtCompass;
    s_smoothCompassH += s_compassVelocity * dtCompass;

    // Smooth settle cushion at the end of motion
    if (absDiff < 0.20f && fabsf(s_compassVelocity) < 0.40f) {
      s_compassVelocity *= 0.80f;
      if (fabsf(s_compassVelocity) < 0.05f) {
        s_compassVelocity = 0.0f;
        s_smoothCompassH = rawH;
      }
    }

    while (s_smoothCompassH < 0.0f) s_smoothCompassH += 360.0f;
    while (s_smoothCompassH >= 360.0f) s_smoothCompassH -= 360.0f;
  }
  float h = s_smoothCompassH;"""

        assert old_block in content, f"old_block not found in {qpath}"
        content = content.replace(old_block, new_block, 1)

        with open(qpath, 'w', encoding='utf-8') as f:
            f.write(content)
        print(f"Patched {qpath} successfully")

    # 2. Update firmware.cpp in both trees
    for fpath in ['firmware/src/firmware.cpp', 'schematikIO-Export/src/firmware.cpp']:
        with open(fpath, 'r', encoding='utf-8') as f:
            content = f.read()

        old_fused = """  if (!s_fusedHeadingInit) {
    s_fusedHeading = targetHeading;
    s_fusedHeadingInit = true;
  } else {
    float diff = targetHeading - s_fusedHeading;
    while (diff < -180.0f) diff += 360.0f;
    while (diff > 180.0f)  diff -= 360.0f;
    s_fusedHeading = fmodf(s_fusedHeading + diff * filterAlpha + 360.0f, 360.0f);
  }"""

        new_fused = """  if (!s_fusedHeadingInit) {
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
  }"""

        assert old_fused in content, f"old_fused not found in {fpath}"
        content = content.replace(old_fused, new_fused, 1)

        with open(fpath, 'w', encoding='utf-8') as f:
            f.write(content)
        print(f"Patched {fpath} successfully")

update_compass_spring()
