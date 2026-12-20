#pragma once
struct ArchivePoint {double lat,lon;float ele;};
ArchivePoint* preview = nullptr;int previewLen=0;

struct PsramScratch {
  char* p = nullptr;
  explicit PsramScratch(size_t n) {
    p = (char*)heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!p) p = (char*)malloc(n);
  }
  ~PsramScratch() {
    if (p) heap_caps_free(p);
  }
};
float previewKm=0,previewGain=0;bool previewElevation=false;
String previewPath,completedText;JsonDocument archiveSummary;

// Route preview interactive zoom and procedural map state
static int previewZoomLevel = 0; // 0 = Overview (instant, no basemap), 1 = Street 1x, 2 = Street 2x
static double previewPanLat = 0.0;
static double previewPanLon = 0.0;
static double previewScale = 1.0;
static bool mapPanGesture = false;
static double startPanLat = 0.0;
static double startPanLon = 0.0;

// Graph cache for HR, Speed, Power, and Cadence so we never re-read SD CSV on every screen redraw:
static float archiveHrValues[100];
static float archiveSpeedValues[100];
static float archivePowerValues[100];
static float archiveCadenceValues[100];
static float archiveHrTop = 0;
static float archiveSpeedTop = 0;
static float archivePowerTop = 0;
static float archiveCadenceTop = 0;
static bool archiveCsvLoaded = false;

static uint32_t parseIsoEpoch(const char* s){
  if(!s)return 0;
  while(*s==' '||*s=='\t')s++;
  if(strlen(s)<19)return 0;
  int y=(s[0]-'0')*1000+(s[1]-'0')*100+(s[2]-'0')*10+(s[3]-'0');
  int m=(s[5]-'0')*10+(s[6]-'0');
  int d=(s[8]-'0')*10+(s[9]-'0');
  int h=(s[11]-'0')*10+(s[12]-'0');
  int mn=(s[14]-'0')*10+(s[15]-'0');
  int sc=(s[17]-'0')*10+(s[18]-'0');
  // Civil calendar algorithm to calculate true UTC seconds since 1970-01-01
  y -= (m <= 2);
  int era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = (unsigned)(y - era * 400);
  unsigned doy = (153 * (m + (m <= 2 ? 9 : -3)) + 2) / 5 + d - 1;
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  long long days = (long long)era * 146097LL + doe - 719468LL;
  return (uint32_t)(days * 86400LL + h * 3600 + mn * 60 + sc);
}

// Fast stream-buffered GPX parser (4096-byte blocks, zero heap thrashing, ~50-80ms total)
static bool readGPX(String path){
  previewLen=0;previewKm=0;previewGain=0;previewElevation=false;previewPath=path;
  if(!preview)return false;
  uint32_t count=0;
  uint32_t t0Sec=0,tEndSec=0;
  uint32_t gpxHrSum=0,gpxHrCount=0;float gpxHrMax=0;
  double gpxSpeedSum=0;uint32_t gpxSpeedCount=0;float gpxSpeedMax=0;
  uint32_t totalDuration=0, movingDuration=0;
  float lastSpd=0;
  const int CHUNK_SIZE=4096;
  PsramScratch bufGuard(CHUNK_SIZE+256);
  char* buf=bufGuard.p;
  if(!buf)return false;

  for(int pass=0;pass<2;pass++){
    File f=SD_MMC.open(path,FILE_READ);if(!f)return false;
    uint32_t index=0;
    uint32_t stride=1;
    if(pass==1){stride=max(1UL,(unsigned long)((count+MAX_ROUTE-2)/(MAX_ROUTE-1)));}
    double lastA=0,lastB=0;float lastE=NAN;uint32_t lastTSec=0;float gpxElevMin=0,gpxElevMax=0;
    int carry=0;

    while(true){
      int toRead=CHUNK_SIZE-carry;
      int n=f.read((uint8_t*)(buf+carry),toRead);
      if(n<=0 && carry==0)break;
      int totalInBuf=carry+(n>0?n:0);
      buf[totalInBuf]='\0';

      int pos=0;
      while(pos<totalInBuf){
        char *p1=strstr(buf+pos,"<trkpt");
        char *p2=strstr(buf+pos,"<rtept");
        char *pt=nullptr;
        if(p1&&p2)pt=(p1<p2?p1:p2);
        else if(p1)pt=p1;
        else if(p2)pt=p2;

        if(!pt)break;

        char *pEnd=strstr(pt,"</trkpt>");
        int endTagLen=8;
        if(!pEnd){
          pEnd=strstr(pt,"</rtept>");
          if(pEnd)endTagLen=8;
        }
        if(!pEnd){
          char *pClose=strstr(pt,"/>");
          char *nextP1=strstr(pt+6,"<trkpt");
          char *nextP2=strstr(pt+6,"<rtept");
          char *nextPt=nextP1?(nextP2&&nextP2<nextP1?nextP2:nextP1):nextP2;
          if(pClose && (!nextPt || pClose<nextPt)){
            pEnd=pClose;
            endTagLen=2;
          }
        }

        if(!pEnd){
          pos=pt-buf;
          break;
        }

        char saved=*(pEnd+endTagLen);
        *(pEnd+endTagLen)='\0';

        char *latP=strstr(pt,"lat=\"");
        if(!latP)latP=strstr(pt,"lat='");
        char *lonP=strstr(pt,"lon=\"");
        if(!lonP)lonP=strstr(pt,"lon='");

        if(latP&&lonP){
          double a=strtod(latP+5,nullptr);
          double b=strtod(lonP+5,nullptr);
          if(fabs(a)<=90 && fabs(b)<=180){
            float ele=NAN;
            char *eleP=strstr(pt,"<ele>");
            if(eleP) ele=strtof(eleP+5,nullptr);

            uint32_t tSec=0;
            char *timeP=strstr(pt,"<time>");
            if(timeP) tSec=parseIsoEpoch(timeP+6);

            int hr=0;
            char *hrP=strstr(pt,":hr>");
            if(!hrP) hrP=strstr(pt,"<hr>");
            if(hrP){char *v=strchr(hrP,'>');if(v)hr=atoi(v+1);}

            if(!pass){
              if(index){
                double d=haversineKm(lastA,lastB,a,b);
                previewKm+=d;
                if(isfinite(ele)){
                  previewElevation=true;
                  if(!isfinite(lastE)){
                    lastE=ele; gpxElevMin=ele; gpxElevMax=ele;
                  }else{
                    if(ele < gpxElevMin){
                      gpxElevMin=ele; gpxElevMax=ele;
                    }else if(ele > gpxElevMax){
                      if(ele - gpxElevMin >= 2.5f){
                        previewGain += (ele - gpxElevMin);
                        gpxElevMin = ele; gpxElevMax = ele;
                      }else{
                        gpxElevMax = ele;
                      }
                    }else if(gpxElevMax - ele >= 2.0f){
                      gpxElevMin = ele; gpxElevMax = ele;
                    }
                  }
                }
                if(lastTSec>0 && tSec>lastTSec){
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
                }
              }
              if(t0Sec==0 && tSec>0) t0Sec=tSec;
              if(tSec>0) tEndSec=tSec;
              if(hr>30 && hr<240){
                gpxHrSum+=hr; gpxHrCount++;
                if((float)hr>gpxHrMax) gpxHrMax=(float)hr;
              }
              lastA=a;lastB=b;lastE=ele;lastTSec=tSec;
            }else{
              if((index%stride==0 || index+1==count) && previewLen<MAX_ROUTE){
                preview[previewLen++]={a,b,ele};
              }
              if(gpxHrCount>0 || gpxSpeedCount>0){
                int bucket=0;
                if(totalDuration>0 && tSec>=t0Sec){
                  bucket=constrain((int)((tSec-t0Sec)*99/totalDuration),0,99);
                } else {
                  bucket=constrain((int)(index*99/max(1UL,(unsigned long)(count-1))),0,99);
                }
                if(hr>30 && hr<240){
                  archiveHrValues[bucket]=(float)hr;
                }
                if(lastTSec>0 && tSec>lastTSec){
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
                }
              }
              lastA=a;lastB=b;lastTSec=tSec;
            }
            index++;
          }
        }

        *(pEnd+endTagLen)=saved;
        pos=(pEnd+endTagLen)-buf;
      }

      if(pos<totalInBuf && n>0){
        carry=totalInBuf-pos;
        if(carry>256)carry=256;
        memmove(buf,buf+totalInBuf-carry,carry);
      }else{
        carry=0;
      }

      if((index&127)==0)yield();
      if(n<=0)break;
    }

    f.close();
    if(!pass){
      count=index;
      if(count<2)return false;
      totalDuration=(tEndSec>=t0Sec && t0Sec>0)?(tEndSec-t0Sec):0;
      if(gpxHrCount>0 || gpxSpeedCount>0){
        archiveHrTop=gpxHrMax;
        archiveSpeedTop=gpxSpeedMax;
        archivePowerTop=0;
        for(int i=0;i<100;i++){archiveHrValues[i]=NAN;archiveSpeedValues[i]=NAN;archivePowerValues[i]=NAN;}
      }
    }
  }

  if(gpxHrCount>0 || gpxSpeedCount>0){
    archiveCsvLoaded=true;
    // Refresh metrics from parsed GPX track only if summary not already present
    uint32_t activeSec = (movingDuration > 0) ? movingDuration : totalDuration;
    if (!archiveSummary["distanceKm"].is<float>() || archiveSummary["distanceKm"].as<float>() <= 0.01f) {
      archiveSummary["seconds"]=activeSec;
      archiveSummary["movingSeconds"]=activeSec;
      archiveSummary["elapsedSeconds"]=totalDuration;
      archiveSummary["distanceKm"]=previewKm;
      archiveSummary["elevationGainM"]=previewGain;
      if(gpxHrCount>0 && cfg.massConfirmed && cfg.ageYears>=18 && cfg.ageYears<=80 && cfg.calorieSex){
        float avgHr=(float)gpxHrSum/gpxHrCount;
        archiveSummary["avgHeartRate"]=avgHr;
        archiveSummary["maxHeartRate"]=gpxHrMax;
        float kj = (cfg.calorieSex == 1)
                 ? (-55.0969f + 0.6309f * avgHr + 0.1988f * cfg.riderMassKg + 0.2017f * cfg.ageYears)
                 : (-20.4022f + 0.4472f * avgHr - 0.1263f * cfg.riderMassKg + 0.074f * cfg.ageYears);
        int cal=(int)(max(0.0f, kj / 4.184f) * (activeSec / 60.0f));
        if(cal>0) archiveSummary["caloriesEstimate"]=cal;
      } else if(gpxHrCount>0){
        float avgHr=(float)gpxHrSum/gpxHrCount;
        archiveSummary["avgHeartRate"]=avgHr;
        archiveSummary["maxHeartRate"]=gpxHrMax;
      }
      if(gpxSpeedCount>0){
        float avgSpd=(activeSec>0)?(previewKm/(activeSec/3600.0f)):((float)gpxSpeedSum/gpxSpeedCount);
        archiveSummary["avgSpeedKmh"]=avgSpd;
        archiveSummary["maxSpeedKmh"]=gpxSpeedMax;
      }
    }
    uint32_t startEpoch = (t0Sec > 0) ? t0Sec : tEndSec;
    if(startEpoch>0){
      if (!archiveSummary["startEpoch"].is<uint32_t>() || archiveSummary["startEpoch"].as<uint32_t>() == 0) {
        archiveSummary["startEpoch"]=startEpoch;
        archiveSummary["completedEpoch"]=(tEndSec > 0) ? tEndSec : startEpoch;
      }
      time_t tt=(time_t)archiveSummary["startEpoch"].as<uint32_t>(); struct tm local; localtime_r(&tt,&local);
      char b[40]; strftime(b,sizeof b,"%d %b, %Y %I:%M%p",&local);if(b[12]=='0')memmove(b+12,b+13,strlen(b+13)+1);
      completedText=b;
    }
  }

  return previewLen>=2;
}

