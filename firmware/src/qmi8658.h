#pragma once
// QMI8658 6-Axis Inertial Measurement Unit (IMU) driver with Complementary Filter
// for real-time road gradient (%) estimation.
// Address: 0x6B on primary Wire bus (SDA: GPIO11, SCL: GPIO10).
#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include <Preferences.h>

class Qmi8658 {
private:
  uint8_t addr = 0x6B;
  bool ready = false;

  // Raw readings
  int16_t rawAx = 0, rawAy = 0, rawAz = 0;
  int16_t rawGx = 0, rawGy = 0, rawGz = 0;

  // Physical units: Accel (g), Gyro (deg/sec)
  float ax = 0, ay = 0, az = 0;
  float gx = 0, gy = 0, gz = 0;

  // Filter state
  float fusedPitch = 0.0f;
  float fusedRoll  = 0.0f;
  float pitchOffset = 0.0f;  // Handlebar mounting angle offset
  float rollOffset  = 0.0f;  // Level zero offset
  float gyroBiasX = 0.0f, gyroBiasY = 0.0f, gyroBiasZ = 0.0f;
  float alpha = 0.82f;       // Complementary filter weighting (0.82 = fast ~70ms response at 60Hz)
  bool initialized = false;

  // Timing & speed compensation
  uint32_t lastUpdateMs = 0;
  float lastSpeedMps = 0.0f;
  float filteredAccelFwdG = 0.0f;

  bool writeRegister(uint8_t reg, uint8_t val) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    Wire.write(val);
    return (Wire.endTransmission() == 0);
  }

  bool readRegisters(uint8_t reg, uint8_t *buf, uint8_t len) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (Wire.endTransmission() != 0) return false;
    if (Wire.requestFrom(addr, len) != len) return false;
    for (uint8_t i = 0; i < len; i++) {
      buf[i] = Wire.read();
    }
    return true;
  }

