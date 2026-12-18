with open("firmware/src/route_archive.h", "r", encoding="utf-8") as f:
    ra = f.read()

# 1. Update pass 0 speed calculation with outlier smoothing
old_pass0_speed = """                if(lastTSec>0 && tSec>lastTSec){
                  uint32_t dt=tSec-lastTSec;
                  if(dt>0 && dt<=120){
                    float spd=(d/dt)*3600.0f;
                    if(spd>=1.2f && spd<100.0f){
                      movingDuration += dt;
                      gpxSpeedSum+=spd; gpxSpeedCount++;
                      float accel = (lastSpd > 0 && dt > 0) ? fabs(spd - lastSpd) / dt : 0;
                      if(spd > gpxSpeedMax && spd < 90.0f && accel < 4.0f) gpxSpeedMax=spd;
                      lastSpd = spd;
                    }
                  }
                }"""

new_pass0_speed = """                if(lastTSec>0 && tSec>lastTSec){
                  uint32_t dt=tSec-lastTSec;
                  if(dt>0 && dt<=120){
                    float rawSpd=(d/dt)*3600.0f;
                    if(rawSpd>=1.2f && rawSpd<100.0f){
                      float maxDelta = 2.0f * 3.6f * dt;
                      float spd = (lastSpd > 0 && fabs(rawSpd - lastSpd) > maxDelta)
                                  ? (rawSpd > lastSpd ? lastSpd + maxDelta : lastSpd - maxDelta)
                                  : rawSpd;
                      movingDuration += dt;
                      gpxSpeedSum+=spd; gpxSpeedCount++;
                      if(spd > gpxSpeedMax && spd < 80.0f) gpxSpeedMax=spd;
                      lastSpd = spd;
                    }
                  }
                }"""

if old_pass0_speed in ra:
    ra = ra.replace(old_pass0_speed, new_pass0_speed)
    print("Updated pass 0 speed in route_archive.h")
else:
    print("Warning: old_pass0_speed not found")

# 2. Update pass 1 speed & power calculation with outlier smoothing
old_pass1_speed = """                if(lastTSec>0 && tSec>lastTSec){
                  uint32_t dt=tSec-lastTSec;
                  if(dt>0 && dt<=120){
                    float spd=(haversineKm(lastA,lastB,a,b)/dt)*3600.0f;
                    if(spd>=0 && spd<120.0f){
                      archiveSpeedValues[bucket]=spd;
                      // Estimated cycling power curve from speed physics
                      float vMps = spd * (1.0f / 3.6f);
                      float pRoll = 3.7f * vMps;
                      float pAero = 0.20f * (vMps * vMps * vMps);
                      float pwr = (pRoll + pAero) / 0.97f;
                      if(pwr > 0){
                        archivePowerValues[bucket] = pwr;
                        if(pwr > archivePowerTop) archivePowerTop = pwr;
                      }
                    }
                  }
                }"""

new_pass1_speed = """                if(lastTSec>0 && tSec>lastTSec){
                  uint32_t dt=tSec-lastTSec;
                  if(dt>0 && dt<=120){
                    float rawSpd=(haversineKm(lastA,lastB,a,b)/dt)*3600.0f;
                    float maxDelta = 2.0f * 3.6f * dt;
                    float spd = (lastSpd > 0 && fabs(rawSpd - lastSpd) > maxDelta)
                                ? (rawSpd > lastSpd ? lastSpd + maxDelta : lastSpd - maxDelta)
                                : rawSpd;
                    if(spd>=0 && spd<80.0f){
                      archiveSpeedValues[bucket]=spd;
                      // Estimated cycling power curve from speed physics
                      float vMps = spd * (1.0f / 3.6f);
                      float pRoll = 3.7f * vMps;
                      float pAero = 0.20f * (vMps * vMps * vMps);
                      float pwr = (pRoll + pAero) / 0.97f;
                      if(pwr > 0){
                        archivePowerValues[bucket] = pwr;
                        if(pwr > archivePowerTop) archivePowerTop = pwr;
                      }
                    }
                  }
                }"""