static bool loadArchiveCsv(String csvPath){
  File f=SD_MMC.open(csvPath,FILE_READ);
  if(!f)return false; // Preserve GPX-loaded HR/Speed data if CSV does not exist!

  archiveCsvLoaded=false;
  archiveHrTop=0;
  archiveSpeedTop=0;
  archivePowerTop=0;
  archiveCadenceTop=0;
  for(int i=0;i<100;i++){
    archiveHrValues[i]=NAN;
    archiveSpeedValues[i]=NAN;
    archivePowerValues[i]=NAN;
    archiveCadenceValues[i]=NAN;
  }

  uint32_t duration = archiveSummary["elapsedSeconds"].is<uint32_t>() && archiveSummary["elapsedSeconds"].as<uint32_t>() > 0
                    ? archiveSummary["elapsedSeconds"].as<uint32_t>()
                    : (archiveSummary["seconds"] | 0);

  // Fast seek to CSV tail to find true total elapsed seconds if not in summary
  size_t fsz = f.size();
  if (fsz > 64) {
    f.seek(fsz - 64);
    char tailBuf[68];
    int rlen = f.read((uint8_t*)tailBuf, 64);
    if (rlen > 0) {
      tailBuf[rlen] = '\0';
      String tail(tailBuf);
      int lastNl = tail.lastIndexOf('\n');
      if (lastNl > 0) {
        int prevNl = tail.lastIndexOf('\n', lastNl - 1);
        String lastLine = tail.substring(prevNl >= 0 ? prevNl + 1 : 0, lastNl);
        lastLine.trim();
        long endSec = strtol(lastLine.c_str(), nullptr, 10);
        if (endSec > (long)duration) {
          duration = (uint32_t)endSec;
          archiveSummary["elapsedSeconds"] = duration;
        }
      }
    }
    f.seek(0);
  }

  const int CHUNK_SIZE=2048;
  PsramScratch bufGuard(CHUNK_SIZE+256);
  char* buf=bufGuard.p;
  if(!buf){ f.close(); return false; }
  struct CsvBuckets {
    float hrSum[100], spdSum[100], pwrSum[100], cadSum[100];
    uint16_t hrCnt[100], spdCnt[100], pwrCnt[100], cadCnt[100];
  };
  PsramScratch bktGuard(sizeof(CsvBuckets));
  if(!bktGuard.p){ f.close(); return false; }
  CsvBuckets* bkts = (CsvBuckets*)bktGuard.p;
  memset(bkts, 0, sizeof(CsvBuckets));
  int carry=0;
  bool headerSkipped=false;

  uint64_t csvHrSum=0, csvCadSum=0, csvPwrSum=0;
  uint32_t csvHrCount=0, csvCadCount=0, csvPwrCount=0;
  int csvHrMax=0, csvHrMin=255, csvCadMax=0, csvPwrMax=0;

  while(true){
    int toRead=CHUNK_SIZE-carry;
    int n=f.read((uint8_t*)(buf+carry),toRead);
    if(n<=0 && carry==0)break;
    int totalInBuf=carry+(n>0?n:0);
    buf[totalInBuf]='\0';

    int pos=0;
    while(pos<totalInBuf){
      char *eol=strchr(buf+pos,'\n');
      if(!eol)break;

      *eol='\0';
      char *line=buf+pos;
      pos=(eol-buf)+1;

      if(!headerSkipped){
        headerSkipped=true;
        continue;
      }

      char *c1=strchr(line,',');
      if(!c1)continue;
      char *c2=strchr(c1+1,',');
      if(!c2)continue;
      char *c3=strchr(c2+1,',');
      char *c4=c3 ? strchr(c3+1,',') : nullptr;
      char *c5=c4 ? strchr(c4+1,',') : nullptr;

      long sec=strtol(line,nullptr,10);
      if(sec < 0) sec = 0;
      long long durDiv = max(1LL, (long long)duration);
      int bucket=constrain((int)(((long long)sec * 99LL) / durDiv), 0, 99);

      if(c1+1<c2){
        float hr=strtof(c1+1,nullptr);
        if(hr>30.0f && hr<250.0f){
          bkts->hrSum[bucket]+=hr;
          bkts->hrCnt[bucket]++;
          int hrInt=(int)lroundf(hr);
          csvHrSum+=(uint64_t)hrInt;
          csvHrCount++;
          if(hrInt>csvHrMax) csvHrMax=hrInt;
          if(hrInt<csvHrMin) csvHrMin=hrInt;
        }
      }
      float spd = -1.0f;
      if(c2 && (!c3 || c2+1<c3) && *(c2+1)!='\0'){
        spd=strtof(c2+1,nullptr);
        if(spd>=0.0f && spd<150.0f){
          bkts->spdSum[bucket]+=spd;
          bkts->spdCnt[bucket]++;
          if(spd>archiveSpeedTop)archiveSpeedTop=spd;
        }
      }

      // Parse 4th column (power) if non-empty
      float pwr = -1.0f;
      if(c3 && c4 && (c3 + 1 < c4)){
        pwr = strtof(c3 + 1, nullptr);
        if(pwr >= 0.0f && pwr < 3000.0f){
          csvPwrSum += (uint64_t)lroundf(pwr);
          csvPwrCount++;
          if((int)lroundf(pwr) > csvPwrMax) csvPwrMax = (int)lroundf(pwr);
        }
      }
      // If no explicit power in CSV, estimate power from speed physics using rider/bike config
      if(pwr <= 0.0f && spd > 1.0f){
        float vMps = spd * (1.0f / 3.6f);
        float totMass = max(30.0f, cfg.riderMassKg + cfg.bikeMassKg);
        float fRoll = totMass * 9.80665f * cfg.vpCrr;
        float fAero = 0.5f * 1.18f * cfg.vpCda * vMps * vMps;
        float denom = max(0.50f, 1.0f - cfg.vpLoss);
        pwr = ((fRoll + fAero) * vMps) / denom;
      }
      if(pwr > 0.0f){
        bkts->pwrSum[bucket] += pwr;
        bkts->pwrCnt[bucket]++;
      }

      // Parse 5th column (cadence) if non-empty
      if(c4 && (!c5 || c4 + 1 < c5) && *(c4 + 1) != '\0' && *(c4 + 1) != ','){
        int cad = atoi(c4 + 1);
        if(cad > 0 && cad <= 250){
          bkts->cadSum[bucket] += (float)cad;
          bkts->cadCnt[bucket]++;
          csvCadSum += (uint64_t)cad;
          csvCadCount++;
          if(cad > csvCadMax) csvCadMax = cad;
        }
      }
    }

    if(pos<totalInBuf && n>0){
      carry=totalInBuf-pos;
      if(carry>180)carry=180;
      memmove(buf,buf+totalInBuf-carry,carry);
    }else{
      carry=0;
    }

    if(n<=0)break;
  }

  f.close();
  for(int i=0;i<100;i++){
    if(bkts->hrCnt[i]>0){
      archiveHrValues[i]=(float)(bkts->hrSum[i]/bkts->hrCnt[i]);
      if(archiveHrValues[i]>archiveHrTop) archiveHrTop=archiveHrValues[i];
    }
    if(bkts->spdCnt[i]>0){
      archiveSpeedValues[i]=(float)(bkts->spdSum[i]/bkts->spdCnt[i]);
      if(archiveSpeedValues[i]>archiveSpeedTop) archiveSpeedTop=archiveSpeedValues[i];
    }
    if(bkts->pwrCnt[i]>0){
      archivePowerValues[i]=(float)(bkts->pwrSum[i]/bkts->pwrCnt[i]);
      if(archivePowerValues[i]>archivePowerTop) archivePowerTop=archivePowerValues[i];
    }
    if(bkts->cadCnt[i]>0){
      archiveCadenceValues[i]=(float)(bkts->cadSum[i]/bkts->cadCnt[i]);
      if(archiveCadenceValues[i]>archiveCadenceTop) archiveCadenceTop=archiveCadenceValues[i];
    }
  }

  // Smoothly interpolate short sensor dropout gaps so charts don't plummet to zero
  auto interpolateGaps = [](float* arr, int maxSpan) {
    int i = 0;
    while (i < 100) {
      if (isfinite(arr[i]) && arr[i] > 0.0f) { i++; continue; }
      int left = i - 1;
      int right = i;
      while (right < 100 && !(isfinite(arr[right]) && arr[right] > 0.0f)) right++;
      if (left >= 0 && right < 100 && (right - left - 1) <= maxSpan) {
        float v0 = arr[left], v1 = arr[right];
        int gap = right - left;
        for (int k = 1; k < gap; k++) {
          arr[left + k] = v0 + (v1 - v0) * ((float)k / (float)gap);
        }
      }
      i = right + 1;
    }
  };
  interpolateGaps(archiveHrValues, 15);
  interpolateGaps(archiveSpeedValues, 8);
  interpolateGaps(archivePowerValues, 8);
  interpolateGaps(archiveCadenceValues, 8);

  bool enriched = false;
  if(csvHrCount > 0 && (!archiveSummary["avgHeartRate"].is<float>() || archiveSummary["avgHeartRate"].as<float>() <= 1.0f)){
    float avgHr = (float)csvHrSum / (float)csvHrCount;
    archiveSummary["avgHeartRate"] = avgHr;
    archiveSummary["maxHeartRate"] = csvHrMax;
    if(csvHrMin < 255) archiveSummary["minHeartRate"] = csvHrMin;
    enriched = true;
  }
  if(!archiveSummary["caloriesEstimate"].is<float>() || archiveSummary["caloriesEstimate"].as<float>() <= 0.1f){
    uint32_t actSec = archiveSummary["seconds"] | (archiveSummary["movingSeconds"] | duration);
    if(actSec > 0){
      float wKg = constrain(cfg.riderMassKg, 30.0f, 200.0f);
      float age = (cfg.ageYears >= 12.0f && cfg.ageYears <= 90.0f) ? cfg.ageYears : 28.0f;
      float avgHr = (csvHrCount > 0) ? ((float)csvHrSum / (float)csvHrCount)
                  : (archiveSummary["avgHeartRate"].is<float>() ? archiveSummary["avgHeartRate"].as<float>() : 0.0f);
      float cal = 0.0f;
      if(avgHr >= 40.0f && avgHr <= 230.0f){
        float kjM = -55.0969f + 0.6309f * avgHr + 0.1988f * wKg + 0.2017f * age;
        float kjF = -20.4022f + 0.4472f * avgHr - 0.1263f * wKg + 0.074f * age;
        float kj = (cfg.calorieSex == 1) ? kjM : ((cfg.calorieSex == 2) ? kjF : 0.5f * (kjM + kjF));
        cal = max(0.0f, kj / 4.184f) * ((float)actSec / 60.0f);
      } else if(csvPwrCount > 0){
        float avgP = (float)csvPwrSum / (float)csvPwrCount;
        cal = ((avgP / 1000.0f) + 0.018f) * (float)actSec;
      } else {
        float avgSpd = archiveSummary["avgSpeedKmh"].is<float>() ? archiveSummary["avgSpeedKmh"].as<float>() : 0.0f;
        if(avgSpd <= 0.1f && previewKm > 0.01f) avgSpd = previewKm / ((float)actSec / 3600.0f);
        if(avgSpd >= 0.5f){
          String spStr = archiveSummary["sport"].is<const char*>() ? String(archiveSummary["sport"].as<const char*>()) : csvPath;
          spStr.toLowerCase();
          float met = (spStr.indexOf("walk") >= 0) ? constrain(2.0f + 0.65f * avgSpd, 2.3f, 6.5f)
                    : ((spStr.indexOf("run") >= 0) ? constrain(4.0f + 0.90f * avgSpd, 6.0f, 15.0f)
                                                   : constrain(3.5f + 0.30f * avgSpd, 3.5f, 12.0f));
          cal = (met * 3.5f * wKg / 200.0f) * ((float)actSec / 60.0f);
        }
      }
      if(cal > 0.5f){
        archiveSummary["caloriesEstimate"] = cal;
        enriched = true;
      }
    }
  }
  if(csvCadCount > 0 && (!archiveSummary["avgCadence"].is<float>() || archiveSummary["avgCadence"].as<float>() <= 0.1f)){
    archiveSummary["avgCadence"] = (float)csvCadSum / (float)csvCadCount;
    archiveSummary["maxCadence"] = csvCadMax;
    enriched = true;
  }
  if(csvPwrCount > 0 && (!archiveSummary["avgPowerW"].is<float>() || archiveSummary["avgPowerW"].as<float>() <= 0.1f)){
    archiveSummary["avgPowerW"] = (float)csvPwrSum / (float)csvPwrCount;
    archiveSummary["maxPowerW"] = csvPwrMax;
    enriched = true;
  }

  archiveCsvLoaded=true;
  return enriched;
}

