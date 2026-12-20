#pragma once
// Compact FIT protocol 1.0 writer. Little-endian definitions, standard global
// messages, FIT epoch (1989-12-31 UTC), invalid sentinels, header and file CRC.
// Reference: developer.garmin.com/fit/articles/fit-protocol/fit_protocol.html
static uint16_t fitCRC(uint16_t c, uint8_t b) {
  c ^= b;
  for (int i = 0; i < 8; i++) c = (c & 1) ? (c >> 1) ^ 0xA001 : c >> 1;
  return c;
}

static uint32_t fitStart = 0, fitWallStart = 0;

static uint32_t fitNow() {
  time_t t = time(nullptr);
  return t >= 1704067200 ? uint32_t(t - 631065600) : 0xFFFFFFFF;
}

static uint32_t fitLocalTimestamp(uint32_t fitUtc) {
  if (fitUtc == 0xFFFFFFFF) return 0xFFFFFFFF;
  time_t now = (time_t)fitUtc + 631065600L;
  struct tm lt = {}, gt = {};
  localtime_r(&now, &lt);
  gmtime_r(&now, &gt);
  int dDay = lt.tm_yday - gt.tm_yday;
  if (dDay > 1) dDay = -1;
  else if (dDay < -1) dDay = 1;
  int32_t tzSec = (int32_t)dDay * 86400 + (lt.tm_hour - gt.tm_hour) * 3600 +
                  (lt.tm_min - gt.tm_min) * 60 + (lt.tm_sec - gt.tm_sec);
  return (uint32_t)((int64_t)fitUtc + tzSec);
}

static bool fitFailed = false;
static uint16_t fitBodyCrc = 0;
static uint32_t lastRecordTime = 0;

// Reuse the real FIT serializer to checkpoint a complete stop/lap/session footer.
static uint8_t* footerTarget = nullptr;
static size_t footerBytes = 0;
static constexpr size_t footerCapacity = 484;
static void fitU(uint32_t v, int n) {
  if (footerTarget) {
    for (int i = 0; i < n; ++i) {
      if (footerBytes < footerCapacity) footerTarget[footerBytes] = uint8_t(v >> (8*i));
      ++footerBytes;
    }
    return;
  }
  uint8_t bytes[4];
  for (int i = 0; i < n; ++i) {
    bytes[i] = uint8_t(v >> (i * 8));
    fitBodyCrc = fitCRC(fitBodyCrc, bytes[i]);
  }
  if (activityFile.write(bytes, n) != size_t(n)) fitFailed = true;
}

struct FitField { uint8_t number, size, type; };

static void fitDef(uint8_t local, uint16_t global, std::initializer_list<FitField> fields) {
  fitU(0x40 | local, 1);
  fitU(0, 1);
  fitU(0, 1);
  fitU(global, 2);
  fitU(fields.size(), 1);
  for (auto f : fields) {
    fitU(f.number, 1);
    fitU(f.size, 1);
    fitU(f.type, 1);
  }
}

static void fitEvent(uint8_t type) {
  if (!activityFile) return;
  fitU(4, 1);
  fitU(fitNow(), 4);
  fitU(0, 1);
  fitU(type, 1);
}

