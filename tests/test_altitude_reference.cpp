#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdint>

#include "../firmware/src/altitude_reference.h"

using namespace speedtracer;

namespace {

int g_testsRun = 0;

#define CHECK(cond, msg)                                                       \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::fprintf(stderr, "FAIL [%s:%d]: %s (%s)\n", __FILE__, __LINE__,      \
                   #cond, (msg));                                              \
      return false;                                                            \
    }                                                                          \
  } while (0)

GpsBaselineSample makeGoodGps(float trueSeaPa, float trueAltM, uint32_t monoMs,
                              int64_t epochSec = 1760000000LL,
                              float vAccM = 3.0f, int sats = 12) {
  GpsBaselineSample s;
  float pMeasured = trueSeaPa * std::pow(1.0f - (trueAltM / 44330.0f), 1.0f / 0.1903f);
  s.pressurePa = pMeasured;
  s.gpsAltM = trueAltM;
  s.satellites = sats;
  s.hasPvtVAcc = true;
  s.vAccM = vAccM;
  s.hdop = 0.8f;
  s.pdop = 1.2f;
  s.epochSec = epochSec;
  s.epochValid = (epochSec > 1704067200LL);
  s.monoMs = monoMs;
  return s;
}

bool fillGpsWindow(AltitudeReference& ref, float seaPa, float altM,
                   uint32_t startMs, int64_t startEpoch, int count = 65,
                   uint32_t stepMs = 1000, BaselineChangeInfo* lastInfo = nullptr) {
  bool anyChanged = false;
  for (int i = 0; i < count; ++i) {
    uint32_t m = startMs + static_cast<uint32_t>(i) * stepMs;
    int64_t ep = startEpoch + static_cast<int64_t>(m - startMs) / 1000LL;
    GpsBaselineSample s = makeGoodGps(seaPa, altM, m, ep);
    if (ref.pushGpsSample(s, lastInfo)) {
      anyChanged = true;
    }
  }
  return anyChanged;
}