static void loadArchive(String path){
  archiveSummary.clear();completedText="Completion unavailable";
  String summary=companion(path,".summary.json");
  if(!SD_MMC.exists(summary)){
    int slash=summary.lastIndexOf('/');
    String fn=slash>=0?summary.substring(slash+1):summary;
    if(SD_MMC.exists("/activities/"+fn)) summary="/activities/"+fn;
    else if(SD_MMC.exists("/routes/"+fn)) summary="/routes/"+fn;
    else if(SD_MMC.exists("/"+fn)) summary="/"+fn;
  }
  bool hadSummary = false;
  File f=SD_MMC.open(summary,FILE_READ);
  if(f){
    deserializeJson(archiveSummary,f);
    f.close();
    hadSummary = (archiveSummary.size() > 0 && archiveSummary["distanceKm"].as<float>() > 0.01f);
    time_t t=0;
    if(archiveSummary["startEpoch"].is<uint32_t>() && archiveSummary["startEpoch"].as<uint32_t>() > 0){
      t = archiveSummary["startEpoch"].as<uint32_t>();
    } else if(archiveSummary["completedEpoch"].is<uint32_t>()){
      t = archiveSummary["completedEpoch"].as<uint32_t>();
    }
    if(t){
      struct tm local;
      localtime_r(&t,&local);
      char b[40];
      strftime(b,sizeof b,"%d %b, %Y %I:%M%p",&local);
      if(b[12]=='0')memmove(b+12,b+13,strlen(b+13)+1);
      completedText=b;
    }
  }
  
  String gpxP=companion(path,".gpx");
  if(!SD_MMC.exists(gpxP)){
    int slash=gpxP.lastIndexOf('/');
    String fn=slash>=0?gpxP.substring(slash+1):gpxP;
    if(SD_MMC.exists("/routes/"+fn)) gpxP="/routes/"+fn;
    else if(SD_MMC.exists("/activities/"+fn)) gpxP="/activities/"+fn;
    else if(SD_MMC.exists("/"+fn)) gpxP="/"+fn;
  }
  readGPX(gpxP);

  String csvP=companion(path,".csv");
  if(!SD_MMC.exists(csvP)){
    int slash=csvP.lastIndexOf('/');
    String fn=slash>=0?csvP.substring(slash+1):csvP;
    if(SD_MMC.exists("/activities/"+fn)) csvP="/activities/"+fn;
    else if(SD_MMC.exists("/routes/"+fn)) csvP="/routes/"+fn;
    else if(SD_MMC.exists("/"+fn)) csvP="/"+fn;
  }
  bool csvEnriched = loadArchiveCsv(csvP);

  if(completedText=="Completion unavailable" && previewLen>=2){
    completedText=String(previewKm,2)+" km completed";
  }

  // Auto-cache / refresh updated summary on SD card if newly created or backfilled from CSV
  if((!hadSummary || csvEnriched) && archiveSummary.size() > 0){
    File sf = SD_MMC.open(summary, FILE_WRITE);
    if(sf){
      serializeJson(archiveSummary, sf);
      sf.close();
    }
  }
}