public:
  float gradePercent = 0.0f;
  float pitchDeg     = 0.0f;
  float rollDeg      = 0.0f;
  uint32_t lastSampleMs = 0;

  bool isReady() const { return ready; }

  bool begin(uint8_t i2cAddr = 0x6B) {
    addr = i2cAddr;
    ready = false;

    // 1. Probe WHO_AM_I register (0x00, expected 0x05)
    uint8_t whoAmI = 0;
    if (!readRegisters(0x00, &whoAmI, 1) || whoAmI != 0x05) {
      // Try alternate address 0x6A just in case
      if (addr == 0x6B) {
        addr = 0x6A;
        if (!readRegisters(0x00, &whoAmI, 1) || whoAmI != 0x05) {
          addr = 0x6B;
          return false;
        }
      } else {
        return false;
      }
    }

    // 2. Soft Reset
    writeRegister(0x0A, 0xB0);
    delay(15);

    // 3. CTRL1: Enable auto-increment (bit 5) & 4-wire SPI default (0x60)
    writeRegister(0x02, 0x60);

    // 4. CTRL2: Accelerometer config -> ±8g full scale (010), 125 Hz ODR (0110) -> 0x26
    writeRegister(0x03, 0x26);

    // 5. CTRL3: Gyroscope config -> ±512 dps full scale (101), 125 Hz ODR (0110) -> 0x56
    writeRegister(0x04, 0x56);

    // 6. CTRL5: Enable Digital Low Pass Filter for Accel & Gyro -> 0x55
    writeRegister(0x06, 0x55);

    // 7. CTRL7: Enable both Accelerometer & Gyroscope -> 0x03
    writeRegister(0x08, 0x03);

    // 8. Load zero calibration from Preferences
    Preferences prefs;
    if (prefs.begin("imu", true)) {
      pitchOffset = prefs.getFloat("p_offset", 0.0f);
      rollOffset  = prefs.getFloat("r_offset", 0.0f);
      prefs.end();
    }

    // 9. Calibrate Gyro Zero-Rate Offset (average 20 samples)
    float sumGx = 0, sumGy = 0, sumGz = 0;
    int validSamples = 0;
    for (int i = 0; i < 20; i++) {
      uint8_t b[12];
      if (readRegisters(0x35, b, 12)) {
        int16_t rgx = (int16_t)(b[6]  | (b[7]  << 8));
        int16_t rgy = (int16_t)(b[8]  | (b[9]  << 8));
        int16_t rgz = (int16_t)(b[10] | (b[11] << 8));
        sumGx += (float)rgx / 64.0f;
        sumGy += (float)rgy / 64.0f;
        sumGz += (float)rgz / 64.0f;
        validSamples++;
      }
      delay(4);
    }
    if (validSamples > 0) {
      gyroBiasX = sumGx / (float)validSamples;
      gyroBiasY = sumGy / (float)validSamples;
      gyroBiasZ = sumGz / (float)validSamples;
    }

    ready = true;
    lastUpdateMs = millis();
    return true;
  }

  void zeroLevel() {
    // Zero out pitch and roll so current orientation is calibrated to 0 degrees level
    pitchOffset = fusedPitch;
    rollOffset  = fusedRoll;
    Preferences prefs;
    if (prefs.begin("imu", false)) {
      prefs.putFloat("p_offset", pitchOffset);
      prefs.putFloat("r_offset", rollOffset);
      prefs.end();
    }
  }

  void zeroPitch() {
    zeroLevel();
  }

  void resetZero() {
    pitchOffset = 0.0f;
    rollOffset  = 0.0f;
    Preferences prefs;
    if (prefs.begin("imu", false)) {
      prefs.putFloat("p_offset", 0.0f);
      prefs.putFloat("r_offset", 0.0f);
      prefs.end();
    }
  }

  float getPitchOffset() const { return pitchOffset; }
  float getRollOffset() const { return rollOffset; }

  // Update loop: call at ~50-60 Hz from main loop
  void update(float currentSpeedMps = 0.0f, bool speedValid = false) {
    if (!ready) return;

    uint32_t now = millis();
    if (now - lastUpdateMs < 15) return; // Limit to ~60 Hz max

    float dt = (now - lastUpdateMs) * 0.001f;
    if (dt <= 0.0f || dt > 0.5f) dt = 0.02f; // Clamp anomalous delays
    lastUpdateMs = now;

    // Burst read 12 bytes of sensor data starting at 0x35 (AX_L)
    uint8_t buf[12];
    if (!readRegisters(0x35, buf, 12)) return;

    lastSampleMs = now;

    rawAx = (int16_t)(buf[0]  | (buf[1]  << 8));
    rawAy = (int16_t)(buf[2]  | (buf[3]  << 8));
    rawAz = (int16_t)(buf[4]  | (buf[5]  << 8));
    rawGx = (int16_t)(buf[6]  | (buf[7]  << 8));
    rawGy = (int16_t)(buf[8]  | (buf[9]  << 8));
    rawGz = (int16_t)(buf[10] | (buf[11] << 8));

    // Convert raw values:
    // Accel ±8g range: 4096 LSB/g
    ax = (float)rawAx / 4096.0f;
    ay = (float)rawAy / 4096.0f;
    az = (float)rawAz / 4096.0f;

    // Gyro ±512 dps range: 64 LSB/(deg/s) with calibrated zero-bias removed
    gx = ((float)rawGx / 64.0f) - gyroBiasX;
    gy = ((float)rawGy / 64.0f) - gyroBiasY;
    gz = ((float)rawGz / 64.0f) - gyroBiasZ;

    // Forward Acceleration Compensation:
    // When bicycle accelerates or brakes, the forward accelerometer detects dv/dt.
    // Subtracting this prevents false steepness reading while accelerating/braking.
    if (speedValid && dt > 0.001f) {
      float rawAccelFwdMps2 = (currentSpeedMps - lastSpeedMps) / dt;
      float rawAccelFwdG = rawAccelFwdMps2 / 9.80665f;
      // Smooth dynamic acceleration
      filteredAccelFwdG = (0.80f * filteredAccelFwdG) + (0.20f * rawAccelFwdG);
      lastSpeedMps = currentSpeedMps;
    } else {
      filteredAccelFwdG = 0.0f;
      lastSpeedMps = currentSpeedMps;
    }

    // Orientation mapping on Waveshare ESP32-S3-Touch-LCD-2.8:
    // Longitudinal axis (length of screen, head-to-tail): -X
    // Lateral axis (width of screen, left-to-right): +Y
    // Normal axis (out of front display glass): -Z
    // Head Up -> Positive Pitch -> Positive Road Gradient (%) -> Ball moves UP to Top
    // Head Down -> Negative Pitch -> Negative Road Gradient (%) -> Ball moves DOWN to Bottom
    float compAx = -ax;
    // if (speedValid) compAx += filteredAccelFwdG; (GPS speed jitter removed)

    float accelPitch = atan2f(compAx, sqrtf(ay * ay + az * az)) * (180.0f / PI);
    float accelRoll  = atan2f(ay, -az) * (180.0f / PI);

    // Gyro angular rates (degrees/sec):
    // Pitching head up/down is rotation about lateral axis (Y)
    // Rolling left/right is rotation about longitudinal axis (X)
    float gyroPitchRate = -gy;
    float gyroRollRate  = -gx;

    if (!initialized) {
      fusedPitch = accelPitch;
      fusedRoll  = accelRoll;
      initialized = true;
    } else {
      // Complementary filter:
      // fused = alpha * (fused + gyro * dt) + (1 - alpha) * accel
      fusedPitch = alpha * (fusedPitch + gyroPitchRate * dt) + (1.0f - alpha) * accelPitch;
      fusedRoll  = alpha * (fusedRoll  + gyroRollRate  * dt) + (1.0f - alpha) * accelRoll;
    }

    pitchDeg = fusedPitch - pitchOffset;
    rollDeg  = fusedRoll  - rollOffset;

    // Road Gradient Calculation:
    // Grade (%) = tan(pitch_in_radians) * 100%
    float pitchRad = pitchDeg * (PI / 180.0f);
    // Limit pitch angle to realistic road grades (e.g. ±35 degrees)
    pitchRad = constrain(pitchRad, -0.60f, 0.60f); // ~±34.4 degrees
    gradePercent = tanf(pitchRad) * 100.0f;
    gradePercent = constrain(gradePercent, -35.0f, 35.0f);
  }

  // Getters for diagnostics
  void getRaw(int16_t &a_x, int16_t &a_y, int16_t &a_z, int16_t &g_x, int16_t &g_y, int16_t &g_z) const {
    a_x = rawAx; a_y = rawAy; a_z = rawAz;
    g_x = rawGx; g_y = rawGy; g_z = rawGz;
  }

  void getPhysical(float &a_x, float &a_y, float &a_z, float &g_x, float &g_y, float &g_z) const {
    a_x = ax; a_y = ay; a_z = az;
    g_x = gx; g_y = gy; g_z = gz;
  }
};
