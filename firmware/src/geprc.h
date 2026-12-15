#pragma once
// GEPRC M1025Q: UBX NAV-PVT plus NMEA fallback; QST QMC5883L registers.
// References: GEPRC M1025 product page; u-blox M10 SPG 5.21 interface;
// QST QMC5883L Rev B sections 7 and 9.
class GeprcGps {
  uint8_t state=0, cls=0,id=0,a=0,b=0,ca=0,p[92]{};
  uint16_t len=0,pos=0;
  uint32_t byteMs=0;
  char nmeaBuf[96]{};
  uint8_t nmeaIdx=0;
  uint8_t satsGps=0, satsGalileo=0, satsBeidou=0, satsQzss=0, satsGlonass=0;

  void parseGsv(uint8_t c) {
    if (c == '$') { nmeaIdx = 0; return; }
    if (c == '\r' || c == '\n') {
      if (nmeaIdx > 10) {
        nmeaBuf[nmeaIdx] = '\0';
        if (nmeaBuf[2] == 'G' && nmeaBuf[3] == 'S' && nmeaBuf[4] == 'V' && nmeaBuf[5] == ',') {
          // Ignore Signal ID '0' (untracked/almanac-only entries) which otherwise overwrite tracked counts
          char* star = strchr(nmeaBuf, '*');
          if (star && star > nmeaBuf + 2 && *(star - 2) == ',' && *(star - 1) == '0') {
            nmeaIdx = 0;
            return;
          }
          char* p = nmeaBuf + 6;
          char* comma1 = strchr(p, ',');
          if (comma1) {
            char* comma2 = strchr(comma1 + 1, ',');
            if (comma2 && *(comma1 + 1) == '1' && *(comma1 + 2) == ',') {
              int count = atoi(comma2 + 1);
              if (count >= 0 && count < 64) {
                char t0 = nmeaBuf[0], t1 = nmeaBuf[1];
                if (t0 == 'G' && t1 == 'P') satsGps = count;
                else if (t0 == 'G' && t1 == 'A') satsGalileo = count;
                else if (t0 == 'G' && t1 == 'B') satsBeidou = count;
                else if (t0 == 'G' && t1 == 'Q') satsQzss = count;
                else if (t0 == 'G' && t1 == 'L') satsGlonass = count;
                satellitesInView = satsGps + satsGalileo + satsBeidou + satsQzss + satsGlonass;
                lastGsvMs = millis();
              }
            }
          }
        }
      }
      nmeaIdx = 0;
      return;
    }
    if (nmeaIdx < sizeof(nmeaBuf) - 1) nmeaBuf[nmeaIdx++] = (char)c;
  }
  int32_t i32(int n){uint32_t v=uint32_t(p[n])|uint32_t(p[n+1])<<8|uint32_t(p[n+2])<<16|uint32_t(p[n+3])<<24;return (int32_t)v;}
  uint32_t u32(int n){return uint32_t(p[n])|uint32_t(p[n+1])<<8|uint32_t(p[n+2])<<16|uint32_t(p[n+3])<<24;}
  void sentence(TinyGPSPlus &gps,const char* s){uint8_t ck=0;gps.encode('$');for(const char*c=s;*c;c++){ck^=*c;gps.encode(*c);}char tail[8];snprintf(tail,sizeof(tail),"*%02X\r\n",ck);for(char*c=tail;*c;c++)gps.encode(*c);}
  void publish(TinyGPSPlus &gps){
    if(len!=92 || cls!=1 || id!=7)return;
    fixType = p[20];
    hAccM = u32(40) * 0.001f;
    vAccM = u32(44) * 0.001f;
    sAccKmh = u32(68) * 0.0036f;
    pdop = (p[76] + 256 * p[77]) * 0.01f;
    lastPvt = millis();
    // Require valid gnssFixOK + 2D/3D fix + >=4 SVs + <=60m horizontal accuracy so indoor reflections never hijack TinyGPSPlus
    if(!(p[21]&1) || p[20]<2 || p[20]>4 || p[23]<4 || hAccM > 60.0f)return;
    double lat=i32(28)*1e-7,lon=i32(24)*1e-7;
    if(lat==0.0 && lon==0.0)return;
    latDeg = lat;
    lonDeg = lon;
    lastValidPvtMs = lastPvt;
    double al=fabs(lat),ao=fabs(lon);
    double la=int(al)*100+(al-int(al))*60,lo=int(ao)*100+(ao-int(ao))*60;
    char s[180],tm[16]="",dt[16]="";
    if((p[11]&3)==3){snprintf(tm,sizeof(tm),"%02u%02u%02u",p[8],p[9],p[10]);snprintf(dt,sizeof(dt),"%02u%02u%02u",p[7],p[6],(p[4]+256*p[5])%100);}
    snprintf(s,sizeof(s),"GPRMC,%s,A,%010.5f,%c,%011.5f,%c,%.3f,%.3f,%s,,,A",tm,la,lat<0?'S':'N',lo,lon<0?'W':'E',fmax(0.0,i32(60)/514.444),i32(64)*1e-5,dt);sentence(gps,s);
    // NAV-PVT provides pDOP, not hDOP: use a separate pDOP gate below.
    snprintf(s,sizeof(s),"GPGGA,%s,%010.5f,%c,%011.5f,%c,1,%02u,,%.3f,M,0,M,,",tm,la,lat<0?'S':'N',lo,lon<0?'W':'E',p[23],i32(36)*0.001);sentence(gps,s);
  }
public:
  double latDeg=0.0, lonDeg=0.0;
  float pdop=99,hAccM=999.0f,vAccM=999.0f,sAccKmh=999.0f;uint8_t fixType=0;uint32_t lastPvt=0,lastValidPvtMs=0,lastMessage=0,lastStatus=0,lastGsvMs=0,lastNavPvtMs=0;uint8_t satellitesUsed=0,satellitesInView=0;
  uint32_t mgaAckOkCount=0, mgaAckFailCount=0, lastMgaAckMs=0;
  uint8_t lastMgaAckInfoCode=0;
  bool assistInjectActive=false;
  void sendUbx(HardwareSerial &port, uint8_t cls, uint8_t id, const uint8_t* payload, uint16_t len){
    uint8_t ckA = cls, ckB = cls;
    ckA += id; ckB += ckA;
    uint8_t lenL = (uint8_t)(len & 0xFF), lenH = (uint8_t)(len >> 8);
    ckA += lenL; ckB += ckA;
    ckA += lenH; ckB += ckA;
    for(uint16_t i=0; i<len; i++){ ckA += payload[i]; ckB += ckA; }
    uint8_t hdr[6] = {0xB5, 0x62, cls, id, lenL, lenH};
    port.write(hdr, 6);
    if(len > 0 && payload) port.write(payload, len);
    uint8_t ck[2] = {ckA, ckB};
    port.write(ck, 2);
  }
  uint8_t cfgDynModel = 255;
  uint16_t cfgMeasRateMs = 0;
  void configure(HardwareSerial &port, uint8_t dynModel = 0, uint16_t measRateMs = 500){
    // Enable periodic UBX-NAV-PVT output on UART1
    const uint8_t cfgNavPvt[3] = {0x01, 0x07, 0x01};
    sendUbx(port, 0x06, 0x01, cfgNavPvt, sizeof(cfgNavPvt));

    // Set Navigation Engine Dynamic Platform Model (0=Portable for Run/Ride, 3=Pedestrian for Walk) & FixMode Auto 2D/3D (3)
    uint8_t cfgNav5[36] = {0};
    cfgNav5[0] = 0x05; // mask: dyn + fixMode
    cfgNav5[2] = dynModel;
    cfgNav5[3] = 0x03; // Auto 2D/3D
    cfgNav5[12] = 0x05; cfgNav5[14] = 0xFA; cfgNav5[16] = 0xFA;
    cfgNav5[18] = 0x64; cfgNav5[20] = 0x64;
    sendUbx(port, 0x06, 0x24, cfgNav5, sizeof(cfgNav5));

    // Set measurement rate (200ms=5Hz active/cold-start, 500ms=2Hz idle, 1000ms=1Hz paused)
    uint8_t cfgRate[6] = {
      (uint8_t)(measRateMs & 0xFF), (uint8_t)(measRateMs >> 8),
      0x01, 0x00, // navRate = 1
      0x01, 0x00  // timeRef = GPS
    };
    sendUbx(port, 0x06, 0x08, cfgRate, sizeof(cfgRate));
    cfgDynModel = dynModel;
    cfgMeasRateMs = measRateMs;
  }
  void feed(uint8_t c,TinyGPSPlus &gps){
    if(state && millis()-byteMs>200)state=0;byteMs=millis();
    if(state==0){
      if(c==0xB5)state=1;
      else {
        parseGsv(c);
        gps.encode(c);
      }
      return;
    }
    if(state==1){
      if(c==0x62){state=2;a=b=0;}
      else if(c==0xB5){state=1;}
      else {state=0;parseGsv(c);gps.encode(c);}
      return;
    }
    if(state==2){cls=c;state=3;}else if(state==3){id=c;state=4;}
    else if(state==4){len=c;state=5;}else if(state==5){len|=uint16_t(c)<<8;pos=0;if(len>2048){state=0;return;}state=len?6:7;}
    else if(state==6){if(pos<sizeof(p))p[pos]=c;if(++pos==len)state=7;}
    else if(state==7){ca=c;state=8;return;}
    else if(state==8){if(ca==a && c==b){lastMessage=millis();if(cls==1 && id==7 && len==92){lastNavPvtMs=millis();satellitesUsed=((p[21]&1) && p[20]>=2 && p[20]<=4) ? p[23] : 0;lastStatus=millis();}else if(cls==0x13 && id==0x60 && len>=8){lastMgaAckMs=millis();if(p[0]==1){mgaAckOkCount++;}else{mgaAckFailCount++;lastMgaAckInfoCode=p[2];}}publish(gps);}state=0;return;}
    a+=c;b+=a;
  }
  void poll(HardwareSerial &port, uint8_t dynModel = 0, uint16_t measRateMs = 500){
    static uint32_t ms=0,cfgMs=0;
    uint32_t now=millis();
    if (assistInjectActive) return;
    // Re-apply UBX stream/nav config quickly when rate/model changes, or on stream timeout scaled to measRateMs
    bool configChanged = (cfgDynModel != dynModel || cfgMeasRateMs != measRateMs);
    uint32_t staleStreamMs = max<uint32_t>(3500UL, (uint32_t)measRateMs * 2UL + 1500UL);
    bool timedOut = (lastNavPvtMs == 0 || (now - lastNavPvtMs > staleStreamMs));
    if ((configChanged && (cfgMs == 0 || now - cfgMs >= 250)) || (timedOut && (now - cfgMs >= staleStreamMs))) {
      cfgMs=now;
      configure(port, dynModel, measRateMs);
    }
    uint32_t pollGateMs = max<uint32_t>(1500UL, (uint32_t)measRateMs + 500UL);
    if(now-ms<pollGateMs || now-lastPvt<pollGateMs)return;
    ms=now;
    const uint8_t request[]={0xB5,0x62,1,7,0,0,8,0x19};
    port.write(request,sizeof(request));
  }
  // Enable UBX-MGA-ACK output via CFG-NAVSPG-ACKAIDING (key 0x10110025 = 1, RAM layer)
  void enableMgaAck(HardwareSerial &port) {
    const uint8_t valset[9] = {
      0x00,                   // version
      0x01,                   // layers: RAM only
      0x00, 0x00,             // reserved
      0x25, 0x00, 0x11, 0x10, // key 0x10110025 (CFG-NAVSPG-ACKAIDING)
      0x01                    // value = true
    };
    sendUbx(port, 0x06, 0x8A, valset, sizeof(valset));
  }
  // Inject UBX-MGA-INI-TIME_UTC (0x13 0x40, type 0x10)
  void sendMgaIniTimeUtc(HardwareSerial &port, time_t utcEpoch, uint16_t tAccSec = 10) {
    if (utcEpoch < 1704067200) return;
    struct tm u = {};
    gmtime_r(&utcEpoch, &u);
    uint16_t yr = (uint16_t)(u.tm_year + 1900);
    uint8_t pay[24] = {0};
    pay[0] = 0x10; // TIME_UTC
    pay[1] = 0x00; // version
    pay[2] = 0x00; // ref = none
    pay[3] = 0x12; // leapSecs = 18
    pay[4] = (uint8_t)(yr & 0xFF);
    pay[5] = (uint8_t)(yr >> 8);
    pay[6] = (uint8_t)(u.tm_mon + 1);
    pay[7] = (uint8_t)u.tm_mday;
    pay[8] = (uint8_t)u.tm_hour;
    pay[9] = (uint8_t)u.tm_min;
    pay[10] = (uint8_t)u.tm_sec;
    pay[11] = 0x00; // bitfield0
    pay[16] = (uint8_t)(tAccSec & 0xFF);
    pay[17] = (uint8_t)(tAccSec >> 8);
    sendUbx(port, 0x13, 0x40, pay, sizeof(pay));
  }
  // Inject UBX-MGA-INI-POS_LLH (0x13 0x40, type 0x01)
  void sendMgaIniPosLlh(HardwareSerial &port, double latDeg, double lonDeg, float altM, uint32_t posAccCm = 1000000UL) {
    if (!isfinite(latDeg) || !isfinite(lonDeg) || (latDeg == 0.0 && lonDeg == 0.0)) return;
    int32_t latE7 = (int32_t)llround(latDeg * 1e7);
    int32_t lonE7 = (int32_t)llround(lonDeg * 1e7);
    int32_t altCm = isfinite(altM) ? (int32_t)lroundf(altM * 100.0f) : 0;
    uint8_t pay[20] = {0};
    pay[0] = 0x01; // POS_LLH
    pay[1] = 0x00; // version
    auto putI32 = [&](int off, int32_t v) {
      uint32_t u = (uint32_t)v;
      pay[off]     = (uint8_t)(u & 0xFF);
      pay[off + 1] = (uint8_t)((u >> 8) & 0xFF);
      pay[off + 2] = (uint8_t)((u >> 16) & 0xFF);
      pay[off + 3] = (uint8_t)((u >> 24) & 0xFF);
    };
    putI32(4, latE7);
    putI32(8, lonE7);
    putI32(12, altCm);
    putI32(16, (int32_t)posAccCm);
    sendUbx(port, 0x13, 0x40, pay, sizeof(pay));
  }
  bool pollUbxFrame(HardwareSerial &port, uint8_t targetCls, uint8_t targetId, uint8_t* outFrame, uint16_t maxFrameLen, uint16_t &outLen, uint32_t timeoutMs = 800) {
    while (port.available()) port.read();
    sendUbx(port, targetCls, targetId, nullptr, 0);
    uint8_t st = 0, c = 0, id_ = 0, ca = 0, a_ = 0, b_ = 0;
    uint16_t payLen = 0, idx = 0;
    uint32_t t0 = millis();
    outLen = 0;
    while (millis() - t0 < timeoutMs) {
      if (!port.available()) { delay(1); continue; }
      uint8_t ch = (uint8_t)port.read();
      if (st == 0) { if (ch == 0xB5) st = 1; }
      else if (st == 1) { if (ch == 0x62) { st = 2; a_ = 0; b_ = 0; } else if (ch != 0xB5) st = 0; }
      else if (st == 2) { c = ch; a_ += ch; b_ += a_; st = 3; }
      else if (st == 3) { id_ = ch; a_ += ch; b_ += a_; st = 4; }
      else if (st == 4) { payLen = ch; a_ += ch; b_ += a_; st = 5; }
      else if (st == 5) {
        payLen |= (uint16_t)ch << 8;
        a_ += ch; b_ += a_;
        idx = 0;
        if (payLen + 8 > maxFrameLen) { st = 0; continue; }
        if (c == targetCls && id_ == targetId) {
          outFrame[0] = 0xB5; outFrame[1] = 0x62;
          outFrame[2] = c; outFrame[3] = id_;
          outFrame[4] = (uint8_t)(payLen & 0xFF); outFrame[5] = (uint8_t)(payLen >> 8);
        }
        st = payLen ? 6 : 7;
      } else if (st == 6) {
        a_ += ch; b_ += a_;
        if (c == targetCls && id_ == targetId) outFrame[6 + idx] = ch;
        if (++idx >= payLen) st = 7;
      } else if (st == 7) { ca = ch; st = 8; }
      else if (st == 8) {
        if (ca == a_ && ch == b_ && c == targetCls && id_ == targetId) {
          outFrame[6 + payLen] = ca;
          outFrame[7 + payLen] = ch;
          outLen = 8 + payLen;
          return true;
        }
        st = 0;
      }
    }
    return false;
  }
  void printChipInfo(HardwareSerial &port, Print &out) {
    uint8_t frame[512];
    uint16_t fLen = 0;
    if (pollUbxFrame(port, 0x0A, 0x04, frame, sizeof(frame), fLen, 900) && fLen >= 48) {
      uint16_t payLen = (uint16_t)frame[4] | ((uint16_t)frame[5] << 8);
      char buf[31];
      memcpy(buf, &frame[6], 30); buf[30] = '\0';
      out.printf("GPS_SW_VER:%s\n", buf);
      memcpy(buf, &frame[36], 10); buf[10] = '\0';
      out.printf("GPS_HW_VER:%s\n", buf);
      for (uint16_t off = 40; off + 30 <= payLen; off += 30) {
        memcpy(buf, &frame[6 + off], 30); buf[30] = '\0';
        out.printf("GPS_EXT:%s\n", buf);
      }
      out.print("UBX-MON-VER_HEX:");
      for (uint16_t i = 0; i < fLen; i++) out.printf("%02X", frame[i]);
      out.println();
    } else {
      out.println("UBX-MON-VER:TIMEOUT");
    }
    if (pollUbxFrame(port, 0x27, 0x03, frame, sizeof(frame), fLen, 900) && fLen >= 17) {
      uint16_t payLen = (uint16_t)frame[4] | ((uint16_t)frame[5] << 8);
      out.print("GPS_UNIQID:");
      for (uint16_t i = 4; i < payLen; i++) out.printf("%02X", frame[6 + i]);
      out.println();
      out.print("UBX-SEC-UNIQID_HEX:");
      for (uint16_t i = 0; i < fLen; i++) out.printf("%02X", frame[i]);
      out.println();
    } else {
      out.println("UBX-SEC-UNIQID:TIMEOUT");
    }
  }
};