static void previewDraw(int y, int h, bool showControls = true) {
  if (y + h <= 28 || y >= 290) return;
  const int cardX = showControls ? 8 : 6;
  const int cardW = showControls ? 224 : 228;
  const int cardR = showControls ? 20 : 8;
  const uint16_t terrainBg = darkTheme ? 0x18E3 : 0xE71B;
  const uint16_t mapBorder = darkTheme ? 0x2945 : 0xC618;
  display.fillRoundRect(cardX, y, cardW, h, cardR, terrainBg);
  display.drawRoundRect(cardX, y, cardW, h, cardR, mapBorder);

  if (previewLen < 2) {
    centeredLabel(cardX, y + h / 2 - 4, cardW, "No GPX Route", 1, uiMuted());
    return;
  }

  // Clip boundaries inside map card
  const int clipX1 = cardX + 2;
  const int clipY1 = y + 2;
  const int clipX2 = cardX + cardW - 3;
  const int clipY2 = y + h - 3;

  double centerLat = 0.0;
  double centerLon = 0.0;
  double scale = 1.0;

  if (!showControls || previewZoomLevel == 0) {
    // --- MODE 0: FULL ROUTE OVERVIEW (Instantaneous, 0 basemap disk reads, never freezes) ---
    double minA = preview[0].lat, maxA = minA, minB = preview[0].lon, maxB = minB;
    for (int i = 1; i < previewLen; i++) {
      minA = min(minA, preview[i].lat);
      maxA = max(maxA, preview[i].lat);
      minB = min(minB, preview[i].lon);
      maxB = max(maxB, preview[i].lon);
    }
    centerLat = (minA + maxA) / 2.0;
    centerLon = (minB + maxB) / 2.0;
    double co = cos(radians(centerLat));
    double spanLonM = max(0.000001, (maxB - minB) * co * 111320.0);
    double spanLatM = max(0.000001, (maxA - minA) * 111320.0);
    double padW = showControls ? 30.0 : 40.0;
    double padH = showControls ? 30.0 : 20.0;
    scale = min((cardW - padW) / (spanLonM * 1.15), (h - padH) / (spanLatM * 1.15));
    previewScale = scale;
  } else {
    // --- MODE 1 & 2: ZOOMED-IN PROCEDURAL STREET INSPECTION (PSRAM 3x3 tiles only) ---
    if (previewPanLat == 0.0 && previewPanLon == 0.0) {
      previewPanLat = preview[0].lat;
      previewPanLon = preview[0].lon;
    }
    centerLat = previewPanLat;
    centerLon = previewPanLon;
    // 4 Basemap Zoom Presets:
    // Level 1: Wide District (~1.4 km across card)
    // Level 2: District View (~800 m across card)
    // Level 3: Neighborhood View (~450 m across card)
    // Level 4: Street Detail Max Zoom (~250 m across card)
    if (previewZoomLevel == 1)      scale = 0.15;
    else if (previewZoomLevel == 2) scale = 0.27;
    else if (previewZoomLevel == 3) scale = 0.48;
    else                            scale = 0.85; // Max zoom
    previewScale = scale;

    // Align PSRAM sliding window around current pan position
    g_mapCache.updatePosition(centerLat, centerLon);
  }

  double co = cos(radians(centerLat));
  int cardCenterX = cardX + cardW / 2;
  int cardCenterY = y + h / 2;

  auto projectCoordF = [&](double pLat, double pLon, float &outX, float &outY) {
    double dxM = (pLon - centerLon) * co * 111320.0;
    double dyM = (pLat - centerLat) * 111320.0;
    outX = (float)cardCenterX + (float)(dxM * scale);
    outY = (float)cardCenterY - (float)(dyM * scale);
  };

  uint16_t* fb = display.getBuffer();

  // --- DRAW BASEMAP ONLY WHEN ZOOMED IN (Ultra-Fast Slippy Integer Projection) ---
  if (showControls && previewZoomLevel > 0) {
    int centerTX, centerTY;
    float cfx, cfy;
    MapTileCache::latLonToTile(centerLat, centerLon, centerTX, centerTY, cfx, cfy);
    int centerU = (int)lround(cfx * 4096.0f);
    int centerV = (int)lround(cfy * 4096.0f);

    double latRad = centerLat * (PI / 180.0);
    float metersPerUnit = (float)((40075016.686 * cos(latRad) / 16384.0) / 4096.0);
    float pxPerUnit = metersPerUnit * (float)scale;

    // View boundaries in tile units (card is 228x180 px)
    int maxDxU = (int)(120.0f / pxPerUnit) + 120;
    int maxDyU = (int)(100.0f / pxPerUnit) + 120;

    static float s_polyX[256];
    static float s_polyY[256];

    // Colors matching Strava (#F2F1EE base, #D1D3D6 casings, #FFFFFF fills)
    const uint16_t parkFill    = darkTheme ? 0x1A44 : 0xC673;
    const uint16_t parkBorder  = darkTheme ? 0x1222 : 0xAE30;
    const uint16_t waterFill   = darkTheme ? 0x1A36 : 0x9E5F;
    const uint16_t waterBorder = darkTheme ? 0x1171 : 0x7CD8;
    const uint16_t roadCasing  = darkTheme ? 0x3186 : 0xC618;
    const uint16_t roadFill    = darkTheme ? 0x52AA : 0xFFFF;

    // -----------------------------------------------------------------
    // PASS 1: FILLED POLYGONS (Parks & Water Bodies)
    // -----------------------------------------------------------------
    for (int s = 0; s < MapTileCache::CACHE_SIZE; s++) {
      if (!g_mapCache.tiles[s].loaded || !g_mapCache.tiles[s].features || !g_mapCache.tiles[s].points) continue;
      int tx = g_mapCache.tiles[s].tileX;
      int ty = g_mapCache.tiles[s].tileY;
      if (abs(tx - centerTX) > 1 || abs(ty - centerTY) > 1) continue;

      int tileDeltaX = (tx - centerTX) * 4096 - centerU;
      int tileDeltaY = (ty - centerTY) * 4096 - centerV;

      MapFeatureRecord* feats = g_mapCache.tiles[s].features;
      MapPoint12* pts = g_mapCache.tiles[s].points;
      uint16_t featCount = g_mapCache.tiles[s].header.featureCount;

      for (uint16_t f = 0; f < featCount; f++) {
        uint8_t ft = feats[f].type;
        if (ft != FEAT_WATER && ft != FEAT_PARK) continue;
        uint8_t cnt = feats[f].pointCount;
        uint16_t off = feats[f].pointOffset;
        if (cnt < 2 || cnt > 255) continue;

        int p0X = tileDeltaX + pts[off].u;
        int p0Y = tileDeltaY + pts[off].v;
        int pEndX = tileDeltaX + pts[off + cnt - 1].u;
        int pEndY = tileDeltaY + pts[off + cnt - 1].v;

        if ((p0X > maxDxU && pEndX > maxDxU) || (p0X < -maxDxU && pEndX < -maxDxU) ||
            (p0Y > maxDyU && pEndY > maxDyU) || (p0Y < -maxDyU && pEndY < -maxDyU)) continue;

        bool hasJump = false;
        for (uint8_t k = 1; k < cnt; k++) {
          if (abs(pts[off + k].u - pts[off + k - 1].u) > 500 || abs(pts[off + k].v - pts[off + k - 1].v) > 500) {
            hasJump = true; break;
          }
        }
        if (hasJump) continue;

        bool isClosed = (cnt >= 3 && abs(pts[off].u - pts[off + cnt - 1].u) <= 35 &&
                                     abs(pts[off].v - pts[off + cnt - 1].v) <= 35);

        for (uint8_t k = 0; k < cnt; k++) {
          s_polyX[k] = (float)cardCenterX + (float)(tileDeltaX + pts[off + k].u) * pxPerUnit;
          s_polyY[k] = (float)cardCenterY + (float)(tileDeltaY + pts[off + k].v) * pxPerUnit;
        }

        if (ft == FEAT_PARK || isClosed) {
          uint16_t fCol = (ft == FEAT_PARK) ? parkFill : waterFill;
          uint16_t bCol = (ft == FEAT_PARK) ? parkBorder : waterBorder;
          mapFillPolygonAA(s_polyX, s_polyY, cnt, fCol, clipX1, clipY1, clipX2, clipY2, fb);
          for (uint8_t k = 1; k < cnt; k++) {
            mapRenderLineAA(s_polyX[k - 1], s_polyY[k - 1], s_polyX[k], s_polyY[k], bCol, 1, clipX1, clipY1, clipX2, clipY2, fb);
          }
        } else {
          // Open linear waterway (canal, stream)
          for (uint8_t k = 1; k < cnt; k++) {
            mapRenderLineAA(s_polyX[k - 1], s_polyY[k - 1], s_polyX[k], s_polyY[k], waterFill, 3, clipX1, clipY1, clipX2, clipY2, fb);
          }
        }
      }
    }

    // -----------------------------------------------------------------
    // PASS 2: ROADS (Casings in #D1D3D6 first, then Pure White #FFFFFF fills)
    // -----------------------------------------------------------------
    int minorCasingW = (previewZoomLevel == 4) ? 5 : (previewZoomLevel == 3) ? 4 : (previewZoomLevel == 2) ? 3 : 2;
    int minorFillW   = (previewZoomLevel == 4) ? 3 : (previewZoomLevel == 3) ? 2 : (previewZoomLevel == 2) ? 1 : 1;
    int majorCasingW = (previewZoomLevel == 4) ? 7 : (previewZoomLevel == 3) ? 5 : (previewZoomLevel == 2) ? 4 : 3;
    int majorFillW   = (previewZoomLevel == 4) ? 5 : (previewZoomLevel == 3) ? 3 : (previewZoomLevel == 2) ? 2 : 1;

    // 2A. All Road Casings / Outlines in Grey (#D1D3D6)
    for (int s = 0; s < MapTileCache::CACHE_SIZE; s++) {
      if (!g_mapCache.tiles[s].loaded || !g_mapCache.tiles[s].features || !g_mapCache.tiles[s].points) continue;
      int tx = g_mapCache.tiles[s].tileX;
      int ty = g_mapCache.tiles[s].tileY;
      if (abs(tx - centerTX) > 1 || abs(ty - centerTY) > 1) continue;

      int tileDeltaX = (tx - centerTX) * 4096 - centerU;
      int tileDeltaY = (ty - centerTY) * 4096 - centerV;

      MapFeatureRecord* feats = g_mapCache.tiles[s].features;
      MapPoint12* pts = g_mapCache.tiles[s].points;
      uint16_t featCount = g_mapCache.tiles[s].header.featureCount;

      for (uint16_t f = 0; f < featCount; f++) {
        uint8_t ft = feats[f].type;
        if (ft != FEAT_MOTORWAY && ft != FEAT_PRIMARY && ft != FEAT_SECONDARY &&
            ft != FEAT_RESIDENTIAL && ft != FEAT_CYCLEWAY) continue;
        uint8_t cnt = feats[f].pointCount;
        uint16_t off = feats[f].pointOffset;
        if (cnt < 2) continue;

        int p0X = tileDeltaX + pts[off].u;
        int p0Y = tileDeltaY + pts[off].v;
        int pEndX = tileDeltaX + pts[off + cnt - 1].u;
        int pEndY = tileDeltaY + pts[off + cnt - 1].v;
        if ((p0X > maxDxU && pEndX > maxDxU) || (p0X < -maxDxU && pEndX < -maxDxU) ||
            (p0Y > maxDyU && pEndY > maxDyU) || (p0Y < -maxDyU && pEndY < -maxDyU)) continue;

        bool isMajor = (ft == FEAT_MOTORWAY || ft == FEAT_PRIMARY || ft == FEAT_SECONDARY);
        int w = isMajor ? majorCasingW : minorCasingW;

        float sx0 = (float)cardCenterX + (float)p0X * pxPerUnit;
        float sy0 = (float)cardCenterY + (float)p0Y * pxPerUnit;
        for (uint8_t k = 1; k < cnt; k++) {
          if (abs(pts[off + k].u - pts[off + k - 1].u) > 500 || abs(pts[off + k].v - pts[off + k - 1].v) > 500) {
            sx0 = (float)cardCenterX + (float)(tileDeltaX + pts[off + k].u) * pxPerUnit;
            sy0 = (float)cardCenterY + (float)(tileDeltaY + pts[off + k].v) * pxPerUnit;
            continue;
          }
          int pkX = tileDeltaX + pts[off + k].u;
          int pkY = tileDeltaY + pts[off + k].v;
          float sx1 = (float)cardCenterX + (float)pkX * pxPerUnit;
          float sy1 = (float)cardCenterY + (float)pkY * pxPerUnit;
          mapRenderLineAA(sx0, sy0, sx1, sy1, roadCasing, w, clipX1, clipY1, clipX2, clipY2, fb);
          sx0 = sx1;
          sy0 = sy1;
        }
      }
    }

    // 2B. All Road Inner Fills (Pure White #FFFFFF Corridors - Connects all junctions seamlessly!)
    for (int s = 0; s < MapTileCache::CACHE_SIZE; s++) {
      if (!g_mapCache.tiles[s].loaded || !g_mapCache.tiles[s].features || !g_mapCache.tiles[s].points) continue;
      int tx = g_mapCache.tiles[s].tileX;
      int ty = g_mapCache.tiles[s].tileY;
      if (abs(tx - centerTX) > 1 || abs(ty - centerTY) > 1) continue;

      int tileDeltaX = (tx - centerTX) * 4096 - centerU;
      int tileDeltaY = (ty - centerTY) * 4096 - centerV;

      MapFeatureRecord* feats = g_mapCache.tiles[s].features;
      MapPoint12* pts = g_mapCache.tiles[s].points;
      uint16_t featCount = g_mapCache.tiles[s].header.featureCount;

      for (uint16_t f = 0; f < featCount; f++) {
        uint8_t ft = feats[f].type;
        if (ft != FEAT_MOTORWAY && ft != FEAT_PRIMARY && ft != FEAT_SECONDARY &&
            ft != FEAT_RESIDENTIAL && ft != FEAT_CYCLEWAY) continue;
        uint8_t cnt = feats[f].pointCount;
        uint16_t off = feats[f].pointOffset;
        if (cnt < 2) continue;

        int p0X = tileDeltaX + pts[off].u;
        int p0Y = tileDeltaY + pts[off].v;
        int pEndX = tileDeltaX + pts[off + cnt - 1].u;
        int pEndY = tileDeltaY + pts[off + cnt - 1].v;
        if ((p0X > maxDxU && pEndX > maxDxU) || (p0X < -maxDxU && pEndX < -maxDxU) ||
            (p0Y > maxDyU && pEndY > maxDyU) || (p0Y < -maxDyU && pEndY < -maxDyU)) continue;

        bool isMajor = (ft == FEAT_MOTORWAY || ft == FEAT_PRIMARY || ft == FEAT_SECONDARY);
        int w = isMajor ? majorFillW : minorFillW;

        float sx0 = (float)cardCenterX + (float)p0X * pxPerUnit;
        float sy0 = (float)cardCenterY + (float)p0Y * pxPerUnit;
        for (uint8_t k = 1; k < cnt; k++) {
          if (abs(pts[off + k].u - pts[off + k - 1].u) > 500 || abs(pts[off + k].v - pts[off + k - 1].v) > 500) {
            sx0 = (float)cardCenterX + (float)(tileDeltaX + pts[off + k].u) * pxPerUnit;
            sy0 = (float)cardCenterY + (float)(tileDeltaY + pts[off + k].v) * pxPerUnit;
            continue;
          }
          int pkX = tileDeltaX + pts[off + k].u;
          int pkY = tileDeltaY + pts[off + k].v;
          float sx1 = (float)cardCenterX + (float)pkX * pxPerUnit;
          float sy1 = (float)cardCenterY + (float)pkY * pxPerUnit;
          mapRenderLineAA(sx0, sy0, sx1, sy1, roadFill, w, clipX1, clipY1, clipX2, clipY2, fb);
          sx0 = sx1;
          sy0 = sy1;
        }
      }
    }
  }

  // --- DRAW GPX ROUTE VECTOR (Vibrant Orange, 3px or 4px) ---
  const uint16_t routeOrange = 0xFA40; // #FF7A00
  int routeW = (previewZoomLevel >= 2) ? 4 : 3;
  for (int i = 1; i < previewLen; i++) {
    float sx0, sy0, sx1, sy1;
    projectCoordF(preview[i - 1].lat, preview[i - 1].lon, sx0, sy0);
    projectCoordF(preview[i].lat, preview[i].lon, sx1, sy1);
    mapRenderLineAA(sx0, sy0, sx1, sy1, routeOrange, routeW, clipX1, clipY1, clipX2, clipY2, fb);
  }

  // Start (Green SVG Marker) & End (Checkered Finish Marker) Badges
  float sxF, syF, exF, eyF;
  projectCoordF(preview[0].lat, preview[0].lon, sxF, syF);
  projectCoordF(preview[previewLen - 1].lat, preview[previewLen - 1].lon, exF, eyF);
  int sx = (int)lroundf(sxF), sy = (int)lroundf(syF);
  int ex = (int)lroundf(exF), ey = (int)lroundf(eyF);
  if (sy >= clipY1 - 10 && sy <= clipY2 + 10 && sx >= clipX1 - 10 && sx <= clipX2 + 10) {
    drawStartNodeIcon(display, sx - 10, sy - 10);
  }
  if (ey >= clipY1 - 10 && ey <= clipY2 + 10 && ex >= clipX1 - 10 && ex <= clipX2 + 10) {
    drawFinishNodeIcon(display, ex - 10, ey - 10);
  }

  // Erase vector bleed on rounded corners and re-stroke clean AA border
  if (showControls) {
    for (int dy = 0; dy < cardR; dy++) {
      for (int dx = 0; dx < cardR; dx++) {
        if ((cardR - 1 - dx) * (cardR - 1 - dx) + (cardR - 1 - dy) * (cardR - 1 - dy) > cardR * cardR) {
          display.drawPixel(cardX + dx, y + dy, uiBg());
          display.drawPixel(cardX + cardW - 1 - dx, y + dy, uiBg());
          display.drawPixel(cardX + dx, y + h - 1 - dy, uiBg());
          display.drawPixel(cardX + cardW - 1 - dx, y + h - 1 - dy, uiBg());
        }
      }
    }
    display.drawRoundRect(cardX, y, cardW, h, cardR, mapBorder);
  } else if (!darkTheme) {
    display.drawRoundRect(cardX, y, cardW, h, cardR, 0xD69A);
  }

  if (!showControls) {
    label(14, y + 6, "ROUTE MAP", 1, 0x4208);
    label(14, y + 18, String(previewKm, 2) + " km", 1, uiMuted());
    label(14, y + h - 14, "Tap to open route details", 1, uiMuted());

    // Single Route Map Icon Button at top-right
    int btnW = 28, btnH = 26;
    int btnX = cardX + cardW - btnW - 6;
    int btnY = y + 6;
    display.fillRoundRect(btnX, btnY, btnW, btnH, 4, 0xFFFF);
    display.drawRoundRect(btnX, btnY, btnW, btnH, 4, 0xCE79);
    drawCustomIcon(display, btnX + 6, btnY + 5, 0x0000, CustomIcon::routeMapIcon);
    return;
  }

  // --- FLOATING CIRCULAR MAP CONTROLS (+ / - / Start / End) ---
  const int ctrlCx = cardX + cardW - 20; // 212
  const int ctrlR  = 14;
  uint16_t ctrlBg = uiCard();
  uint16_t ctrlBorder = darkTheme ? 0x39E7 : 0xC618;

  // 1. Plus (+)
  int cPlusY = y + 24;
  display.fillCircle(ctrlCx, cPlusY, ctrlR, ctrlBg);
  display.drawCircle(ctrlCx, cPlusY, ctrlR, ctrlBorder);
  uint16_t plusCol = (previewZoomLevel < 4) ? uiFg() : uiMuted();
  display.drawFastHLine(ctrlCx - 5, cPlusY, 11, plusCol);
  display.drawFastHLine(ctrlCx - 5, cPlusY + 1, 11, plusCol);
  display.drawFastVLine(ctrlCx, cPlusY - 5, 11, plusCol);
  display.drawFastVLine(ctrlCx - 1, cPlusY - 5, 11, plusCol);

  // 2. Minus (-)
  int cMinusY = y + 58;
  display.fillCircle(ctrlCx, cMinusY, ctrlR, ctrlBg);
  display.drawCircle(ctrlCx, cMinusY, ctrlR, ctrlBorder);
  uint16_t minusCol = (previewZoomLevel > 0) ? uiFg() : uiMuted();
  display.drawFastHLine(ctrlCx - 5, cMinusY, 11, minusCol);
  display.drawFastHLine(ctrlCx - 5, cMinusY + 1, 11, minusCol);

  // 3. Snap to Start
  int cStartY = y + 92;
  display.fillCircle(ctrlCx, cStartY, ctrlR, ctrlBg);
  display.drawCircle(ctrlCx, cStartY, ctrlR, ctrlBorder);
  drawStartNodeIcon(display, ctrlCx - 10, cStartY - 10);

  // 4. Snap to End
  int cEndY = y + 126;
  display.fillCircle(ctrlCx, cEndY, ctrlR, ctrlBg);
  display.drawCircle(ctrlCx, cEndY, ctrlR, ctrlBorder);
  drawFinishNodeIcon(display, ctrlCx - 10, cEndY - 10);
}

