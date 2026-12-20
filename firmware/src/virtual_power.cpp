#include "virtual_power.h"
#include <math.h>

namespace {
constexpr float kGravity = 9.80665f;        // Standard gravitational acceleration (m/s^2)
constexpr float kSpeedFilterTauSec = 0.85f; // Heavy LPF time constant to suppress speed jitter
constexpr float kRollingWindowSec = 3.0f;   // Standard cycling 3-second power smoothing window
constexpr float kMaxReasonableWatts = 2500.0f;
} // namespace

void VirtualPowerEstimator::setConfig(const VirtualPowerConfig& cfg) {
  config.total_mass_kg = fmaxf(30.0f, fminf(250.0f, isfinite(cfg.total_mass_kg) ? cfg.total_mass_kg : 85.0f));
  config.crr = fmaxf(0.001f, fminf(0.050f, isfinite(cfg.crr) ? cfg.crr : 0.005f));
  config.cda = fmaxf(0.15f, fminf(0.80f, isfinite(cfg.cda) ? cfg.cda : 0.38f));
  config.rho = fmaxf(0.70f, fminf(1.50f, isfinite(cfg.rho) ? cfg.rho : 1.18f));
  config.drivetrain_loss = fmaxf(0.0f, fminf(0.25f, isfinite(cfg.drivetrain_loss) ? cfg.drivetrain_loss : 0.03f));
}

void VirtualPowerEstimator::setAtmosphere(float pressure_pa, float temp_c) {
  if (!isfinite(pressure_pa) || pressure_pa < 50000.0f || pressure_pa > 115000.0f) return;
  float tK = (isfinite(temp_c) && temp_c > -40.0f && temp_c < 60.0f) ? (temp_c + 273.15f) : 298.15f;
  // Dry/humid nominal gas constant R ~ 287.8 J/(kg*K) yields ~1.18 kg/m^3 at 101325 Pa, 25 C
  float rho = pressure_pa / (287.8f * tK);
  if (isfinite(rho)) {
    config.rho = fmaxf(0.70f, fminf(1.50f, rho));
  }
}

void VirtualPowerEstimator::reset() {
  head_ = 0;
  count_ = 0;
  windowDt_ = 0.0f;
  filteredSpeedMps_ = 0.0f;
  hasSpeed_ = false;
  instantWatts_ = 0;
  avg3sWatts_ = 0;
}

void VirtualPowerEstimator::pushWindowSample(float watts, float dt_sec) {
  if (count_ == kWindowCap) {
    int oldest = (head_ - count_ + kWindowCap) % kWindowCap;
    windowDt_ -= ring_[oldest].dt;
    count_--;
  }
  ring_[head_] = { watts, dt_sec };
  head_ = (head_ + 1) % kWindowCap;
  count_++;
  windowDt_ += dt_sec;

  while (count_ > 1) {
    int oldest = (head_ - count_ + kWindowCap) % kWindowCap;
    if (windowDt_ - ring_[oldest].dt < kRollingWindowSec) break;
    windowDt_ -= ring_[oldest].dt;
    count_--;
  }

  float wattSec = 0.0f;
  float dtSum = 0.0f;
  for (int i = 0; i < count_; i++) {
    int idx = (head_ - 1 - i + kWindowCap) % kWindowCap;
    wattSec += ring_[idx].watts * ring_[idx].dt;
    dtSum += ring_[idx].dt;
  }
  if (dtSum > 0.001f && isfinite(wattSec)) {
    float avg = wattSec / dtSum;
    avg = fmaxf(0.0f, fminf(kMaxReasonableWatts, avg));
    avg3sWatts_ = (uint16_t)lroundf(avg);
  } else {
    avg3sWatts_ = 0;
  }
}

void VirtualPowerEstimator::update(float speed_mps, float grade_pct, int cadence_rpm, float dt_sec) {
  if (!isfinite(dt_sec) || dt_sec <= 0.0f) return;
  float dt = fminf(dt_sec, 2.0f);

  float rawV = (isfinite(speed_mps) && speed_mps > 0.0f) ? fminf(speed_mps, 45.0f) : 0.0f;
  if (!hasSpeed_) {
    filteredSpeedMps_ = rawV;
    hasSpeed_ = true;
  } else if (rawV <= 0.1f) {
    filteredSpeedMps_ = 0.0f;
  } else {
    float alpha = dt / (kSpeedFilterTauSec + dt);
    filteredSpeedMps_ += alpha * (rawV - filteredSpeedMps_);
  }

  // Cadence gating: coasting/freewheeling (cadence <= 0) or near-zero speed outputs 0 W immediately
  if (cadence_rpm <= 0 || filteredSpeedMps_ < 0.5f) {
    instantWatts_ = 0;
    pushWindowSample(0.0f, dt);
    return;
  }

  float v = filteredSpeedMps_;
  float grade = isfinite(grade_pct) ? fmaxf(-25.0f, fminf(25.0f, grade_pct)) : 0.0f;
  float theta = atanf(grade * 0.01f);

  // Force summation model (acceleration inertia m*a*v intentionally omitted to reject speed spikes)
  float mg = config.total_mass_kg * kGravity;
  float fg = mg * sinf(theta);                 // Gravity slope force
  float fr = mg * cosf(theta) * config.crr;    // Rolling resistance force
  float fa = 0.5f * config.rho * config.cda * v * v; // Aerodynamic drag (zero wind assumption)

  float wheelPower = (fg + fr + fa) * v;
  float denom = fmaxf(0.50f, 1.0f - config.drivetrain_loss);
  float crankPower = wheelPower / denom;

  // Clamp descents / negative net resistive power to 0
  if (!isfinite(crankPower) || crankPower <= 0.0f) {
    instantWatts_ = 0;
  } else {
    crankPower = fminf(crankPower, kMaxReasonableWatts);
    instantWatts_ = (uint16_t)lroundf(crankPower);
  }

  pushWindowSample((float)instantWatts_, dt);
}