static void fitBegin() {
  uint8_t header[14] = {14, 0x10, 0xD0, 0x07, 0, 0, 0, 0, '.', 'F', 'I', 'T', 0, 0};
  fitBodyCrc = 0;
  lastRecordTime = 0;
  fitFailed = activityFile.write(header, 14) != 14;
  fitStart = fitNow();
  fitWallStart = millis();

  // Global 0 (file_id): type(0), manufacturer(1), product(2), time_created(4)
  fitDef(0, 0, {{0, 1, 0}, {1, 2, 0x84}, {2, 2, 0x84}, {4, 4, 0x86}});
  fitU(0, 1); fitU(4, 1); fitU(255, 2); fitU(0, 2); fitU(fitStart, 4);

  // Global 20 (record): all measured ride/walk/run channels with strict FIT invalid sentinels
  fitDef(1, 20, {
    {253, 4, 0x86}, // timestamp
    {0,   4, 0x85}, // position_lat (sint32)
    {1,   4, 0x85}, // position_long (sint32)
    {2,   2, 0x84}, // altitude (m*5 + 2500)
    {3,   1, 0x02}, // heart_rate (bpm)
    {4,   1, 0x02}, // cadence (rpm; half-SPM cycles for foot sports)
    {5,   4, 0x86}, // distance (cm)
    {6,   2, 0x84}, // speed (mm/s)
    {7,   2, 0x84}, // power (watts)
    {9,   2, 0x83}, // grade (sint16, % * 100)
    {19,  4, 0x86}, // total_cycles (steps/2 for foot sports; revolutions for ride)
    {33,  2, 0x84}, // calories (cumulative kcal)
    {53,  1, 0x02}, // fractional_cadence (scale 128)
    {73,  4, 0x86}, // enhanced_speed (mm/s)
    {78,  4, 0x86}, // enhanced_altitude (m*5 + 2500)
    {85,  2, 0x84}  // step_length (scale 10 -> mm * 10)
  });

  // Global 21 (event): timer start/stop
  fitDef(4, 21, {{253, 4, 0x86}, {0, 1, 0}, {1, 1, 0}});
  fitEvent(0);
  activityFile.flush();
}

static void fitPoint(double lat, double lon) {
  uint32_t stamp = fitNow();
  if (!activityFile || stamp == 0xFFFFFFFF || stamp <= lastRecordTime) return;
  lastRecordTime = stamp;
  fitU(1, 1);
  fitU(stamp, 4);

  bool posValid = isfinite(lat) && isfinite(lon) && (lat != 0.0 || lon != 0.0);
  fitU(posValid ? (uint32_t)(int32_t)llround(lat * 2147483648.0 / 180.0) : 0x7FFFFFFFUL, 4);
  fitU(posValid ? (uint32_t)(int32_t)llround(lon * 2147483648.0 / 180.0) : 0x7FFFFFFFUL, 4);

  bool altValid = altitudeAvailable();
  uint32_t rawAlt = altValid ? (uint32_t)constrain(lround((ride.altM + 500.0) * 5.0), 0L, 65534L) : 0xFFFFFFFFUL;
  fitU(altValid ? (uint16_t)rawAlt : 0xFFFFU, 2);

  bool hrValid = bleHRReady && bleHR > 0 && bleHR < 255;
  fitU(hrValid ? (uint8_t)bleHR : 255, 1);

  uint8_t cadVal = 255, fracCad = 255;
  if (sportMode == SPORT_RIDE) {
    if ((bleCadReady || (sensors.cadencePhysical && millis() - externalSensorMs < 5000)) && ride.cadenceRpm > 0) {
      cadVal = (uint8_t)constrain(ride.cadenceRpm, 0, 254);
      fracCad = 0;
    }
  } else if (imu.isReady() && ride.stepCadenceSpm > 0) {
    // FIT protocol foot sports store per-foot cycles/min (SPM / 2) + fractional_cadence (scale 128)
    cadVal = (uint8_t)constrain(ride.stepCadenceSpm / 2, 0, 254);
    fracCad = (ride.stepCadenceSpm & 1) ? 64 : 0;
  }
  fitU(cadVal, 1);

  uint32_t distCm = (ride.distanceKm >= 0.0f) ? (uint32_t)lround(ride.distanceKm * 100000.0) : 0;
  fitU(distCm, 4);

  bool spdValid = speedAvailable() && ride.speedKmh >= 0.0f;
  uint32_t rawSpd = spdValid ? (uint32_t)constrain(lround(ride.speedKmh / 3.6 * 1000.0), 0L, 65534L) : 0xFFFFFFFFUL;
  fitU(spdValid ? (uint16_t)rawSpd : 0xFFFFU, 2);

  bool pwrValid = (sportMode == SPORT_RIDE) && (blePowerReady || virtualPowerActive) && ride.powerW >= 0 && ride.powerW < 65535;
  fitU(pwrValid ? (uint16_t)ride.powerW : 0xFFFFU, 2);

  bool gradeValid = gradeAvailableForRecord();
  int16_t rawGrade = gradeValid ? (int16_t)constrain(lroundf(ride.gradePercent * 100.0f), -32767L, 32767L) : (int16_t)0x7FFF;
  fitU((uint16_t)rawGrade, 2);

  uint32_t recTotalCycles = 0xFFFFFFFFUL;
  if (isFootSport() && imu.isReady()) {
    recTotalCycles = ride.stepCount / 2;
  } else if (sportMode == SPORT_RIDE && bikeCadSamples > 0) {
    recTotalCycles = (uint32_t)lroundf(bikeTotalCycles);
  }
  fitU(recTotalCycles, 4);

  uint16_t recCals = (calorieSeconds > 0) ? (uint16_t)constrain(lroundf(calorieEstimate), 0L, 65534L) : 0xFFFFU;
  fitU(recCals, 2);

  fitU(fracCad, 1);
  fitU(rawSpd, 4);
  fitU(rawAlt, 4);

  uint16_t stepLenRaw = 0xFFFFU;
  if (isFootSport() && imu.isReady() && ride.strideLengthM > 0.1f) {
    stepLenRaw = (uint16_t)constrain(lroundf(ride.strideLengthM * 10000.0f), 1000L, 65534L);
  }
  fitU(stepLenRaw, 2);

  if (fitFailed || activityFile.getWriteError()) {
    fitFailed = true;
    activityMessage = "SD WRITE ERROR";
    activityFile.close();
  } else {
    activityPoints++;
  }
}