static void archiveGraph(String path,int y,int col,const char* title,const char* subtitle=nullptr){
  if(y+76<=28 || y>=290) return;
  card(6,y,228,76,uiCard());
  label(14,y+6,title,1,uiFg());
  if(subtitle) label(120,y+6,subtitle,1,uiMuted());
  float *vals=(col==1?archiveHrValues:archiveSpeedValues);
  float top=(col==1?archiveHrTop:archiveSpeedTop);

  if(!archiveCsvLoaded || top<=0){
    centeredLabel(6,y+34,228,col==1?"No heart rate data":"No speed data",1,uiMuted());
    return;
  }

  uint16_t colr=(col==1?(darkTheme?0xFA6A:0xD000):(darkTheme?0x07FF:0x0419));
  int prev=-1;
  for(int i=0;i<100;i++){
    if(!isfinite(vals[i])){prev=-1;continue;}
    int yy=y+66-int(38*vals[i]/max(1.0f,top));
    if(prev>=29 && prev<290 && yy>=29 && yy<290){
      display.drawLine(14+(i-1)*2,prev,14+i*2,yy,colr);
    }
    prev=yy;
  }
}


static void drawActivitySquareMap(int x, int y, int w, int h) {
  if (y + h <= 68 || y >= 290) return;
  display.fillRoundRect(x, y, w, h, 10, uiCard());
  if (!darkTheme) display.drawRoundRect(x, y, w, h, 10, 0xD69A);

  if (!preview || previewLen < 2) {
    drawCustomIcon(display, x + 8, y + 8, uiFg(), CustomIcon::routeMapIcon, 20, 20);
    centeredLabel(x, y + h / 2 - 4, w, "No GPX", 1, uiMuted());
    return;
  }

  double minA = preview[0].lat, maxA = minA, minB = preview[0].lon, maxB = minB;
  for (int i = 1; i < previewLen; i++) {
    minA = min(minA, preview[i].lat);
    maxA = max(maxA, preview[i].lat);
    minB = min(minB, preview[i].lon);
    maxB = max(maxB, preview[i].lon);
  }
  double centerLat = (minA + maxA) / 2.0;
  double centerLon = (minB + maxB) / 2.0;
  double co = cos(radians(centerLat));
  double spanLonM = max(0.000001, (maxB - minB) * co * 111320.0);
  double spanLatM = max(0.000001, (maxA - minA) * 111320.0);
  double pad = 24.0;
  double scale = min((w - pad) / spanLonM, (h - pad) / spanLatM);
  int cardCenterX = x + w / 2;
  int cardCenterY = y + h / 2;

  const int clipX1 = x + 3;
  const int clipY1 = max(68, y + 3);
  const int clipX2 = x + w - 4;
  const int clipY2 = min(289, y + h - 4);

  uint16_t* fb = display.getBuffer();
  const uint16_t routeOrange = 0xFA40; // Vibrant Strava Orange
  for (int i = 1; i < previewLen; i++) {
    float sx0 = (float)cardCenterX + (float)((preview[i - 1].lon - centerLon) * co * 111320.0 * scale);
    float sy0 = (float)cardCenterY - (float)((preview[i - 1].lat - centerLat) * 111320.0 * scale);
    float sx1 = (float)cardCenterX + (float)((preview[i].lon - centerLon) * co * 111320.0 * scale);
    float sy1 = (float)cardCenterY - (float)((preview[i].lat - centerLat) * 111320.0 * scale);
    mapRenderLineAA(sx0, sy0, sx1, sy1, routeOrange, 3, clipX1, clipY1, clipX2, clipY2, fb);
  }

  // Floating map icon at top-left: square 20x20 with uiFg()
  drawCustomIcon(display, x + 8, y + 8, uiFg(), CustomIcon::routeMapIcon, 20, 20);
  if (!darkTheme) display.drawRoundRect(x, y, w, h, 10, 0xD69A);
}

