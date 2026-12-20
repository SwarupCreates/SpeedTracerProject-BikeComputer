#pragma once
#include <stdint.h>

/**
 * Configurable physical parameters for real-time Virtual Cycling Power estimation.
 * Defaults model an ~75 kg rider + ~10 kg bike on asphalt in upright/hoods position.
 */
struct VirtualPowerConfig {
  float total_mass_kg = 85.0f;    // Combined rider + bike + gear mass (kg)
  float crr = 0.005f;             // Coefficient of rolling resistance (standard road tires on asphalt)
  float cda = 0.38f;              // Effective aerodynamic drag area CdA (m^2, hoods/upright road position)
  float rho = 1.18f;              // Air density (kg/m^3, warm/humid sea-level default)
  float drivetrain_loss = 0.03f;  // Drivetrain mechanical efficiency loss fraction (3%)
};

/**
 * Real-time cycling crank power estimator using road-load force summation,
 * cadence coasting gating, speed low-pass smoothing, and a 3-second rolling window.
 */
class VirtualPowerEstimator {
public:
  VirtualPowerConfig config;

  void setConfig(const VirtualPowerConfig& cfg);
  void setAtmosphere(float pressure_pa, float temp_c = 25.0f);
  void reset();

  /**
   * Update estimated power from current telemetry.
   * @param speed_mps   Ground speed in m/s (BLE/ANT+ speed sensor or GPS fallback)
   * @param grade_pct   Road gradient in percent (barometric altitude delta over distance)
   * @param cadence_rpm Crank cadence in RPM (<= 0 triggers immediate 0 W coasting gate)
   * @param dt_sec      Elapsed time since last update in seconds
   */
  void update(float speed_mps, float grade_pct, int cadence_rpm, float dt_sec);

  uint16_t getInstantWatts() const { return instantWatts_; }
  uint16_t getAvg3sWatts() const { return avg3sWatts_; }

private:
  static constexpr int kWindowCap = 32;
  struct Sample {
    float watts;
    float dt;
  };

  Sample ring_[kWindowCap] = {};
  int head_ = 0;
  int count_ = 0;
  float windowDt_ = 0.0f;

  float filteredSpeedMps_ = 0.0f;
  bool hasSpeed_ = false;
  uint16_t instantWatts_ = 0;
  uint16_t avg3sWatts_ = 0;

  void pushWindowSample(float watts, float dt_sec);
};
