with open('firmware/src/firmware.cpp', 'r', encoding='utf-8') as f:
    text = f.read()

# 1. Update grade calculation to use smoothed grade and avoid noise spikes
old_grade = '''        float altDelta = ride.altM - lastAltM;
        ride.gradePercent = constrain((altDelta / (delta * 1000.0f)) * 100.0f, -30.0f, 30.0f);
        lastAltM = ride.altM;'''

new_grade = '''        float altDelta = ride.altM - lastAltM;
        float rawGrade = (altDelta / (delta * 1000.0f)) * 100.0f;
        ride.gradePercent = constrain((0.65f * ride.gradePercent) + (0.35f * rawGrade), -30.0f, 30.0f);
        lastAltM = ride.altM;'''

old_grade_c = old_grade.replace('\r\n', '\n')
new_grade_c = new_grade.replace('\r\n', '\n')
text_c = text.replace('\r\n', '\n')

assert old_grade_c in text_c, 'old_grade not found'
text_c = text_c.replace(old_grade_c, new_grade_c, 1)

# 2. Update Baro + GPS altitude fusion in loop()
old_alt_calc = '''  if(bmpOk && millis()-sensorMs>500){sensorMs=millis();
    if(bmp.performReading()&&isfinite(bmp.pressure)&&bmp.pressure>=30000&&bmp.pressure<=125000)
      ride.altM=44330.0f*(1.0f-powf(bmp.pressure/101325.0f,0.1903f));
    else {bmpOk=false;uiRevision++;}
  }
  static uint32_t retryMs=0;
  if(millis()-retryMs>5000){retryMs=millis();
    if(!bmpOk)bmpOk=beginBarometer();
    bool present=externalPresent(0x20);
    if(!present)buttonsOk=false;
    else if(!buttonsOk){buttonsOk=externalPresent(0x20) && buttons.begin_I2C(0x20,&Wire);if(buttonsOk)for(int i=0;i<4;i++)buttons.pinMode(i,INPUT_PULLUP);}
    if(compass.ready && compass.lastSample && millis()-compass.lastSample > 3000) compass.ready=false;
    else if(!compass.ready && externalPresent(0x0D)) compass.begin();
    if(!touchReady)initQuickTouch();
  }
  if(!bmpOk || runningMode) ride.altM = ride.gpsFixed && gps.altitude.isValid() && gps.altitude.age()<3000 ? gps.altitude.meters() : 0;
  if(!ride.gpsFixed) {ride.lat=0;ride.lon=0;ride.gradePercent=0;nav.remainDistKm=0;lastLat=0;lastLon=0;}'''

new_alt_calc = '''  static float filteredGpsAlt = 0.0f;
  static float baroSeaLevelPressure = 101325.0f; // Pa, auto-calibrated by GPS

  // Barometer reading + GPS pressure calibration
  if(bmpOk && millis()-sensorMs>500){
    sensorMs=millis();
    if(bmp.performReading()&&isfinite(bmp.pressure)&&bmp.pressure>=30000&&bmp.pressure<=125000){
      // When GPS fix is solid, continuously calibrate sea-level reference pressure:
      if (ride.gpsFixed && gps.altitude.isValid() && gps.altitude.age() < 2500 && startSatellites() >= 6) {
        float gpsAlt = (float)gps.altitude.meters();
        if (gpsAlt > -200.0f && gpsAlt < 9000.0f) {
          float pTarget = bmp.pressure / powf(1.0f - (gpsAlt / 44330.0f), 5.255f);
          if (pTarget >= 90000.0f && pTarget <= 110000.0f) {
            baroSeaLevelPressure = (0.998f * baroSeaLevelPressure) + (0.002f * pTarget);
          }
        }
      }
      float baroAlt = 44330.0f * (1.0f - powf(bmp.pressure / baroSeaLevelPressure, 0.1903f));
      ride.altM = baroAlt;
    } else {
      bmpOk=false;
      uiRevision++;
    }
  }

  // Periodic sensor probe (every 5 seconds)
  static uint32_t retryMs=0;
  if(millis()-retryMs>5000){
    retryMs=millis();
    if(!bmpOk)bmpOk=beginBarometer();
    bool present=externalPresent(0x20);
    if(!present)buttonsOk=false;
    else if(!buttonsOk){buttonsOk=externalPresent(0x20) && buttons.begin_I2C(0x20,&Wire);if(buttonsOk)for(int i=0;i<4;i++)buttons.pinMode(i,INPUT_PULLUP);}
    if(compass.ready && compass.lastSample && millis()-compass.lastSample > 3000) compass.ready=false;
    else if(!compass.ready && externalPresent(0x0D)) compass.begin();
    if(!touchReady)initQuickTouch();
  }

  // Filtered GPS altitude fallback when barometer is offline or in running mode
  if(!bmpOk || runningMode) {
    if (ride.gpsFixed && gps.altitude.isValid() && gps.altitude.age() < 3000) {
      float rawAlt = (float)gps.altitude.meters();
      if (filteredGpsAlt == 0.0f || !isfinite(filteredGpsAlt)) {
        filteredGpsAlt = rawAlt;
      } else {
        // Low-pass exponential moving average to reject GPS vertical noise jitter
        filteredGpsAlt = (0.80f * filteredGpsAlt) + (0.20f * rawAlt);
      }
      ride.altM = filteredGpsAlt;
    }
  }

  // Zero out slope jitter when stationary or moving under 2.0 km/h
  if (ride.speedKmh < 2.0f) {
    ride.gradePercent = 0.0f;
  }
  if(!ride.gpsFixed) {ride.lat=0;ride.lon=0;ride.gradePercent=0;nav.remainDistKm=0;lastLat=0;lastLon=0;}'''

old_alt_calc_c = old_alt_calc.replace('\r\n', '\n')
new_alt_calc_c = new_alt_calc.replace('\r\n', '\n')

assert old_alt_calc_c in text_c, 'old_alt_calc not found'
text_c = text_c.replace(old_alt_calc_c, new_alt_calc_c, 1)

if '\r\n' in text:
    text_c = text_c.replace('\n', '\r\n')

with open('firmware/src/firmware.cpp', 'w', encoding='utf-8') as f:
    f.write(text_c)

print('Updated elevation and grade fusion in firmware.cpp successfully!')