// (a) Stale baseline 300 Pa off snaps on first full window; active GPS_AVG 300 Pa off
// converges within rate-limited time (<= 3 Pa/min step cap, tau ~ 20 min).
bool testStaleSnapAndRateLimitedConvergence() {
  // Part 1: Restored stale baseline 300 Pa off snaps immediately once 60s window completes.
  {
    AltitudeReference ref;
    const int64_t t0 = 1760000000LL;
    const float targetSea = 101500.0f;
    const float staleSea = targetSea - 300.0f;
    // Saved 3 hours before boot (> 2h NVS stale threshold)
    ref.restoreFromNvs(staleSea, true, false,
                       static_cast<uint8_t>(BaselineSource::GPS_AVG),
                       t0 - 10800LL, t0, true, 1000U);
    CHECK(ref.hasDisplayBaseline(), "stale baseline still available for display");
    CHECK(ref.isStale(t0, true, 1000U), "restored >2h baseline must be stale");

    BaselineChangeInfo info;
    bool snapped = false;
    for (int i = 0; i < 65; ++i) {
      uint32_t m = 2000U + static_cast<uint32_t>(i) * 1000U;
      GpsBaselineSample s = makeGoodGps(targetSea, 25.0f, m, t0 + i + 1);
      if (ref.pushGpsSample(s, &info) && info.snapped) {
        snapped = true;
        break;
      }
    }
    CHECK(snapped, "stale baseline should snap once window fills");
    CHECK(ref.source() == BaselineSource::GPS_AVG, "source becomes GPS_AVG");
    CHECK(std::fabs(ref.seaLevelPa() - targetSea) < 1.5f,
          "snapped baseline matches target sea-level pressure");
  }

  // Part 2: Active unexpired GPS_AVG 300 Pa away converges strictly <= 3 Pa/min and settles.
  {
    AltitudeReference ref;
    const int64_t t0 = 1760000000LL;
    const float initialSea = 101200.0f;
    const float newSea = 101500.0f; // +300 Pa shift

    // Establish initial unexpired GPS_AVG at initialSea
    fillGpsWindow(ref, initialSea, 20.0f, 1000U, t0, 65, 1000U);
    CHECK(ref.source() == BaselineSource::GPS_AVG, "initial source GPS_AVG");
    CHECK(std::fabs(ref.seaLevelPa() - initialSea) < 1.5f, "initial baseline exact");

    // Now ambient sea-level pressure is newSea (+300 Pa).
    // Feed 1 Hz good GPS samples for 160 minutes (well past 100 min rate limit + 20 min tau).
    uint32_t curMs = 66000U;
    int64_t curEp = t0 + 65;
    float prevPa = ref.seaLevelPa();
    float maxObservedRatePaPerMin = 0.0f;

    // First replace the 90s rolling window with samples reflecting newSea
    for (int i = 0; i < 95; ++i) {
      curMs += 1000U;
      curEp += 1;
      ref.pushGpsSample(makeGoodGps(newSea, 20.0f, curMs, curEp));
      float d = std::fabs(ref.seaLevelPa() - prevPa);
      float ratePerMin = d * 60.0f;
      if (ratePerMin > maxObservedRatePaPerMin) maxObservedRatePaPerMin = ratePerMin;
      prevPa = ref.seaLevelPa();
    }

    // Check early rate limit (cannot jump instantaneously)
    CHECK(maxObservedRatePaPerMin <= 3.05f,
          "convergence per-step rate never exceeds 3 Pa/min");
    CHECK(std::fabs(ref.seaLevelPa() - initialSea) < 15.0f,
          "after 95s baseline has moved very little (~3 Pa max)");

    // Advance in 4-second steps for 160 minutes (keeps ~22 samples in the 90s window >= 15 min)
    for (int step = 0; step < 2400; ++step) {
      curMs += 4000U;
      curEp += 4;
      float before = ref.seaLevelPa();
      ref.pushGpsSample(makeGoodGps(newSea, 20.0f, curMs, curEp));
      float stepDelta = std::fabs(ref.seaLevelPa() - before);
      float ratePerMin = stepDelta * 15.0f; // per 4s -> *15 for /min
      if (ratePerMin > maxObservedRatePaPerMin) maxObservedRatePaPerMin = ratePerMin;
    }
    CHECK(maxObservedRatePaPerMin <= 3.05f,
          "30s convergence steps respect 3 Pa/min hard rate limit");
    CHECK(std::fabs(ref.seaLevelPa() - newSea) < 12.0f,
          "converged within ~1 m (12 Pa) after rate-limited settling window");
  }
  return true;
}

// (b) A single GPS fix 18 m wrong does not move the baseline by more than 0.5 m equivalent (~6 Pa).
bool testSingleBadGpsFixRejected() {
  const int64_t t0 = 1760000000LL;
  const float trueSea = 101325.0f;
  const float trueAlt = 30.0f;

  // Case 1: Single fix with vAcc = 18 m is rejected outright by gate
  {
    AltitudeReference ref;
    fillGpsWindow(ref, trueSea, trueAlt, 1000U, t0, 65, 1000U);
    float baseBefore = ref.seaLevelPa();
    GpsBaselineSample bad = makeGoodGps(trueSea, trueAlt + 18.0f, 67000U, t0 + 66, 18.0f, 12);
    // Recompute pMeasured from true static pressure at trueAlt (since GPS reported wrong alt!)
    bad.pressurePa = makeGoodGps(trueSea, trueAlt, 67000U, t0 + 66).pressurePa;
    BaselineChangeInfo info;
    bool applied = ref.pushGpsSample(bad, &info);
    CHECK(!applied, "18m vAcc sample must be rejected");
    CHECK(std::fabs(ref.seaLevelPa() - baseBefore) < 0.01f, "baseline untouched");
  }

  // Case 2: Single fix claiming good vAcc (5m) but +18m erroneous altitude in median window
  {
    AltitudeReference ref;
    fillGpsWindow(ref, trueSea, trueAlt, 1000U, t0, 65, 1000U);
    float baseBefore = ref.seaLevelPa();
    GpsBaselineSample outlier = makeGoodGps(trueSea, trueAlt + 18.0f, 67000U, t0 + 66, 5.0f, 12);
    outlier.pressurePa = makeGoodGps(trueSea, trueAlt, 67000U, t0 + 66).pressurePa;
    ref.pushGpsSample(outlier);
    float altBefore = altitudeFromPressure(makeGoodGps(trueSea, trueAlt, 67000U).pressurePa, baseBefore);
    float altAfter = altitudeFromPressure(makeGoodGps(trueSea, trueAlt, 67000U).pressurePa, ref.seaLevelPa());
    CHECK(std::fabs(altAfter - altBefore) < 0.5f,
          "single +18m outlier cannot shift baseline by > 0.5 m");
  }

  // Case 3: Fallback without UBX vAcc requires hdop < 1.0 && pdop < 1.5
  {
    AltitudeReference ref;
    GpsBaselineSample fallback = makeGoodGps(trueSea, trueAlt, 1000U, t0);
    fallback.hasPvtVAcc = false;
    fallback.vAccM = NAN;
    fallback.hdop = 1.2f;
    fallback.pdop = 1.3f;
    BaselineChangeInfo info;
    CHECK(!ref.pushGpsSample(fallback, &info), "fallback hdop >= 1.0 rejected");
  }
  return true;
}