// Writes either a Lap (19) or Session (18) summary using the exact official FIT Profile field numbers.
static void fitWriteSummaryMsg(bool isSession, uint32_t endTs, uint32_t elapsedMs, uint32_t timerMs) {
  uint8_t off = isSession ? 1 : 0;
  std::initializer_list<FitField> lapFields = {
    {253, 4, 0x86}, {2, 4, 0x86}, {7, 4, 0x86}, {8, 4, 0x86}, {9, 4, 0x86}, {10, 4, 0x86}, {11, 2, 0x84},
    {uint8_t(13 + off), 2, 0x84}, // avg_speed (13/14)
    {uint8_t(14 + off), 2, 0x84}, // max_speed (14/15)
    {uint8_t(15 + off), 1, 0x02}, // avg_heart_rate (15/16)
    {uint8_t(16 + off), 1, 0x02}, // max_heart_rate (16/17)
    {uint8_t(17 + off), 1, 0x02}, // avg_cadence (17/18)
    {uint8_t(18 + off), 1, 0x02}, // max_cadence (18/19)
    {uint8_t(19 + off), 2, 0x84}, // avg_power (19/20)
    {uint8_t(20 + off), 2, 0x84}, // max_power (20/21)
    {uint8_t(21 + off), 2, 0x84}, // total_ascent (21/22)
    {uint8_t(22 + off), 2, 0x84}, // total_descent (22/23)
    {uint8_t(isSession ? 5 : 25), 1, 0x00},  // sport
    {uint8_t(isSession ? 6 : 39), 1, 0x00},  // sub_sport
    {uint8_t(isSession ? 64 : 63), 1, 0x02}, // min_heart_rate
    {uint8_t(isSession ? 92 : 80), 1, 0x02}, // avg_fractional_cadence
    {uint8_t(isSession ? 93 : 81), 1, 0x02}, // max_fractional_cadence
    {uint8_t(isSession ? 124 : 110), 4, 0x86}, // enhanced_avg_speed
    {uint8_t(isSession ? 125 : 111), 4, 0x86}  // enhanced_max_speed
  };
  if (isSession) {
    fitDef(2, 18, {
      {253, 4, 0x86}, {2, 4, 0x86}, {7, 4, 0x86}, {8, 4, 0x86}, {9, 4, 0x86}, {10, 4, 0x86}, {11, 2, 0x84},
      {14, 2, 0x84}, {15, 2, 0x84}, {16, 1, 0x02}, {17, 1, 0x02}, {18, 1, 0x02}, {19, 1, 0x02},
      {20, 2, 0x84}, {21, 2, 0x84}, {22, 2, 0x84}, {23, 2, 0x84},
      {5, 1, 0x00}, {6, 1, 0x00}, {64, 1, 0x02}, {92, 1, 0x02}, {93, 1, 0x02},
      {124, 4, 0x86}, {125, 4, 0x86}, {25, 2, 0x84}, {26, 2, 0x84}
    });
  } else {
    fitDef(2, 19, lapFields);
  }

  uint32_t totalDistCm = (ride.distanceKm >= 0.0f) ? (uint32_t)lround(ride.distanceKm * 100000.0) : 0;
  uint32_t totalCycles = 0xFFFFFFFFUL;
  if (isFootSport() && imu.isReady() && ride.stepCount > 0) {
    totalCycles = (ride.stepCount + 1) / 2; // Rounded double-step strides so Strava (cycles * 2) matches stepCount
  } else if (sportMode == SPORT_RIDE && bikeCadSamples > 0) {
    totalCycles = (uint32_t)lroundf(bikeTotalCycles);
  }

  uint16_t totalCal = (calorieSeconds > 0) ? (uint16_t)constrain(lroundf(calorieEstimate), 0L, 65534L) : 0xFFFFU;
  uint32_t avgSpdRaw = (ride.elapsedSec > 0 && ride.avgSpeedKmh >= 0.0f) ? (uint32_t)constrain(lround(ride.avgSpeedKmh / 3.6 * 1000.0), 0L, 65534L) : 0xFFFFFFFFUL;
  uint32_t maxSpdRaw = (ride.maxSpeedKmh > 0.0f) ? (uint32_t)constrain(lround(ride.maxSpeedKmh / 3.6 * 1000.0), 0L, 65534L) : 0xFFFFFFFFUL;

  uint8_t avgHrVal = (hrSamples > 0) ? (uint8_t)constrain((long)(hrSum / hrSamples), 1L, 254L) : 255;
  uint8_t maxHrVal = (hrSamples > 0 && hrMax > 0) ? (uint8_t)constrain(hrMax, 1, 254) : 255;
  uint8_t minHrVal = (hrSamples > 0 && hrMin < 255) ? (uint8_t)constrain(hrMin, 1, 254) : 255;

  uint8_t avgCadVal = 255, maxCadVal = 255, avgFracCad = 255, maxFracCad = 255;
  if (isFootSport() && footCadSamples > 0) {
    float avgHalf = ((float)footCadSum / (float)footCadSamples) * 0.5f;
    avgCadVal = (uint8_t)constrain((int)floorf(avgHalf), 0, 254);
    avgFracCad = (uint8_t)constrain((int)lroundf((avgHalf - (float)avgCadVal) * 128.0f), 0, 127);
    maxCadVal = (uint8_t)constrain(footCadMax / 2, 0, 254);
    maxFracCad = (footCadMax & 1) ? 64 : 0;
  } else if (sportMode == SPORT_RIDE && bikeCadSamples > 0) {
    float avgRpm = (float)bikeCadSum / (float)bikeCadSamples;
    avgCadVal = (uint8_t)constrain((int)floorf(avgRpm), 0, 254);
    avgFracCad = (uint8_t)constrain((int)lroundf((avgRpm - (float)avgCadVal) * 128.0f), 0, 127);
    maxCadVal = (uint8_t)constrain(bikeCadMax, 0, 254);
    maxFracCad = 0;
  }

  uint16_t avgPwrVal = (sportMode == SPORT_RIDE && powerSamples > 0) ? (uint16_t)constrain((long)(powerSum / powerSamples), 0L, 65534L) : 0xFFFFU;
  uint16_t maxPwrVal = (sportMode == SPORT_RIDE && powerSamples > 0) ? (uint16_t)constrain(ride.maxPowerW, 0, 65534) : 0xFFFFU;
  uint16_t ascentVal = altHadValid ? (uint16_t)constrain(lroundf(ride.elevationGainM), 0L, 65534L) : 0xFFFFU;
  uint16_t descentVal = altHadValid ? (uint16_t)constrain(lroundf(ride.elevationLossM), 0L, 65534L) : 0xFFFFU;
  uint8_t fitSport = (sportMode == SPORT_WALK) ? 11 : (sportMode == SPORT_RUN ? 1 : 2);

  fitU(2, 1);
  fitU(endTs, 4);
  fitU(fitStart, 4);
  fitU(elapsedMs, 4);
  fitU(timerMs, 4);
  fitU(totalDistCm, 4);
  fitU(totalCycles, 4);
  fitU(totalCal, 2);
  fitU(avgSpdRaw == 0xFFFFFFFFUL ? 0xFFFFU : (uint16_t)avgSpdRaw, 2);
  fitU(maxSpdRaw == 0xFFFFFFFFUL ? 0xFFFFU : (uint16_t)maxSpdRaw, 2);
  fitU(avgHrVal, 1);
  fitU(maxHrVal, 1);
  fitU(avgCadVal, 1);
  fitU(maxCadVal, 1);
  fitU(avgPwrVal, 2);
  fitU(maxPwrVal, 2);
  fitU(ascentVal, 2);
  fitU(descentVal, 2);
  fitU(fitSport, 1);
  fitU(0, 1); // sub_sport = generic
  fitU(minHrVal, 1);
  fitU(avgFracCad, 1);
  fitU(maxFracCad, 1);
  fitU(avgSpdRaw, 4);
  fitU(maxSpdRaw, 4);
  if (isSession) {
    fitU(0, 2); // first_lap_index
    fitU(1, 2); // num_laps
  }
}