if old_pass1_speed in ra:
    ra = ra.replace(old_pass1_speed, new_pass1_speed)
    print("Updated pass 1 speed in route_archive.h")
else:
    print("Warning: old_pass1_speed not found")

# 3. Update summary calculation in readGPX
old_summary_calc = """  if(gpxHrCount>0 || gpxSpeedCount>0){
    archiveCsvLoaded=true;
    if(!archiveSummary["seconds"].is<uint32_t>() || archiveSummary["seconds"].as<uint32_t>()==0){
      uint32_t activeSec = (movingDuration > 0) ? movingDuration : totalDuration;
      archiveSummary["seconds"]=activeSec;
      if(!archiveSummary["distanceKm"].is<float>() || archiveSummary["distanceKm"].as<float>() <= 0.001f){
        archiveSummary["distanceKm"]=previewKm;
      }
      if(!archiveSummary["elevationGainM"].is<float>() || archiveSummary["elevationGainM"].as<float>() <= 0.001f){
        archiveSummary["elevationGainM"]=previewGain;
      }
      if(gpxHrCount>0){
        float avgHr=(float)gpxHrSum/gpxHrCount;
        archiveSummary["avgHeartRate"]=avgHr;
        archiveSummary["maxHeartRate"]=gpxHrMax;
        int cal=(int)(((-55.0969f+0.6309f*avgHr+0.1988f*75.0f+0.2017f*30.0f)/4.184f)*(activeSec/60.0f));
        if(cal<50 && activeSec>300) cal=(int)(previewKm*32.0f);
        archiveSummary["caloriesEstimate"]=cal;
      }
      if(gpxSpeedCount>0){
        float avgSpd=(activeSec>0)?(previewKm/(activeSec/3600.0f)):((float)gpxSpeedSum/gpxSpeedCount);
        archiveSummary["avgSpeedKmh"]=avgSpd;
        archiveSummary["maxSpeedKmh"]=gpxSpeedMax;
      }
      uint32_t startEpoch = (t0Sec > 0) ? t0Sec : tEndSec;
      if(startEpoch>0){
        archiveSummary["completedEpoch"]=startEpoch;
        time_t tt=(time_t)startEpoch; struct tm local; localtime_r(&tt,&local);
        char b[40]; strftime(b,sizeof b,"%d %b, %Y %I:%M%p",&local);if(b[12]=='0')memmove(b+12,b+13,strlen(b+13)+1);
        completedText=b;
      }
    }
  }"""

new_summary_calc = """  if(gpxHrCount>0 || gpxSpeedCount>0){
    archiveCsvLoaded=true;
    // Always refresh metrics from parsed GPX track
    uint32_t activeSec = (movingDuration > 0) ? movingDuration : totalDuration;
    archiveSummary["seconds"]=activeSec;
    archiveSummary["movingSeconds"]=activeSec;
    archiveSummary["elapsedSeconds"]=totalDuration;
    archiveSummary["distanceKm"]=previewKm;
    archiveSummary["elevationGainM"]=previewGain;
    if(gpxHrCount>0){
      float avgHr=(float)gpxHrSum/gpxHrCount;
      archiveSummary["avgHeartRate"]=avgHr;
      archiveSummary["maxHeartRate"]=gpxHrMax;
      int cal=(int)(((-55.0969f+0.6309f*avgHr+0.1988f*75.0f+0.2017f*30.0f)/4.184f)*(activeSec/60.0f));
      if(cal<50 && activeSec>300) cal=(int)(previewKm*32.0f);
      archiveSummary["caloriesEstimate"]=cal;
    }
    if(gpxSpeedCount>0){
      float avgSpd=(activeSec>0)?(previewKm/(activeSec/3600.0f)):((float)gpxSpeedSum/gpxSpeedCount);
      archiveSummary["avgSpeedKmh"]=avgSpd;
      archiveSummary["maxSpeedKmh"]=gpxSpeedMax;
    }
    uint32_t startEpoch = (t0Sec > 0) ? t0Sec : tEndSec;
    if(startEpoch>0){
      archiveSummary["startEpoch"]=startEpoch;
      archiveSummary["completedEpoch"]=startEpoch;
      time_t tt=(time_t)startEpoch; struct tm local; localtime_r(&tt,&local);
      char b[40]; strftime(b,sizeof b,"%d %b, %Y %I:%M%p",&local);if(b[12]=='0')memmove(b+12,b+13,strlen(b+13)+1);
      completedText=b;
    }
  }"""