static void drawActivityGraph(int x, int y, int w, int h, int col) {
  if (y + h <= 68 || y >= 290) return;
  display.fillRoundRect(x, y, w, h, 10, uiCard());
  if (!darkTheme) display.drawRoundRect(x, y, w, h, 10, 0xD69A);

  float *vals = (col == 1 ? archiveHrValues : (col == 2 ? archiveSpeedValues : (col == 4 ? archiveCadenceValues : archivePowerValues)));
  float top = (col == 1 ? archiveHrTop : (col == 2 ? archiveSpeedTop : (col == 4 ? archiveCadenceTop : archivePowerTop)));

  // Header: Icon on left (square 24x24), max metric on right (size 2), center aligned vertically with each other
  if (col == 1) {
    drawCustomIcon(display, x + 10, y + 8, 0xF800, CustomIcon::heartRateIcon, 24, 24);
    String metricStr = (top > 0) ? (String((int)top) + " BPM") : "-- BPM";
    int tw = textWidth(metricStr, 2);
    label(x + w - 10 - tw, y + 11, metricStr, 2, uiFg());
  } else if (col == 2) {
    const uint16_t speedCol = darkTheme ? 0x475F : 0x03D4; // High-contrast deep cyan in light theme, neon cyan in dark theme
    drawCustomIcon(display, x + 10, y + 8, speedCol, CustomIcon::speedometerIcon, 24, 24);
    String metricStr = (top > 0) ? (String(top, 1) + " KMPH") : "-- KMPH";
    int tw = textWidth(metricStr, 2);
    label(x + w - 10 - tw, y + 11, metricStr, 2, uiFg());
  } else if (col == 4) {
    const uint16_t cadCol = darkTheme ? 0xFB40 : 0xD400; // Vibrant orange/amber matching sensors RPM card
    drawCustomIcon(display, x + 10, y + 8, cadCol, CustomIcon::cadenceCrankIcon, 24, 24);
    String metricStr = (top > 0) ? (String((int)lroundf(top)) + " RPM") : "-- RPM";
    int tw = textWidth(metricStr, 2);
    label(x + w - 10 - tw, y + 11, metricStr, 2, uiFg());
  } else {
    const uint16_t powerCol = 0xFE20; // Vibrant Gold / Amber (#F5A623)
    drawCustomIcon(display, x + 10, y + 8, powerCol, CustomIcon::powerIcon, 24, 24);
    String metricStr = (top > 0) ? (String((int)top) + " W") : "-- W";
    int tw = textWidth(metricStr, 2);
    label(x + w - 10 - tw, y + 11, metricStr, 2, uiFg());
  }

  if (!archiveCsvLoaded || top <= 0) {
    const char* emptyMsg = (col == 1) ? "No heart rate data" : ((col == 2) ? "No speed data" : ((col == 4) ? "No cadence data" : "No power data"));
    centeredLabel(x, y + h / 2 + 6, w, emptyMsg, 1, uiMuted());
    return;
  }

  const uint16_t fillColor   = (col == 1 ? (darkTheme ? 0x58E4 : 0xFCCF) : (col == 2 ? (darkTheme ? 0x1229 : 0xCFBF) : (col == 4 ? (darkTheme ? 0x5180 : 0xFDE7) : (darkTheme ? 0x52E0 : 0xFEC0))));
  const uint16_t lineColor   = (col == 1 ? (darkTheme ? 0x8926 : 0xE8A6) : (col == 2 ? (darkTheme ? 0x1B2E : 0x2475) : (col == 4 ? (darkTheme ? 0xFB40 : 0xD400) : (darkTheme ? 0xFE20 : 0xD500))));
  const uint16_t peakDotCol  = (col == 1 ? 0xF800 : (col == 2 ? (darkTheme ? 0x475F : 0x03D4) : (col == 4 ? (darkTheme ? 0xFB40 : 0xD400) : (darkTheme ? 0xFE20 : 0xD500))));

  const int Y_base = y + h - 5;
  const int Y_top = y + 32;
  const int H_graph = Y_base - Y_top;
  const int clipY1 = max(68, y + 3);
  const int clipY2 = min(289, Y_base);

  int peakI = -1;
  float peakVal = -1.0f;
  static int16_t polyX[100];
  static int16_t polyY[100];

  for (int i = 0; i < 100; i++) {
    polyX[i] = x + 10 + (int)(i * 2.04f);
    float v = vals[i];
    if (isfinite(v) && v > 0) {
      if (v > peakVal) { peakVal = v; peakI = i; }
      polyY[i] = Y_base - constrain((int)(v * H_graph / max(1.0f, top)), 1, H_graph);
    } else {
      polyY[i] = -1;
    }
  }

  for (int i = 0; i < 99; i++) {
    if (polyY[i] < 0 || polyY[i + 1] < 0) continue;
    int x0 = polyX[i];
    int x1 = polyX[i + 1];
    int y0 = polyY[i];
    int y1 = polyY[i + 1];
    for (int xi = x0; xi < x1; xi++) {
      if (xi >= x + 4 && xi <= x + w - 4) {
        int yi = y0 + (y1 - y0) * (xi - x0) / max(1, x1 - x0);
        int vy0 = constrain(yi, clipY1, clipY2);
        int vy1 = constrain(Y_base, clipY1, clipY2);
        if (vy1 > vy0) {
          display.drawFastVLine(xi, vy0, vy1 - vy0, fillColor);
        }
      }
    }
    if (x0 >= x + 4 && x1 <= x + w - 4 && y0 >= clipY1 && y0 <= clipY2 && y1 >= clipY1 && y1 <= clipY2) {
      display.drawLine(x0, y0, x1, y1, lineColor);
    }
  }

  // Peak Crest Dot with tile color coding
  if (peakI >= 0 && peakVal > 0) {
    int px = polyX[peakI];
    int py = polyY[peakI];
    if (px >= x + 6 && px <= x + w - 6 && py >= clipY1 + 3 && py <= clipY2 - 3) {
      display.fillCircle(px, py, 3, peakDotCol);
    }
  }

  if (!darkTheme) display.drawRoundRect(x, y, w, h, 10, 0xD69A);
}

static void drawStravaSyncButton(int x, int y, int w, int h) {
  if (y + h <= 68 || y >= 290) return;
  const uint16_t stravaOrange = 0xFA80; // Vibrant Strava #FC5200
  display.fillRoundRect(x, y, w, h, h / 2, stravaOrange);
  // Center-aligned Strava Logo + "Sync to Strava" content
  const char* labelText = "Sync to Strava";
  int iconW = 18;
  int iconH = 26;
  int gap = 8;
  int tw = textWidth(labelText, 2);
  int totalW = iconW + gap + tw;
  int startX = x + (w - totalW) / 2;
  int iconY = y + (h - iconH) / 2;
  int textY = y + (h - 14) / 2;
  // White Strava Logo
  drawCustomIcon(display, startX, iconY, 0xFFFF, CustomIcon::stravaIcon, iconW, iconH);
  // White text "Sync to Strava"
  label(startX + iconW + gap, textY, labelText, 2, 0xFFFF);
}
