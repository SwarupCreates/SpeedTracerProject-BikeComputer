#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace speedtracer {

enum class BaselineSource : uint8_t {
  NONE = 0,
  WEATHER = 1,
  GPS_AVG = 2,
  MANUAL = 3
};

inline const char* baselineSourceName(BaselineSource src) {
  switch (src) {
    case BaselineSource::WEATHER: return "WEATHER";
    case BaselineSource::GPS_AVG: return "GPS_AVG";
    case BaselineSource::MANUAL:  return "MANUAL";
    default:                      return "NONE";
  }
}

inline float altitudeFromPressure(float pressurePa, float seaLevelPa) {
  if (!std::isfinite(pressurePa) || !std::isfinite(seaLevelPa)) return NAN;
  if (pressurePa < 30000.0f || pressurePa > 125000.0f) return NAN;
  if (seaLevelPa < 87000.0f || seaLevelPa > 112000.0f) return NAN;
  return 44330.0f * (1.0f - std::pow(pressurePa / seaLevelPa, 0.1903f));
}

inline float seaLevelFromAltitude(float pressurePa, float altM) {
  if (!std::isfinite(pressurePa) || !std::isfinite(altM)) return NAN;
  if (pressurePa < 30000.0f || pressurePa > 125000.0f) return NAN;
  if (altM < -500.0f || altM > 9000.0f) return NAN;
  float ratio = 1.0f - (altM / 44330.0f);
  if (ratio <= 0.0f) return NAN;
  float pSea = pressurePa / std::pow(ratio, 1.0f / 0.1903f);
  if (!std::isfinite(pSea) || pSea < 87000.0f || pSea > 112000.0f) return NAN;
  return pSea;
}

struct GpsBaselineSample {
  float pressurePa = 0.0f;
  float gpsAltM = NAN;
  int satellites = 0;
  bool hasPvtVAcc = false;
  float vAccM = NAN;
  float hdop = 99.0f;
  float pdop = 99.0f;
  int64_t epochSec = 0;
  bool epochValid = false;
  uint32_t monoMs = 0;
};

struct BaselineChangeInfo {
  bool changed = false;
  bool snapped = false;
  bool sourceChanged = false;
  BaselineSource prevSource = BaselineSource::NONE;
  BaselineSource newSource = BaselineSource::NONE;
  float prevSeaLevelPa = 0.0f;
  float newSeaLevelPa = 0.0f;
  const char* reason = "";
};

class AltitudeReference {
public:
  static constexpr float kMinSeaLevelPa = 87000.0f;
  static constexpr float kMaxSeaLevelPa = 112000.0f;
  static constexpr float kMinPressurePa = 30000.0f;
  static constexpr float kMaxPressurePa = 125000.0f;
  static constexpr float kMinGpsAltM = -200.0f;
  static constexpr float kMaxGpsAltM = 9000.0f;
  static constexpr float kMaxPvtVAccM = 8.0f;
  static constexpr float kMaxFallbackHdop = 1.0f;
  static constexpr float kMaxFallbackPdop = 1.5f;

  static constexpr uint32_t kManualExpirySec = 3UL * 3600UL;   // 3 hours
  static constexpr uint32_t kWeatherExpirySec = 3UL * 3600UL;  // 3 hours
  static constexpr uint32_t kGpsStaleSec = 2UL * 3600UL;       // 2 hours
  static constexpr uint32_t kNvsRestoredStaleSec = 2UL * 3600UL;

  static constexpr uint32_t kWindowMinSpanMs = 60000UL;        // 60 s
  static constexpr uint32_t kWindowMaxAgeMs = 90000UL;         // 90 s rolling window
  static constexpr uint32_t kSampleMinSpacingMs = 900UL;       // downsample >= 1 Hz into window
  static constexpr int kWindowMinSamples = 15;
  static constexpr int kWindowCapacity = 96;

  static constexpr float kFilterTauSec = 1200.0f;              // ~20 minutes
  static constexpr float kMaxRatePaPerSec = 3.0f / 60.0f;      // 3 Pa/min (~0.25 m/min)

  AltitudeReference() { reset(); }

  void reset() {
    seaLevelPa_ = 0.0f;
    source_ = BaselineSource::NONE;
    tsEpochSec_ = 0;
    tsEpochValid_ = false;
    tsMonoMs_ = 0;
    tsMonoValid_ = false;
    restoredFromNvs_ = false;
    unknownTimestamp_ = true;
    frozen_ = false;
    rideAltRecorded_ = false;
    lastGpsApplyMs_ = 0;
    hasLastGpsApplyMs_ = false;
    winHead_ = 0;
    winCount_ = 0;
    lastAcceptedSampleMs_ = 0;
    hasLastAcceptedSample_ = false;
  }