static void fitFooter() {
  fitEvent(4); // timer stop_all
  uint32_t end = fitNow();
  uint32_t elapsedMs = millis() - fitWallStart;
  uint32_t timerMs = ride.elapsedSec * 1000UL;

  fitWriteSummaryMsg(false, end, elapsedMs, timerMs); // Lap (19)
  fitWriteSummaryMsg(true, end, elapsedMs, timerMs);  // Session (18)

  // Global 34 (activity): total_timer_time(0), num_sessions(1), type(2), event(3), event_type(4), local_timestamp(5)
  fitDef(3, 34, {{253, 4, 0x86}, {0, 4, 0x86}, {1, 2, 0x84}, {2, 1, 0}, {3, 1, 0}, {4, 1, 0}, {5, 4, 0x86}});
  fitU(3, 1);
  fitU(end, 4);
  fitU(timerMs, 4);
  fitU(1, 2);
  fitU(0, 1);
  fitU(26, 1);
  fitU(1, 1);
  fitU(fitLocalTimestamp(end), 4);

}

static bool fitFinish() {
  fitFooter();
  uint32_t size = activityFile.position() - 14;
  activityFile.flush();
  uint8_t h[14] = {14, 0x10, 0xD0, 0x07, 0, 0, 0, 0, '.', 'F', 'I', 'T', 0, 0};
  for (int i = 0; i < 4; i++) h[4 + i] = size >> (8 * i);
  uint16_t c = 0;
  for (int i = 0; i < 12; i++) c = fitCRC(c, h[i]);
  h[12] = c;
  h[13] = c >> 8;
  // A 14-byte header with its own CRC leaves a zero CRC seed for the body.
  // Append before patching the header, keeping the checkpoint prefix intact.
  uint8_t tail[] = {uint8_t(fitBodyCrc), uint8_t(fitBodyCrc >> 8)};
  bool ok = !fitFailed && activityFile.write(tail, 2) == 2 &&
            activityFile.seek(0) && activityFile.write(h, 14) == 14;
  activityFile.flush();
  ok = ok && !activityFile.getWriteError() && activityFile.size() == size + 16;
  activityFile.close();
  return ok;
}
