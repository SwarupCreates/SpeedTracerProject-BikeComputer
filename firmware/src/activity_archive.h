#pragma once
// Streaming companions keep FIT untouched and preserve missing samples as gaps.
File gpxFile, samplesFile;
float calorieEstimate = 0;
uint32_t calorieSeconds = 0;

static bool altitudeAvailable() {
  return isfinite(ride.altM) &&
         (((isBaroAvailable || bmpOk) && altCalibrated && dynamicSeaLevelPa >= 87000.0f) ||
          (ride.gpsFixed && gps.altitude.isValid() && gps.altitude.age() < 3000));
}

static bool speedAvailable() {
  return (ride.gpsFixed && gps.speed.isValid() && gps.speed.age() < 3000) ||
         (sportMode == SPORT_RIDE && (bleSpeedReady || (sensors.speedPhysical && millis() - externalSensorMs < 5000))) ||
         (isFootSport() && rideStarted && !ridePaused && !autoPaused && imu.isReady() && ride.stepCadenceSpm > 0 && ride.speedKmh >= 0.5f);
}

static bool cadenceAvailableForRecord() {
  if (sportMode == SPORT_RIDE) {
    return (bleCadReady || (sensors.cadencePhysical && millis() - externalSensorMs < 5000)) && ride.cadenceRpm > 0;
  }
  return imu.isReady() && ride.stepCadenceSpm > 0;
}

static bool gradeAvailableForRecord() {
  return isfinite(ride.gradePercent) &&
         (imu.isReady() || (ride.gpsFixed && speedAvailable() && ride.speedKmh >= 2.0f && altitudeAvailable()));
}

static String companion(String path, const char* suffix) {
  int p = path.lastIndexOf('.');
  return (p < 0 ? path : path.substring(0, p)) + suffix;
}

static void archiveBegin() {
  calorieEstimate = 0;
  calorieSeconds = 0;
  gpxFile = SD_MMC.open(companion(activityPath, ".gpx"), FILE_WRITE);
  if (gpxFile) gpxFile.print("<?xml version=\"1.0\"?><gpx version=\"1.1\" creator=\"CycloComp\" xmlns=\"http://www.topografix.com/GPX/1/1\"><trk><trkseg>\n");
  samplesFile = SD_MMC.open(companion(activityPath, ".csv"), FILE_WRITE);
  if (samplesFile) samplesFile.println("seconds,heart_rate_bpm,speed_kmh,power_w,cadence,steps,stride_m,altitude_m,grade_pct,pressure_pa,baseline_pa,baseline_src,gps_alt_m,gps_vacc_m,baro_temp_c");
}

static void archiveWriteCsvSample() {
  if (!samplesFile) return;
  samplesFile.print(ride.elapsedSec);
  samplesFile.print(',');
  if (bleHRReady && bleHR > 0) samplesFile.print(bleHR);
  samplesFile.print(',');
  if (speedAvailable()) samplesFile.print(ride.speedKmh, 2);
  samplesFile.print(',');
  if (!isFootSport() && (blePowerReady || virtualPowerActive)) samplesFile.print(ride.powerW);
  samplesFile.print(',');
  if (cadenceAvailableForRecord()) {
    samplesFile.print(isFootSport() ? ride.stepCadenceSpm : ride.cadenceRpm);
  }
  samplesFile.print(',');
  if (isFootSport() && imu.isReady()) samplesFile.print(ride.stepCount);
  samplesFile.print(',');
  if (isFootSport() && imu.isReady() && ride.strideLengthM > 0.1f) samplesFile.print(ride.strideLengthM, 2);
  samplesFile.print(',');
  if (altitudeAvailable()) samplesFile.print(ride.altM, 2);
  samplesFile.print(',');
  if (gradeAvailableForRecord()) samplesFile.print(ride.gradePercent, 1);
  samplesFile.print(',');
  if (isBaroAvailable && isfinite(lastPressurePa) && lastPressurePa >= 30000.0f && lastPressurePa <= 125000.0f) {
    samplesFile.print(lastPressurePa, 2);
  }
  samplesFile.print(',');
  if (s_altRef.hasDisplayBaseline()) {
    samplesFile.print(s_altRef.seaLevelPa(), 2);
  }
  samplesFile.print(',');
  samplesFile.print(speedtracer::baselineSourceName(s_altRef.source()));
  samplesFile.print(',');
  if (ride.gpsFixed && gps.altitude.isValid() && gps.altitude.age() < 3000) {
    samplesFile.print((float)gps.altitude.meters(), 2);
  }
  samplesFile.print(',');
  if (geprcGps.lastPvt && (millis() - geprcGps.lastPvt < 3000UL) && isfinite(geprcGps.vAccM) && geprcGps.vAccM < 500.0f) {
    samplesFile.print(geprcGps.vAccM, 2);
  }
  samplesFile.print(',');
  if (isBaroAvailable && isfinite(lastBaroTempC)) {
    samplesFile.print(lastBaroTempC, 2);
  }
  samplesFile.println();
}