  void restoreFromNvs(float savedSeaLevelPa, bool altCalibrated, bool legacyUserAltCal,
                      uint8_t savedSrcRaw, int64_t savedEpochSec,
                      int64_t nowEpochSec, bool nowEpochValid, uint32_t nowMonoMs) {
    reset();
    if (!isValidSeaLevel(savedSeaLevelPa)) {
      return;
    }

    BaselineSource src = BaselineSource::NONE;
    bool migratedLegacyManual = false;
    if (savedSrcRaw >= 1 && savedSrcRaw <= 3) {
      src = static_cast<BaselineSource>(savedSrcRaw);
    } else if (legacyUserAltCal) {
      // Legacy userAltCal=true had no timestamp: migrate as expired, usable display-only until replaced.
      src = BaselineSource::NONE;
      migratedLegacyManual = true;
    } else if (altCalibrated) {
      src = BaselineSource::GPS_AVG;
    } else {
      return;
    }

    seaLevelPa_ = savedSeaLevelPa;
    restoredFromNvs_ = true;

    if (migratedLegacyManual || savedEpochSec <= 1704067200LL) {
      source_ = migratedLegacyManual ? BaselineSource::NONE : src;
      tsEpochSec_ = 0;
      tsEpochValid_ = false;
      tsMonoMs_ = nowMonoMs;
      tsMonoValid_ = false;
      unknownTimestamp_ = true;
      return;
    }

    source_ = src;
    tsEpochSec_ = savedEpochSec;
    tsEpochValid_ = true;
    tsMonoMs_ = nowMonoMs;
    tsMonoValid_ = false;
    unknownTimestamp_ = false;

    // Immediately drop expired sources if current wall clock already proves expiry
    expireIfNeeded(nowEpochSec, nowEpochValid, nowMonoMs);
  }

  void freeze() {
    frozen_ = true;
  }

  void unfreeze() {
    frozen_ = false;
    rideAltRecorded_ = false;
    hasLastGpsApplyMs_ = false;
  }

  bool isFrozen() const { return frozen_; }

  void markRideAltitudeRecorded() {
    if (hasDisplayBaseline()) {
      rideAltRecorded_ = true;
    }
  }

  bool hasDisplayBaseline() const {
    return isValidSeaLevel(seaLevelPa_);
  }

  float seaLevelPa() const { return seaLevelPa_; }
  BaselineSource source() const { return source_; }
  int64_t timestampEpochSec() const { return tsEpochSec_; }
  bool hasValidEpoch() const { return tsEpochValid_; }
  uint32_t timestampMonoMs() const { return tsMonoMs_; }
  bool hasValidMono() const { return tsMonoValid_; }