// (c) Baseline is unchanged while frozen (except first initial snap when NONE/stale and no ride alt recorded).
bool testFrozenBehavior() {
  const int64_t t0 = 1760000000LL;
  const float sea1 = 101325.0f;
  const float sea2 = 102000.0f;

  // Part 1: Already-established baseline frozen -> neither GPS nor Weather changes it
  {
    AltitudeReference ref;
    fillGpsWindow(ref, sea1, 20.0f, 1000U, t0, 65, 1000U);
    float lockedPa = ref.seaLevelPa();
    ref.freeze();
    CHECK(ref.isFrozen(), "frozen flag set");

    CHECK(!ref.updateFromWeather(sea2, t0 + 70, true, 71000U),
          "weather must not alter frozen valid baseline");
    CHECK(std::fabs(ref.seaLevelPa() - lockedPa) < 0.01f, "baseline unchanged vs weather");

    // Fill window with shifted pressure while frozen
    fillGpsWindow(ref, sea2, 20.0f, 75000U, t0 + 75, 70, 1000U);
    CHECK(std::fabs(ref.seaLevelPa() - lockedPa) < 0.01f, "baseline unchanged vs GPS while frozen");

    // After unfreeze, weather updates normally
    ref.unfreeze();
    CHECK(ref.updateFromWeather(sea2, t0 + 200, true, 200000U),
          "weather succeeds after unfreeze");
    CHECK(std::fabs(ref.seaLevelPa() - sea2) < 0.5f, "baseline updated after unfreeze");
  }

  // Part 2: Frozen while NONE & no ride altitude recorded -> first snap allowed once, then locked
  {
    AltitudeReference ref;
    ref.freeze();
    bool snapped = fillGpsWindow(ref, sea1, 20.0f, 1000U, t0, 65, 1000U);
    CHECK(snapped, "first snap permitted while frozen when NONE and no ride alt recorded");
    CHECK(std::fabs(ref.seaLevelPa() - sea1) < 1.5f, "snapped to sea1");
    ref.markRideAltitudeRecorded();

    // Subsequent change blocked while still frozen
    CHECK(!ref.updateFromWeather(sea2, t0 + 70, true, 71000U),
          "subsequent weather blocked after initial snap while frozen");
    CHECK(std::fabs(ref.seaLevelPa() - sea1) < 1.5f, "remains locked at sea1");
  }
  return true;
}