if old_summary_calc in ra:
    ra = ra.replace(old_summary_calc, new_summary_calc)
    print("Updated summary calculation in route_archive.h")
else:
    print("Warning: old_summary_calc not found")

# 4. Update loadArchive to handle startEpoch and write back updated summary
old_load_archive = """  File f=SD_MMC.open(summary,FILE_READ);
  if(f){deserializeJson(archiveSummary,f);f.close();time_t t=archiveSummary["completedEpoch"]|0;if(t){struct tm local;localtime_r(&t,&local);char b[40];strftime(b,sizeof b,"%d %b, %Y %I:%M%p",&local);if(b[12]=='0')memmove(b+12,b+13,strlen(b+13)+1);completedText=b;}}"""

new_load_archive = """  File f=SD_MMC.open(summary,FILE_READ);
  if(f){
    deserializeJson(archiveSummary,f);
    f.close();
    time_t t=0;
    if(archiveSummary["startEpoch"].is<uint32_t>() && archiveSummary["startEpoch"].as<uint32_t>() > 0){
      t = archiveSummary["startEpoch"].as<uint32_t>();
    } else if(archiveSummary["completedEpoch"].is<uint32_t>()){
      t = archiveSummary["completedEpoch"].as<uint32_t>();
      uint32_t sec = archiveSummary["seconds"] | 0;
      if(t > sec && sec > 0) t = t - sec; // End time -> Start time
    }
    if(t){
      struct tm local;
      localtime_r(&t,&local);
      char b[40];
      strftime(b,sizeof b,"%d %b, %Y %I:%M%p",&local);
      if(b[12]=='0')memmove(b+12,b+13,strlen(b+13)+1);
      completedText=b;
    }
  }"""

if old_load_archive in ra:
    ra = ra.replace(old_load_archive, new_load_archive)
    print("Updated loadArchive in route_archive.h")
else:
    print("Warning: old_load_archive not found")

# 5. Auto-cache / update summary rewrite
old_autocache = """  // Auto-cache synthesized summary if missing on SD card
  uint32_t sumSec = archiveSummary["seconds"] | 0;
  if(!SD_MMC.exists(summary) && archiveSummary.size() > 0 && sumSec > 0){
    File sf = SD_MMC.open(summary, FILE_WRITE);
    if(sf){
      serializeJson(archiveSummary, sf);
      sf.close();
    }
  }"""

new_autocache = """  // Auto-cache / refresh updated summary on SD card
  uint32_t sumSec = archiveSummary["seconds"] | 0;
  if(archiveSummary.size() > 0 && sumSec > 0){
    File sf = SD_MMC.open(summary, FILE_WRITE);
    if(sf){
      serializeJson(archiveSummary, sf);
      sf.close();
    }
  }"""

if old_autocache in ra:
    ra = ra.replace(old_autocache, new_autocache)
    print("Updated autocache in route_archive.h")
else:
    print("Warning: old_autocache not found")

with open("firmware/src/route_archive.h", "w", encoding="utf-8") as f:
    f.write(ra)

with open("schematikIO-Export/src/route_archive.h", "w", encoding="utf-8") as f:
    f.write(ra)

print("Synchronized route_archive.h to both firmware and schematikIO-Export")