  // Returns baseline age in seconds, or UINT32_MAX when unknown.
  uint32_t ageSeconds(int64_t nowEpochSec, bool nowEpochValid, uint32_t nowMonoMs) const {
    if (unknownTimestamp_) return UINT32_MAX;
    if (tsEpochValid_) {
      if (!nowEpochValid || nowEpochSec < tsEpochSec_) return UINT32_MAX;
      int64_t diff = nowEpochSec - tsEpochSec_;
      return (diff > (int64_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)diff;
    }
    if (tsMonoValid_) {
      uint32_t diffMs = (uint32_t)(nowMonoMs - tsMonoMs_);
      return diffMs / 1000UL;
    }
    return UINT32_MAX;
  }

  bool isExpired(int64_t nowEpochSec, bool nowEpochValid, uint32_t nowMonoMs) const {
    if (source_ == BaselineSource::NONE) return true;
    uint32_t age = ageSeconds(nowEpochSec, nowEpochValid, nowMonoMs);
    if (age == UINT32_MAX) return true;
    if (source_ == BaselineSource::MANUAL) return age >= kManualExpirySec;
    if (source_ == BaselineSource::WEATHER) return age >= kWeatherExpirySec;
    return age >= kGpsStaleSec;
  }

  bool isStale(int64_t nowEpochSec, bool nowEpochValid, uint32_t nowMonoMs) const {
    if (!hasDisplayBaseline() || source_ == BaselineSource::NONE) return true;
    uint32_t age = ageSeconds(nowEpochSec, nowEpochValid, nowMonoMs);
    if (age == UINT32_MAX) return true;
    if (restoredFromNvs_ && age > kNvsRestoredStaleSec) return true;
    return isExpired(nowEpochSec, nowEpochValid, nowMonoMs);
  }

  bool expireIfNeeded(int64_t nowEpochSec, bool nowEpochValid, uint32_t nowMonoMs,
                      BaselineChangeInfo* info = nullptr) {
    if (info) *info = {};
    if (source_ == BaselineSource::NONE) return false;
    // Do not erase a restored epoch baseline before RTC/GPS time is synced, unless unknownTimestamp_.
    if (tsEpochValid_ && !nowEpochValid) return false;
    if (isExpired(nowEpochSec, nowEpochValid, nowMonoMs)) {
      BaselineSource oldSrc = source_;
      float oldPa = seaLevelPa_;
      source_ = BaselineSource::NONE;
      unknownTimestamp_ = true;
      if (info) {
        info->sourceChanged = true;
        info->prevSource = oldSrc;
        info->newSource = source_;
        info->prevSeaLevelPa = oldPa;
        info->newSeaLevelPa = seaLevelPa_;
        info->reason = (oldSrc == BaselineSource::MANUAL) ? "manual_expired"
                     : ((oldSrc == BaselineSource::WEATHER) ? "weather_expired" : "gps_expired");
      }
      return true;
    }
    return false;
  }

  bool updateManualFromAltitude(float targetAltM, float currentPressurePa,
                              int64_t nowEpochSec, bool nowEpochValid, uint32_t nowMonoMs,
                              BaselineChangeInfo* info = nullptr) {
    if (info) *info = {};
    if (!std::isfinite(targetAltM) || targetAltM < -500.0f || targetAltM > 9000.0f) return false;
    float pSea = seaLevelFromAltitude(currentPressurePa, targetAltM);
    if (!isValidSeaLevel(pSea)) return false;

    expireIfNeeded(nowEpochSec, nowEpochValid, nowMonoMs);
    if (!canModifyBaseline(nowEpochSec, nowEpochValid, nowMonoMs)) return false;

    recordChange(info, pSea, BaselineSource::MANUAL, true, "manual_calibrate");
    setBaselineState(pSea, BaselineSource::MANUAL, nowEpochSec, nowEpochValid, nowMonoMs, false);
    return true;
  }

  bool updateFromWeather(float pMslPa,
                         int64_t nowEpochSec, bool nowEpochValid, uint32_t nowMonoMs,
                         BaselineChangeInfo* info = nullptr) {
    if (info) *info = {};
    if (!isValidSeaLevel(pMslPa)) return false;

    expireIfNeeded(nowEpochSec, nowEpochValid, nowMonoMs);
    if (!canModifyBaseline(nowEpochSec, nowEpochValid, nowMonoMs)) return false;

    // Priority: unexpired MANUAL beats WEATHER.
    if (source_ == BaselineSource::MANUAL && !isStale(nowEpochSec, nowEpochValid, nowMonoMs)) {
      return false;
    }

    recordChange(info, pMslPa, BaselineSource::WEATHER, true, "weather_msl");
    setBaselineState(pMslPa, BaselineSource::WEATHER, nowEpochSec, nowEpochValid, nowMonoMs, false);
    return true;
  }

  bool pushGpsSample(const GpsBaselineSample& s, BaselineChangeInfo* info = nullptr) {
    if (info) *info = {};
    if (!std::isfinite(s.pressurePa) || s.pressurePa < kMinPressurePa || s.pressurePa > kMaxPressurePa) {
      if (info) info->reason = "bad_pressure";
      return false;
    }
    if (!std::isfinite(s.gpsAltM) || s.gpsAltM < kMinGpsAltM || s.gpsAltM > kMaxGpsAltM) {
      if (info) info->reason = "bad_gps_alt";
      return false;
    }
    if (s.satellites < 8) {
      if (info) info->reason = "low_sats";
      return false;
    }

    uint8_t sampleWeight = 0;
    if (s.hasPvtVAcc && std::isfinite(s.vAccM) && s.vAccM > 0.0f && s.vAccM < 500.0f) {
      if (s.vAccM > kMaxPvtVAccM) {
        if (info) info->reason = "high_vacc";
        return false;
      }
      sampleWeight = 2; // Full-weight PVT sample
    } else {
      if (!(std::isfinite(s.hdop) && s.hdop > 0.0f && s.hdop < kMaxFallbackHdop &&
            std::isfinite(s.pdop) && s.pdop > 0.0f && s.pdop < kMaxFallbackPdop)) {
        if (info) info->reason = "poor_dop";
        return false;
      }
      sampleWeight = 1; // Lower-weight DOP-only fallback sample
    }

    float impliedSeaPa = seaLevelFromAltitude(s.pressurePa, s.gpsAltM);
    if (!isValidSeaLevel(impliedSeaPa)) {
      if (info) info->reason = "implied_out_of_range";
      return false;
    }

    if (hasLastAcceptedSample_ && (uint32_t)(s.monoMs - lastAcceptedSampleMs_) < kSampleMinSpacingMs) {
      if (info) info->reason = "rate_throttled";
      return false;
    }

    addWindowSample(impliedSeaPa, sampleWeight, s.monoMs);
    lastAcceptedSampleMs_ = s.monoMs;
    hasLastAcceptedSample_ = true;

    expireIfNeeded(s.epochSec, s.epochValid, s.monoMs);

    if (!isWindowFull(s.monoMs)) {
      if (info) info->reason = "window_filling";
      return false;
    }

    // Priority check: MANUAL (unexpired) and WEATHER (age < 3h) beat GPS_AVG
    if (source_ == BaselineSource::MANUAL && !isExpired(s.epochSec, s.epochValid, s.monoMs)) {
      if (info) info->reason = "blocked_by_manual";
      return false;
    }
    if (source_ == BaselineSource::WEATHER && !isStale(s.epochSec, s.epochValid, s.monoMs)) {
      if (info) info->reason = "blocked_by_weather";
      return false;
    }

    if (!canModifyBaseline(s.epochSec, s.epochValid, s.monoMs)) {
      if (info) info->reason = "frozen";
      return false;
    }

    float avgWeightFrac = 1.0f;
    float medianPa = computeWindowMedian(s.monoMs, avgWeightFrac);
    if (!isValidSeaLevel(medianPa)) return false;

    bool staleOrNone = isStale(s.epochSec, s.epochValid, s.monoMs);
    if (staleOrNone) {
      recordChange(info, medianPa, BaselineSource::GPS_AVG, true, "gps_median_initial_snap");
      setBaselineState(medianPa, BaselineSource::GPS_AVG, s.epochSec, s.epochValid, s.monoMs, false);
      lastGpsApplyMs_ = s.monoMs;
      hasLastGpsApplyMs_ = true;
      return true;
    }

    uint32_t dtMs = hasLastGpsApplyMs_ ? (uint32_t)(s.monoMs - lastGpsApplyMs_) : 1000UL;
    if (dtMs == 0) dtMs = 1000UL;
    if (dtMs > 300000UL) dtMs = 300000UL;
    float dtSec = (float)dtMs * 0.001f;
    lastGpsApplyMs_ = s.monoMs;
    hasLastGpsApplyMs_ = true;

    // Slow 1st-order filter (tau ~ 20 min) scaled by sample quality weight, hard-capped at 3 Pa/min
    float alpha = (dtSec / (kFilterTauSec + dtSec)) * avgWeightFrac;
    float desiredDelta = alpha * (medianPa - seaLevelPa_);
    float maxDelta = kMaxRatePaPerSec * dtSec;
    if (desiredDelta > maxDelta) desiredDelta = maxDelta;
    if (desiredDelta < -maxDelta) desiredDelta = -maxDelta;

    float nextPa = seaLevelPa_ + desiredDelta;
    if (nextPa < kMinSeaLevelPa) nextPa = kMinSeaLevelPa;
    if (nextPa > kMaxSeaLevelPa) nextPa = kMaxSeaLevelPa;

    recordChange(info, nextPa, BaselineSource::GPS_AVG, false, "gps_median_filter");
    setBaselineState(nextPa, BaselineSource::GPS_AVG, s.epochSec, s.epochValid, s.monoMs, false);
    return true;
  }

  int windowCount() const { return winCount_; }
  bool isWindowReady(uint32_t nowMonoMs) const { return isWindowFull(nowMonoMs); }

  float computeCurrentMedian(uint32_t nowMonoMs) const {
    float dummyW = 1.0f;
    return computeWindowMedian(nowMonoMs, dummyW);
  }

private:
  struct WindowEntry {
    float seaPa = 0.0f;
    uint32_t monoMs = 0;
    uint8_t weight = 1;
  };

  float seaLevelPa_;
  BaselineSource source_;
  int64_t tsEpochSec_;
  bool tsEpochValid_;
  uint32_t tsMonoMs_;
  bool tsMonoValid_;
  bool restoredFromNvs_;
  bool unknownTimestamp_;
  bool frozen_;
  bool rideAltRecorded_;
  uint32_t lastGpsApplyMs_;
  bool hasLastGpsApplyMs_;

  WindowEntry win_[kWindowCapacity];
  int winHead_;
  int winCount_;
  uint32_t lastAcceptedSampleMs_;
  bool hasLastAcceptedSample_;

  static bool isValidSeaLevel(float p) {
    return std::isfinite(p) && p >= kMinSeaLevelPa && p <= kMaxSeaLevelPa;
  }

  bool canModifyBaseline(int64_t nowEpochSec, bool nowEpochValid, uint32_t nowMonoMs) const {
    if (!frozen_) return true;
    // Allow one initial snap while frozen ONLY if source is NONE or stale AND no ride altitude has been recorded yet.
    return isStale(nowEpochSec, nowEpochValid, nowMonoMs) && !rideAltRecorded_;
  }

  void setBaselineState(float pa, BaselineSource src, int64_t epochSec, bool epochValid, uint32_t monoMs, bool restored) {
    seaLevelPa_ = pa;
    source_ = src;
    tsEpochSec_ = epochValid ? epochSec : 0;
    tsEpochValid_ = epochValid;
    tsMonoMs_ = monoMs;
    tsMonoValid_ = true;
    restoredFromNvs_ = restored;
    unknownTimestamp_ = false;
  }

  void recordChange(BaselineChangeInfo* info, float nextPa, BaselineSource nextSrc, bool snapped, const char* reason) const {
    if (!info) return;
    info->changed = (std::fabs(nextPa - seaLevelPa_) > 1e-4f) || (nextSrc != source_);
    info->snapped = snapped;
    info->sourceChanged = (nextSrc != source_);
    info->prevSource = source_;
    info->newSource = nextSrc;
    info->prevSeaLevelPa = seaLevelPa_;
    info->newSeaLevelPa = nextPa;
    info->reason = reason;
  }

  void addWindowSample(float pa, uint8_t weight, uint32_t monoMs) {
    pruneExpiredSamples(monoMs);
    if (winCount_ < kWindowCapacity) {
      int idx = (winHead_ + winCount_) % kWindowCapacity;
      win_[idx] = {pa, monoMs, weight};
      winCount_++;
    } else {
      win_[winHead_] = {pa, monoMs, weight};
      winHead_ = (winHead_ + 1) % kWindowCapacity;
    }
  }

  void pruneExpiredSamples(uint32_t nowMonoMs) {
    while (winCount_ > 0) {
      uint32_t age = (uint32_t)(nowMonoMs - win_[winHead_].monoMs);
      if (age > kWindowMaxAgeMs) {
        winHead_ = (winHead_ + 1) % kWindowCapacity;
        winCount_--;
      } else {
        break;
      }
    }
  }

  bool isWindowFull(uint32_t nowMonoMs) const {
    if (winCount_ < kWindowMinSamples) return false;
    int validCnt = 0;
    uint32_t oldestMs = 0, newestMs = 0;
    for (int i = 0; i < winCount_; i++) {
      const WindowEntry& e = win_[(winHead_ + i) % kWindowCapacity];
      if ((uint32_t)(nowMonoMs - e.monoMs) > kWindowMaxAgeMs) continue;
      if (validCnt == 0) oldestMs = e.monoMs;
      newestMs = e.monoMs;
      validCnt++;
    }
    if (validCnt < kWindowMinSamples) return false;
    return (uint32_t)(newestMs - oldestMs) >= kWindowMinSpanMs;
  }

  float computeWindowMedian(uint32_t nowMonoMs, float& outAvgWeightFrac) const {
    struct WVal {
      float val;
      uint8_t w;
    };
    WVal arr[kWindowCapacity];
    int n = 0;
    int totalW = 0;
    for (int i = 0; i < winCount_; i++) {
      const WindowEntry& e = win_[(winHead_ + i) % kWindowCapacity];
      if ((uint32_t)(nowMonoMs - e.monoMs) > kWindowMaxAgeMs) continue;
      arr[n++] = {e.seaPa, e.weight};
      totalW += e.weight;
    }
    if (n <= 0 || totalW <= 0) return NAN;

    std::sort(arr, arr + n, [](const WVal& a, const WVal& b) { return a.val < b.val; });
    // Lower-weight DOP samples (weight=1) pull filter responsiveness between 0.5x and 1.0x
    outAvgWeightFrac = 0.5f * ((float)totalW / (float)n);
    if (outAvgWeightFrac > 1.0f) outAvgWeightFrac = 1.0f;
    if (outAvgWeightFrac < 0.5f) outAvgWeightFrac = 0.5f;

    int halfW = (totalW + 1) / 2;
    int cum = 0;
    for (int i = 0; i < n; i++) {
      cum += arr[i].w;
      if (cum >= halfW) return arr[i].val;
    }
    return arr[n - 1].val;
  }
};

} // namespace speedtracer