// (d) Manual calibration holds for 3 h then expires.
bool testManualCalibrationExpiry() {
  AltitudeReference ref;
  const int64_t t0 = 1760000000LL;
  const float pMeasured = 100500.0f;
  const float targetAlt = 42.0f;

  CHECK(ref.updateManualFromAltitude(targetAlt, pMeasured, t0, true, 1000U),
        "manual calibration accepted");
  CHECK(ref.source() == BaselineSource::MANUAL, "source is MANUAL");
  float manualPa = ref.seaLevelPa();

  // Within 3 hours: neither WEATHER nor GPS_AVG may overwrite MANUAL
  int64_t tAlmost3h = t0 + 3LL * 3600LL - 5LL;
  uint32_t mAlmost3h = 1000U + static_cast<uint32_t>((tAlmost3h - t0) * 1000LL);
  CHECK(!ref.updateFromWeather(102200.0f, tAlmost3h, true, mAlmost3h),
        "weather blocked while MANUAL < 3h");
  CHECK(std::fabs(ref.seaLevelPa() - manualPa) < 0.01f, "manual baseline held at 2h59m55s");

  // At 3h + 1s: MANUAL expires and Weather takes over
  int64_t tPast3h = t0 + 3LL * 3600LL + 1LL;
  uint32_t mPast3h = 1000U + static_cast<uint32_t>((tPast3h - t0) * 1000LL);
  BaselineChangeInfo expInfo;
  CHECK(ref.expireIfNeeded(tPast3h, true, mPast3h, &expInfo), "MANUAL expires at 3h");
  CHECK(expInfo.prevSource == BaselineSource::MANUAL && expInfo.newSource == BaselineSource::NONE,
        "transition MANUAL -> NONE on expiry");
  CHECK(ref.updateFromWeather(102200.0f, tPast3h, true, mPast3h),
        "WEATHER accepted once MANUAL expires");
  CHECK(ref.source() == BaselineSource::WEATHER, "source now WEATHER");
  return true;
}

// (e) Weather beats GPS_AVG within 3 h, then GPS_AVG resumes once Weather expires.
bool testWeatherPriorityOverGps() {
  AltitudeReference ref;
  const int64_t t0 = 1760000000LL;
  const float weatherPa = 101800.0f;
  const float gpsPa = 101100.0f;

  CHECK(ref.updateFromWeather(weatherPa, t0, true, 1000U), "weather sets baseline");
  CHECK(ref.source() == BaselineSource::WEATHER, "source is WEATHER");

  // Feed 70s of GPS samples 700 Pa different while weather age < 3h -> must remain WEATHER
  fillGpsWindow(ref, gpsPa, 15.0f, 5000U, t0 + 4, 70, 1000U);
  CHECK(ref.source() == BaselineSource::WEATHER, "WEATHER resists GPS_AVG within 3h");
  CHECK(std::fabs(ref.seaLevelPa() - weatherPa) < 0.01f, "baseline remains weatherPa");

  // Jump past 3h expiry -> next GPS window snaps onto GPS_AVG
  int64_t tPast3h = t0 + 3LL * 3600LL + 10LL;
  uint32_t mPast3h = 1000U + static_cast<uint32_t>((tPast3h - t0) * 1000LL);
  fillGpsWindow(ref, gpsPa, 15.0f, mPast3h, tPast3h, 70, 1000U);
  CHECK(ref.source() == BaselineSource::GPS_AVG, "GPS_AVG takes over after weather expires");
  CHECK(std::fabs(ref.seaLevelPa() - gpsPa) < 1.5f, "baseline reflects gpsPa");
  return true;
}

// (f) Restored baseline with unknown timestamp is treated as stale.
bool testRestoredUnknownTimestampIsStale() {
  AltitudeReference ref;
  const int64_t t0 = 1760000000LL;
  // Saved epoch = 0 (unknown timestamp)
  ref.restoreFromNvs(101400.0f, true, false,
                     static_cast<uint8_t>(BaselineSource::GPS_AVG),
                     0LL, t0, true, 500U);
  CHECK(ref.hasDisplayBaseline(), "restored baseline still usable for display");
  CHECK(ref.ageSeconds(t0, true, 500U) == UINT32_MAX, "unknown timestamp age is UINT32_MAX");
  CHECK(ref.isStale(t0, true, 500U), "unknown timestamp baseline must be stale");

  // Replaced by first full GPS window via snap
  BaselineChangeInfo info;
  fillGpsWindow(ref, 100900.0f, 10.0f, 1000U, t0, 65, 1000U, &info);
  CHECK(std::fabs(ref.seaLevelPa() - 100900.0f) < 1.5f, "stale baseline snapped to new GPS median");
  CHECK(!ref.isStale(t0 + 65, true, 66000U), "no longer stale once updated");
  return true;
}