static void archiveBreakSegment() {
  if (!gpxFile) return;
  gpxFile.print("</trkseg>\n<trkseg>\n");
}

static void archivePoint(double lat, double lon, time_t sampleEpoch) {
  if (!gpxFile) return;
  gpxFile.printf("<trkpt lat=\"%.7f\" lon=\"%.7f\">", lat, lon);
  if (altitudeAvailable()) {
    gpxFile.printf("<ele>%.2f</ele>", ride.altM);
  }
  time_t t = sampleEpoch;
  struct tm utc;
  gmtime_r(&t, &utc);
  char b[32];
  strftime(b, sizeof b, "%Y-%m-%dT%H:%M:%SZ", &utc);
  gpxFile.printf("<time>%s</time></trkpt>\n", b);
}

static void archiveFinish(bool fitOK) {
  if (gpxFile) { gpxFile.println("</trkseg></trk></gpx>"); gpxFile.flush(); gpxFile.close(); }
  if (samplesFile) { samplesFile.flush(); samplesFile.close(); }
  if (!fitOK) return;
  JsonDocument d;
  if (time(nullptr) >= 1704067200) d["completedEpoch"] = (uint32_t)time(nullptr);
  d["sport"] = (sportMode == SPORT_WALK) ? "walk" : ((sportMode == SPORT_RUN) ? "run" : "ride");
  d["distanceKm"] = ride.distanceKm;
  d["seconds"] = ride.elapsedSec;
  d["avgSpeedKmh"] = ride.avgSpeedKmh;
  d["maxSpeedKmh"] = ride.maxSpeedKmh;
  d["elevationGainM"] = ride.elevationGainM;
  if (altHadValid) d["elevationLossM"] = ride.elevationLossM;
  if (isFootSport() && imu.isReady()) d["steps"] = ride.stepCount;
  if (isFootSport() && footCadSamples > 0) {
    d["avgCadence"] = (float)footCadSum / (float)footCadSamples;
    d["maxCadence"] = footCadMax;
  } else if (!isFootSport() && bikeCadSamples > 0) {
    d["avgCadence"] = (float)bikeCadSum / (float)bikeCadSamples;
    d["maxCadence"] = bikeCadMax;
  }
  if (hrSamples > 0) {
    d["avgHeartRate"] = (float)hrSum / (float)hrSamples;
    d["maxHeartRate"] = hrMax;
    if (hrMin < 255) d["minHeartRate"] = hrMin;
  }
  if (!isFootSport() && powerSamples > 0) {
    d["avgPowerW"] = (float)powerSum / (float)powerSamples;
    d["maxPowerW"] = ride.maxPowerW;
  }
  if (calorieSeconds) d["caloriesEstimate"] = calorieEstimate;
  if (ride.vo2est > 0) d["vo2Estimate"] = ride.vo2est;
  d["calorieCoverageSeconds"] = calorieSeconds;
  File f = SD_MMC.open(companion(activityPath, ".summary.json"), FILE_WRITE);
  if (f) { serializeJson(d, f); f.close(); }
}