class GeprcCompass {
  bool write(uint8_t r,uint8_t v){Wire.beginTransmission(0x0D);Wire.write(r);Wire.write(v);return Wire.endTransmission()==0;}
  bool read(uint8_t r,uint8_t *p,uint8_t n){Wire.beginTransmission(0x0D);Wire.write(r);if(Wire.endTransmission()!=0)return false;if(Wire.requestFrom(uint8_t(0x0D),n)!=n)return false;for(int i=0;i<n;i++)p[i]=Wire.read();return true;}
  float offset[3]={0,0,0},scale[3]={1,1,1};int16_t mn[3]{},mx[3]{};uint32_t sampleMs=0;
public:
  bool ready=false,calibrated=false,calibrating=false,inStandby=false,zCalibrated=false;
  uint32_t lastSample=0;
  float heading=0,lastRawMagHeading=0,yawOffset=0,declination=0;
  int16_t raw[3]{};uint8_t failCount=0;
  void setStandby(bool standby){
    if(!ready) return;
    inStandby = standby;
  }
  int span(int axis) const {
    if (axis < 0 || axis >= 3) return 0;
    return (mx[axis] >= mn[axis]) ? (int(mx[axis]) - int(mn[axis])) : 0;
  }
  void begin(){
    Preferences p; p.begin("qmc",false);
    calibrated = p.getBool("valid",false);
    zCalibrated = p.getBool("zcal",false);
    for(int i=0;i<3;i++){
      String ko="o"+String(i), ks="s"+String(i);
      offset[i]=p.getFloat(ko.c_str(),0.0f);
      scale[i]=p.getFloat(ks.c_str(),1.0f);
      if(!isfinite(scale[i]) || scale[i] <= 0.1f || scale[i] > 10.0f) scale[i]=1.0f;
    }
    yawOffset=p.getFloat("yaw",0.0f);
    declination=p.getFloat("decl",0.0f);
    p.end();
    write(0x0B,0x01);
    ready=write(0x09,0x1D)||write(0x09,0x11);
    failCount=0;
  }
  void start(){
    calibrating=true;calibrated=false;zCalibrated=false;
    for(int i=0;i<3;i++){mn[i]=32767;mx[i]=-32768;}
  }
  bool finish(){
    for(int i=0;i<2;i++) if(int(mx[i])-mn[i]<200) return false;
    float radius[3]={1.0f,1.0f,1.0f};
    for(int i=0;i<3;i++){
      offset[i]=(float(mx[i])+mn[i])*0.5f;
      radius[i]=fmaxf(1.0f, (float(mx[i])-mn[i])*0.5f);
    }
    if(int(mx[2])-mn[2] >= 350){
      zCalibrated = true;
      float avgR = (radius[0] + radius[1] + radius[2]) / 3.0f;
      for(int i=0;i<3;i++) scale[i] = avgR / radius[i];
    } else {
      zCalibrated = false;
      offset[2] = 0.0f; scale[2] = 1.0f;
      float avgR = (radius[0] + radius[1]) * 0.5f;
      scale[0] = avgR / radius[0];
      scale[1] = avgR / radius[1];
    }
    calibrating=false;calibrated=true;save();return true;
  }
  void save(){
    Preferences p; p.begin("qmc",false);
    p.putBool("valid",calibrated);
    p.putBool("zcal",zCalibrated);
    for(int i=0;i<3;i++){
      String ko="o"+String(i), ks="s"+String(i);
      p.putFloat(ko.c_str(),offset[i]);
      p.putFloat(ks.c_str(),scale[i]);
    }
    p.putFloat("yaw",yawOffset);
    p.putFloat("decl",declination);
    p.end();
  }
  bool alignNorth(){
    yawOffset = fmodf(-lastRawMagHeading - declination + 720.0f, 360.0f);
    save();
    return true;
  }
  void clearAlignment(){
    yawOffset = 0.0f;
    save();
  }
  void tryRecover(){
    static uint32_t lastRecoverMs = 0;
    if(millis() - lastRecoverMs < 1000) return;
    lastRecoverMs = millis();
    write(0x0B, 0x01);
    if(write(0x09, 0x1D) || write(0x09, 0x11)){
      ready = true;
      failCount = 0;
    }
  }
  void update(bool fullCapacity = true, bool imuValid = false, float pitchRad = 0.0f, float rollRad = 0.0f){
    if(!ready) {
      tryRecover();
      return;
    }
    uint32_t interval = (fullCapacity || calibrating) ? 25 : 100;
    if(millis() - sampleMs < interval) return;
    sampleMs = millis();
    uint8_t v[6] = {};
    if(!read(0, v, 6)) {
      failCount++;
      if (failCount > 10) ready = false;
      return;
    }
    failCount = 0;
    lastSample = millis();
    for(int i = 0; i < 3; i++) raw[i] = int16_t(v[i*2] | uint16_t(v[i*2+1]) << 8);
    if(calibrating) for(int i = 0; i < 3; i++){ mn[i] = min(mn[i], raw[i]); mx[i] = max(mx[i], raw[i]); }
    // GEPRC M1025Q (CW0_DEG_FLIP inverted under ceramic antenna) in FLU frame (Fwd, Left, Up):
    // Fwd = -raw[0], Left = +raw[1], Up = -(Fwd x Left)'s Z_chip = -raw[2]
    float x = -(raw[0] - offset[0]) * scale[0];
    float y =  (raw[1] - offset[1]) * scale[1];
    float z = zCalibrated ? -(raw[2] - offset[2]) * scale[2] : 0.0f;
    float hx = x, hy = y;
    if (imuValid && zCalibrated && isfinite(pitchRad) && isfinite(rollRad) &&
        fabsf(pitchRad) < 1.25f && fabsf(rollRad) < 1.25f) {
      float cP = cosf(pitchRad), sP = sinf(pitchRad);
      float cR = cosf(rollRad),  sR = sinf(rollRad);
      float y1 = y * cR - z * sR;
      float z1 = y * sR + z * cR;
      hx = x * cP - z1 * sP;
      hy = y1;
    }
    lastRawMagHeading = fmodf(atan2f(hy, hx) * 180.0f / PI + 720.0f, 360.0f);
    heading = fmodf(lastRawMagHeading + yawOffset + declination + 720.0f, 360.0f);
  }
  bool usable(){return ready&&calibrated&&!calibrating&&millis()-lastSample<2000;}
};