// (g) Old userAltCal=true (with savedSrcRaw=0, savedEpoch=0) is migrated as expired.
bool testLegacyUserAltCalMigratedAsExpired() {
  AltitudeReference ref;
  const int64_t t0 = 1760000000LL;
  ref.restoreFromNvs(101600.0f, true, /*legacyUserAltCal=*/true,
                     /*savedSrcRaw=*/0, /*savedEpochSec=*/0LL,
                     t0, true, 500U);
  CHECK(ref.hasDisplayBaseline(), "legacy baseline retained for display-only until replaced");
  CHECK(std::fabs(ref.seaLevelPa() - 101600.0f) < 0.01f, "display pressure intact");
  CHECK(ref.source() == BaselineSource::NONE, "legacy permanent lock migrated to NONE (expired)");
  CHECK(ref.isExpired(t0, true, 500U), "legacy lock must be expired");
  CHECK(ref.isStale(t0, true, 500U), "legacy lock must be stale");

  // Weather or GPS_AVG immediately replaces it without being blocked by MANUAL
  CHECK(ref.updateFromWeather(101200.0f, t0 + 1, true, 1500U),
        "weather can replace migrated legacy userAltCal immediately");
  CHECK(ref.source() == BaselineSource::WEATHER, "source upgraded to WEATHER");
  return true;
}

// Extra check: seaLevelFromAltitude <-> altitudeFromPressure round-trip & invalid inputs
bool testPressureAltitudeRoundTrip() {
  float p = 100250.0f;
  float sea = 101420.0f;
  float alt = altitudeFromPressure(p, sea);
  float seaBack = seaLevelFromAltitude(p, alt);
  CHECK(std::isfinite(alt) && std::isfinite(seaBack), "round-trip values finite");
  CHECK(std::fabs(seaBack - sea) < 0.05f, "inverse seaLevelFromAltitude matches original");
  CHECK(std::isnan(altitudeFromPressure(NAN, sea)), "NAN pressure returns NAN");
  CHECK(std::isnan(seaLevelFromAltitude(p, -600.0f)), "out-of-range altitude rejected");
  return true;
}

bool runOne(const char* name, bool (*fn)()) {
  ++g_testsRun;
  bool ok = fn();
  std::printf("[%s] %s\n", ok ? "PASS" : "FAIL", name);
  return ok;
}

}  // namespace

int main() {
  bool allOk = true;
  allOk &= runOne("pressure_altitude_round_trip", testPressureAltitudeRoundTrip);
  allOk &= runOne("(a) stale_snap_and_rate_limited_convergence", testStaleSnapAndRateLimitedConvergence);
  allOk &= runOne("(b) single_bad_gps_fix_rejected", testSingleBadGpsFixRejected);
  allOk &= runOne("(c) frozen_baseline_behavior", testFrozenBehavior);
  allOk &= runOne("(d) manual_calibration_3h_expiry", testManualCalibrationExpiry);
  allOk &= runOne("(e) weather_priority_within_3h", testWeatherPriorityOverGps);
  allOk &= runOne("(f) restored_unknown_timestamp_stale", testRestoredUnknownTimestampIsStale);
  allOk &= runOne("(g) legacy_userAltCal_migrated_expired", testLegacyUserAltCalMigratedAsExpired);
  std::printf("Summary: %d test groups %s\n", g_testsRun, allOk ? "PASSED" : "FAILED");
  return allOk ? 0 : 1;
}
