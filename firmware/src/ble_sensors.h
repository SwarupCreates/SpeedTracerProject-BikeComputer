#pragma once
#include <NimBLEDevice.h>
#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <time.h>
#include <sys/time.h>
#include <atomic>
#include "ant_sensors.h"
#include "ant_priority.h"

// Standard Bluetooth SIG Heart Rate, CSC and Cycling Power measurement profiles.
// Plus Apple Current Time Service (CTS, 0x1805) for automatic clock synchronization.
// All radio operations run off the UI task. Shared state is copied under a mutex.
struct BlePeer { char address[24]={0},name[32]={0}; uint8_t type=0; int profiles=0; int8_t rssi=0; uint32_t lastSeenMs=0; };
struct BleSlot {
 BlePeer peer; NimBLEClient* client=nullptr; bool connected=false;
 char status[48]="Hardware not ready";
 uint32_t hrMs=0,cadMs=0,speedMs=0,powerMs=0;
 int hr=0,cad=0,power=0; float speed=0;
 uint32_t hrPkts=0,lastBeatMs=0; uint16_t rrMs=0;
 bool verifiedApp=false;
 uint32_t validTurns=0;
 uint32_t wheel=0; uint16_t wheelTime=0,crank=0,crankTime=0;
 bool wheelBase=false,crankBase=false;
 uint32_t wheelPktMs=0,wheelNewRevMs=0,crankPktMs=0,crankNewRevMs=0;
 int8_t batteryPct=-1;
 char mfgName[20]={0};
 char fwRev[16]={0};
 uint32_t connectedAtMs=0;
 uint32_t dataPkts=0;
};

enum SensorProto : uint8_t { PROTO_NONE=0, PROTO_BLE=1, PROTO_ANT=2 };
struct SensorCatBinding {
 uint8_t proto=PROTO_NONE;
 char addr[24]={0};
 uint8_t addrType=0;
 char name[32]={0};
 bool verifiedApp=false;
 uint16_t antDevNum=0;
 uint8_t antDevType=0;
 uint8_t antTransType=0;
};

enum AutoScanPhase : uint8_t { SCAN_IDLE=0, SCAN_BLE=1, SCAN_ANT=2 };

static SemaphoreHandle_t bleMutex;
static BleSlot bleSlots[4];
static SensorCatBinding sensCatBind[4]; // 0:HRM, 1:SPD, 2:CAD, 3:PWR
static uint8_t sensCatPref[4] = { PROTO_ANT, PROTO_ANT, PROTO_ANT, PROTO_ANT }; // Default ANT+ per category
static BlePeer bleFound[16]; static int bleFoundCount=0;
static bool bleReady=false,bleBusy=false;
static volatile bool bleEnabled=true;
static volatile bool bleUserWait=false;
static volatile bool bleFastReconnectRequested=false;
static std::atomic<bool> wifiAntPause{false};
static std::atomic<bool> stravaAntPause{false};
static std::atomic<bool> antRadioActive{false};
static bool antDesiredOn=true;
static inline bool antPausedForNet() {
  return wifiAntPause.load() || stravaAntPause.load() || (WiFi.getMode() != WIFI_OFF);
}
static std::atomic<bool> antAcquiring{false};
static std::atomic<int> addProtocolCat{0};
static uint8_t freshAntMask(){
 const uint32_t now = millis();
 const uint32_t stamp[] = {antHRMs, antSpeedMs, antCadMs, antPowerMs};
 uint8_t mask = 0;
 if (antEnabled) for (int i=0;i<4;i++)
  if (stamp[i] && now-stamp[i]<7500UL && (i!=0 || antHR>0)) mask |= 1<<i;
 return mask;
}
// A dual binding stores the ANT identity plus the BLE address and name.
static bool needsBleSlot(int slot, uint8_t fresh){
 for(int k=0;k<4;k++){
  const auto& b=sensCatBind[k];
  if (!b.addr[0] || strcmp(b.addr,bleSlots[slot].peer.address)) continue;
  if (AntPriority::needsBle(k,b.antDevNum!=0,fresh,rideStarted,isFootSport())) return true;
 }
 return false;
}
static int bleCommand=0,bleArg=0,bleCmdCat=0; // 1 scan, 2 connect discovered index, 3 forget slot
static float bleCircum=2.096f;
static volatile int sensScanCat=0; // 0=off, 1..4=active Sensors category page
static volatile AutoScanPhase sensScanPhase=SCAN_IDLE;
static uint32_t sensPhaseStartMs=0;
static constexpr uint32_t SENS_SCAN_WINDOW_MS=6000UL;
static bool bleFresh(uint32_t ms){return ms && millis()-ms<8000UL;}
static bool bleIsWaiting(){return bleUserWait || bleCommand==1 || bleCommand==2;}

// Phone connection & Current Time Service (CTS) state
static bool phoneConnected=false;
static bool ctsSynced=false;
static uint32_t ctsLastSyncMs=0;
static bool ctsSyncPending=false;
static int ctsSyncAttempts=0;
static uint16_t phoneConnHandle=0xFFFF;
static NimBLEClient* phoneClient=nullptr;
static NimBLEServer* bleServer=nullptr;

static bool blePhoneConnected(){return bleEnabled && phoneConnected;}
static bool bleCtsSynced(){return bleEnabled && ctsSynced;}

static int bleCount(){
 if(!bleEnabled || !bleMutex) return 0;
 int n=0;
 xSemaphoreTake(bleMutex,portMAX_DELAY);
 for(auto &s:bleSlots) if(s.connected) n++;
 xSemaphoreGive(bleMutex);
 return n;
}

static int bleSensorConnectedCount(){ return bleCount(); }

static bool bleRequest(int cmd,int arg=0,int cat=0){
 if(!bleReady) return false;
 if(!bleEnabled && (cmd==1 || cmd==2)) return false;
 xSemaphoreTake(bleMutex,portMAX_DELAY);
 bool ok=!bleBusy&&!bleCommand;
 if(ok){bleCommand=cmd;bleArg=arg;bleCmdCat=cat;if(cmd==1||cmd==2)bleUserWait=true;}
 xSemaphoreGive(bleMutex);
 if(ok){
  auto scan=NimBLEDevice::getScan();
  if(scan && scan->isScanning()) scan->stop();
 }
 return ok;
}
static uint16_t bu16(const uint8_t*p){return p[0]|(uint16_t(p[1])<<8);}
static uint32_t bu32(const uint8_t*p){return bu16(p)|(uint32_t(bu16(p+2))<<16);}

static bool parseCtsTime(const uint8_t* p, size_t len, time_t& outEpoch) {
  if (len < 7) return false;
  uint16_t year = p[0] | ((uint16_t)p[1] << 8);
  uint8_t month = p[2];
  uint8_t day = p[3];
  uint8_t hour = p[4];
  uint8_t min = p[5];
  uint8_t sec = p[6];

  if (year < 2024 || year > 2099 || month < 1 || month > 12 || day < 1 || day > 31 || hour > 23 || min > 59 || sec > 59) {
    return false;
  }

  struct tm t = {};
  t.tm_year = year - 1900;
  t.tm_mon = month - 1;
  t.tm_mday = day;
  t.tm_hour = hour;
  t.tm_min = min;
  t.tm_sec = sec;
  t.tm_isdst = -1;

  time_t epoch = mktime(&t);
  if (epoch >= 1704067200LL) {
    outEpoch = epoch;
    return true;
  }
  return false;
}

static void ctsNotifyCallback(NimBLERemoteCharacteristic*, uint8_t* p, size_t len, bool) {
  time_t epoch = 0;
  if (parseCtsTime(p, len, epoch)) {
    timeval tv = {}; tv.tv_sec = epoch; settimeofday(&tv, nullptr);
    RtcClock::instance().queueSyncFromWorker(epoch);
    ctsSynced = true; ctsLastSyncMs = millis();
    uiRevision++;
    Serial.printf("CTS: Clock updated via notification: epoch %lld\n", (long long)epoch);
  }
}

class CtsCharCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* pChar, NimBLEConnInfo&) override {
    std::string val = pChar->getValue();
    time_t epoch = 0;
    if (parseCtsTime((const uint8_t*)val.data(), val.length(), epoch)) {
      timeval tv = {}; tv.tv_sec = epoch; settimeofday(&tv, nullptr);
      RtcClock::instance().queueSyncFromWorker(epoch);
      ctsSynced = true; ctsLastSyncMs = millis();
      uiRevision++;
      Serial.printf("CTS: Clock set by client write: epoch %lld\n", (long long)epoch);
    }
  }
};
static CtsCharCallbacks ctsCharCallbacks;

class BleServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo) override {
    if (!bleEnabled) {
      pServer->disconnect(connInfo.getConnHandle());
      return;
    }
    Serial.printf("BLE Server: Phone connected: %s\n", connInfo.getAddress().toString().c_str());
    xSemaphoreTake(bleMutex, portMAX_DELAY);
    phoneConnected = true;
    phoneConnHandle = connInfo.getConnHandle();
    phoneClient = pServer->getClient(phoneConnHandle);
    ctsSyncPending = true;
    ctsSyncAttempts = 0;
    xSemaphoreGive(bleMutex);
    uiRevision++;
  }
  void onDisconnect(NimBLEServer*, NimBLEConnInfo& connInfo, int reason) override {
    Serial.printf("BLE Server: Phone disconnected: %s (reason %d)\n", connInfo.getAddress().toString().c_str(), reason);
    xSemaphoreTake(bleMutex, portMAX_DELAY);
    phoneConnected = false;
    phoneConnHandle = 0xFFFF;
    phoneClient = nullptr;
    ctsSyncPending = false;
    xSemaphoreGive(bleMutex);
    uiRevision++;
  }
  void onAuthenticationComplete(NimBLEConnInfo& connInfo) override {
    if (!bleEnabled) return;
    Serial.printf("BLE Server: Auth complete: %s\n", connInfo.getAddress().toString().c_str());
    xSemaphoreTake(bleMutex, portMAX_DELAY);
    phoneConnHandle = connInfo.getConnHandle();
    phoneClient = bleServer ? bleServer->getClient(phoneConnHandle) : nullptr;
    ctsSyncPending = true;
    ctsSyncAttempts = 0;
    xSemaphoreGive(bleMutex);
  }
};
static BleServerCallbacks bleServerCallbacks;

static void bleRotation(BleSlot&s,const uint8_t*p,bool wheel,int ticks){
 uint32_t rev=wheel?bu32(p):bu16(p);uint16_t t=bu16(p+(wheel?4:2));
 uint32_t now=millis();
 bool &base=wheel?s.wheelBase:s.crankBase;
 uint32_t &pktMs=wheel?s.wheelPktMs:s.crankPktMs;
 uint32_t &newRevMs=wheel?s.wheelNewRevMs:s.crankNewRevMs;
 uint32_t delta=wheel?uint32_t(rev-s.wheel):uint16_t(rev-s.crank);
 uint16_t dt=t-(wheel?s.wheelTime:s.crankTime);
 if(base && (now-pktMs<=5000UL)){
  if(dt>0 && delta>0){
   if(wheel){float v=delta*bleCircum*ticks*3.6f/dt;if(v<=150 && delta<=500){s.validTurns+=delta;s.speed=v;newRevMs=now;}}
   else {float rpm=delta*60.0f*ticks/dt;if(rpm<=250){s.cad=lroundf(rpm);newRevMs=now;}}
  } else if(newRevMs==0 || (now-newRevMs>2500UL)){
   if(wheel)s.speed=0.0f; else s.cad=0;
  }
  if(wheel)s.speedMs=now; else s.cadMs=now;
 } else {
  newRevMs=now;
  if(wheel)s.speedMs=now; else s.cadMs=now;
 }
 pktMs=now;
 if(wheel){s.wheel=rev;s.wheelTime=t;}else{s.crank=rev;s.crankTime=t;}base=true;
}

static void bleNotify(NimBLERemoteCharacteristic*c,uint8_t*p,size_t n,bool){
 xSemaphoreTake(bleMutex,portMAX_DELAY);
 for(auto&s:bleSlots)if(s.client==c->getClient()){
  if(c->getUUID()==NimBLEUUID((uint16_t)0x2A37)){
   if(n>=2 && (!(p[0]&1)||n>=3)){
    uint32_t now=millis();
    int hr=(p[0]&1)?bu16(p+1):p[1];
    size_t off=(p[0]&1)?3:2;
    if(p[0]&0x08) off+=2; // Energy Expended
    if((p[0]&0x10) && (off+2<=n)){
     uint16_t rrRaw=bu16(p+off);
     s.rrMs=(uint16_t)((uint32_t)rrRaw*1000UL/1024UL);
    } else if(hr>0){
     s.rrMs=(uint16_t)(60000UL/hr);
    }
    if(hr>0&&hr<=250){s.hr=hr;s.hrMs=now;s.hrPkts++;s.dataPkts++;s.lastBeatMs=now;}
   }
  }else if(c->getUUID()==NimBLEUUID((uint16_t)0x2A5B)){
   if(n<1)break;size_t need=1+((p[0]&1)?6:0)+((p[0]&2)?4:0);if(n<need)break;
   s.dataPkts++;
   int off=1;if(p[0]&1){bleRotation(s,p+off,true,1024);off+=6;}if(p[0]&2)bleRotation(s,p+off,false,1024);
  }else if(c->getUUID()==NimBLEUUID((uint16_t)0x2A63)){
   if(n<4)break;uint16_t f=bu16(p);size_t off=4+((f&1)?1:0)+((f&4)?2:0);
   size_t need=off+((f&16)?6:0)+((f&32)?4:0);if(n<need)break;
   s.dataPkts++;
   int power=(int16_t)bu16(p+2);if(power>=-2000&&power<=5000){s.power=power;s.powerMs=millis();}
   if(f&16){bleRotation(s,p+off,true,2048);off+=6;}if(f&32)bleRotation(s,p+off,false,1024);
  }else if(c->getUUID()==NimBLEUUID((uint16_t)0x2A19)){
   if(n>=1 && p[0]<=100) s.batteryPct=(int8_t)p[0];
  }break;
 }
 xSemaphoreGive(bleMutex);
}

static void bleSave(){
 Preferences p;
 if(!p.begin("ble-sensors",false))return;
 for(int i=0;i<4;i++){
  String k=String(i);
  p.putString((k+"a").c_str(),bleSlots[i].peer.address);
  p.putUChar((k+"t").c_str(),bleSlots[i].peer.type);
  p.putString((k+"n").c_str(),bleSlots[i].peer.name);
  p.putBool((k+"v").c_str(),bleSlots[i].verifiedApp);
 }
 p.end();
}

static void saveSensBindings(){
 Preferences p;
 if(!p.begin("sens-bind",false))return;
 for(int i=0;i<4;i++){
  String k=String(i);
  p.putUChar((k+"p").c_str(),sensCatBind[i].proto);
  p.putString((k+"a").c_str(),sensCatBind[i].addr);
  p.putUChar((k+"t").c_str(),sensCatBind[i].addrType);
  p.putString((k+"n").c_str(),sensCatBind[i].name);
  p.putBool((k+"v").c_str(),sensCatBind[i].verifiedApp);
  p.putUShort((k+"dn").c_str(),sensCatBind[i].antDevNum);
  p.putUChar((k+"dt").c_str(),sensCatBind[i].antDevType);
  p.putUChar((k+"tr").c_str(),sensCatBind[i].antTransType);
  p.putUChar((k+"m").c_str(),(sensCatPref[i]==PROTO_BLE)?PROTO_BLE:PROTO_ANT);
 }
 p.end();
}

static uint8_t getSensorCategoryPref(int cat){
 if(cat<1 || cat>4) return PROTO_ANT;
 uint8_t v = sensCatPref[cat - 1];
 return (v == PROTO_BLE) ? PROTO_BLE : PROTO_ANT;
}

static char bleResult[48] = "";
static int bleApp(const BlePeer& peer) {
 if (!strncmp(peer.name,"HeartBLE",8)) return 1;
 if (!strncmp(peer.name,"HeartCast",9)) return 2;
 return 0;
}
static bool bleAddressStillBound(const char* addr, int excludeCat=-1);
static bool bleSlotIsBound(int slotIdx);

// Only a user-selected scan result may replace an offline app address.
static int bleMatchSlot(const BlePeer& p) {
 int freeSlot=-1, appSlot=-1, unboundSlot=-1;
 for(int i=0;i<4;i++){
  auto& s=bleSlots[i];
  if(!strcmp(s.peer.address,p.address) && s.peer.type==p.type) return i;
  if(!s.peer.address[0] && freeSlot<0) freeSlot=i;
  if(!s.connected && bleApp(p) && bleApp(s.peer)==bleApp(p)) appSlot=i;
  if(!s.connected && !bleSlotIsBound(i) && unboundSlot<0) unboundSlot=i;
 }
 if(appSlot>=0) return appSlot;
 return freeSlot>=0 ? freeSlot : unboundSlot;
}
static void bleProgress(BleSlot& s,const char* status,bool interactive) {
 xSemaphoreTake(bleMutex,portMAX_DELAY);
 snprintf(s.status,sizeof(s.status),"%s",status);
 if(interactive) snprintf(bleResult,sizeof(bleResult),"%s",status);
 xSemaphoreGive(bleMutex);
 Serial.printf("HRDBG %s err=%d\n",status,s.client?s.client->getLastError():-1);
}
static bool bleConnect(int i,bool interactive=false,int targetCat=0,uint32_t connectTimeoutMs=0){
 auto& s=bleSlots[i];
 if(!s.peer.address[0] || !bleEnabled)return false;
 bleProgress(s,"Connecting",interactive);
 xSemaphoreTake(bleMutex,portMAX_DELAY);
 s.wheelBase=s.crankBase=false;
 s.hrMs=s.cadMs=s.speedMs=s.powerMs=s.lastBeatMs=0;
 s.hrPkts=0;
 s.dataPkts=0;
 s.batteryPct=-1;
 s.mfgName[0]=0;
 s.fwRev[0]=0;
 s.connectedAtMs=0;
 xSemaphoreGive(bleMutex);
 if(!s.client){
  auto client=NimBLEDevice::createClient();
  xSemaphoreTake(bleMutex,portMAX_DELAY);
  s.client=client;
  xSemaphoreGive(bleMutex);
 }
 auto cl=s.client;
 if(!cl){bleProgress(s,"No BLE client",interactive);return false;}
 uint32_t tmoMs = interactive ? 12000UL : (connectTimeoutMs ? connectTimeoutMs : 9500UL);
 cl->setConnectTimeout(tmoMs);
 cl->setConnectRetries(0);
 cl->setConnectionParams(24,48,0,600);
 // The standard 23-byte ATT MTU is sufficient for heart rate measurements.
 if(!cl->connect(NimBLEAddress(std::string(s.peer.address),s.peer.type),true,false,!bleApp(s.peer))){
  bleProgress(s,"Link failed",interactive);return false;
 }
 const uint16_t svc[]={0x180D,0x1816,0x1818}, chr[]={0x2A37,0x2A5B,0x2A63};
 const char* fail="No service";
 int subscribed=0;
 bool wantHr=(targetCat==1) || (targetCat==0 && ((s.peer.profiles&1)||bleApp(s.peer)));
 bool hrSub=false;
 for(int pass=0;pass<2 && !subscribed && cl->isConnected();pass++){
  bleProgress(s,"Discovering",interactive);
  vTaskDelay(pdMS_TO_TICKS(pass?650:200));
  const auto& services=cl->getServices(true);
  Serial.printf("HRDBG services=%u\n",unsigned(services.size()));
  for(auto service:services){
   Serial.printf("HRDBG service=%s\n",service->getUUID().toString().c_str());
   if(service->getUUID()==NimBLEUUID((uint16_t)0x180F)){
    auto bc=service->getCharacteristic(NimBLEUUID((uint16_t)0x2A19));
    if(bc && bc->canRead()){
     std::string bv=bc->readValue();
     if(!bv.empty() && (uint8_t)bv[0]<=100){
      xSemaphoreTake(bleMutex,portMAX_DELAY);
      s.batteryPct=(int8_t)(uint8_t)bv[0];
      xSemaphoreGive(bleMutex);
     }
     if(bc->canNotify() && bc->getDescriptor(NimBLEUUID(uint16_t(0x2902)))) bc->subscribe(true,bleNotify,true);
    }
    continue;
   }
   if(service->getUUID()==NimBLEUUID((uint16_t)0x180A)){
    auto mc=service->getCharacteristic(NimBLEUUID((uint16_t)0x2A29));
    if(mc && mc->canRead()){
     std::string mv=mc->readValue();
     if(!mv.empty()){
      xSemaphoreTake(bleMutex,portMAX_DELAY);
      snprintf(s.mfgName,sizeof(s.mfgName),"%s",mv.c_str());
      xSemaphoreGive(bleMutex);
     }
    }
    auto fc=service->getCharacteristic(NimBLEUUID((uint16_t)0x2A26));
    if(fc && fc->canRead()){
     std::string fv=fc->readValue();
     if(!fv.empty()){
      xSemaphoreTake(bleMutex,portMAX_DELAY);
      snprintf(s.fwRev,sizeof(s.fwRev),"%s",fv.c_str());
      xSemaphoreGive(bleMutex);
     }
    }
    continue;
   }
   for(int j=0;j<3;j++){
    if(service->getUUID()!=NimBLEUUID(svc[j]))continue;
    if(j==0)fail="No HR field";
    for(auto c:service->getCharacteristics(true)){
     Serial.printf("HRDBG field=%s notify=%d indicate=%d\n",c->getUUID().toString().c_str(),c->canNotify(),c->canIndicate());
     if(c->getUUID()!=NimBLEUUID(chr[j]))continue;
     if(!c->canNotify()&&!c->canIndicate()){fail="No notify";continue;}
     bleProgress(s,"Subscribing",interactive);
     if(!c->getDescriptor(NimBLEUUID(uint16_t(0x2902)))){fail="No CCCD";continue;}
     if(!c->subscribe(c->canNotify(),bleNotify,true)){fail="Notify failed";continue;}
     subscribed++;
     if(!j)hrSub=true;
    }
   }
  }
 }
 if(wantHr && hrSub){
  bleProgress(s,"Await BPM",interactive);
  for(int k=0;k<(interactive || connectTimeoutMs>3500UL ? 150 : 35) && cl->isConnected();k++){
   xSemaphoreTake(bleMutex,portMAX_DELAY);
   bool got=s.hrPkts>0;
   xSemaphoreGive(bleMutex);
   if(got)break;
   vTaskDelay(pdMS_TO_TICKS(100));
  }
 }
 xSemaphoreTake(bleMutex,portMAX_DELAY);
 bool got=s.hrPkts>0;
 bool ok=subscribed && (!wantHr || (hrSub && got)) && cl->isConnected();
 s.connected=ok;
 if(ok) s.connectedAtMs=millis();
 xSemaphoreGive(bleMutex);
 if(!cl->isConnected())fail="Link lost";
 else if(hrSub&&!got)fail="No BPM yet";
 bleProgress(s,ok?"Connected":fail,interactive);
 if(!ok&&cl->isConnected())cl->disconnect();
 return ok;
}

static bool bleAddressStillBound(const char* addr, int excludeCat) {
 if (!addr || !addr[0]) return false;
 for (int i=0;i<4;i++) {
  if (i==excludeCat) continue;
  if (!strcmp(sensCatBind[i].addr, addr)) return true;
 }
 return false;
}

static bool bleSlotIsBound(int slotIdx) {
 return bleAddressStillBound(bleSlots[slotIdx].peer.address);
}

static int inferBleCategory(const BlePeer& p) {
 if ((p.profiles & 1) || bleApp(p)) return 1;
 if (p.profiles & 2) return 2;
 if (p.profiles & 4) return 4;
 return 0;
}

static void recordSingleBlePeer(const NimBLEAdvertisedDevice* d) {
 if(!d || !bleMutex) return;
 int profiles=0;
 const uint16_t ids[]={0x180D,0x1816,0x1818};
 for(int j=0;j<3;j++)if(d->isAdvertisingService(NimBLEUUID(ids[j])))profiles|=1<<j;
 if(!profiles)return;
 uint32_t now=millis();
 std::string addrStr=d->getAddress().toString();
 std::string nameStr=d->getName();
 xSemaphoreTake(bleMutex,portMAX_DELAY);
 int slot=-1, oldest=0;
 uint32_t oldestMs=UINT32_MAX;
 for(int k=0;k<bleFoundCount;k++){
  if(!strcmp(bleFound[k].address,addrStr.c_str())){slot=k;break;}
  if(bleFound[k].lastSeenMs<oldestMs){oldestMs=bleFound[k].lastSeenMs;oldest=k;}
 }
 if(slot<0) slot=(bleFoundCount<16)?bleFoundCount++:oldest;
 auto &p=bleFound[slot];
 snprintf(p.address,sizeof(p.address),"%s",addrStr.c_str());
 snprintf(p.name,sizeof(p.name),"%s",nameStr.empty()?"Cycling sensor":nameStr.c_str());
 p.type=d->getAddress().getType();
 p.profiles=profiles;
 p.rssi=(int8_t)d->getRSSI();
 p.lastSeenMs=now;
 xSemaphoreGive(bleMutex);
}

class BleScanAdvCallbacks : public NimBLEScanCallbacks {
 void onResult(const NimBLEAdvertisedDevice* d) override {
  if (!bleEnabled || sensScanPhase != SCAN_BLE) return;
  recordSingleBlePeer(d);
 }
};
static BleScanAdvCallbacks bleScanAdvCallbacks;

static void pruneStaleBleFound() {
 if (!bleMutex) return;
 uint32_t now=millis();
 xSemaphoreTake(bleMutex,portMAX_DELAY);
 int writeIdx=0;
 for(int k=0;k<bleFoundCount;k++){
  if(now-bleFound[k].lastSeenMs<=25000UL){
   if(writeIdx!=k) bleFound[writeIdx]=bleFound[k];
   writeIdx++;
  }
 }
 bleFoundCount=writeIdx;
 xSemaphoreGive(bleMutex);
}

static void recordDiscoveredBle(const NimBLEScanResults& results) {
 for(int i=0;i<results.getCount();i++) recordSingleBlePeer(results.getDevice(i));
 pruneStaleBleFound();
}

static bool antUiWantsScan(){
 const int cat = sensScanCat;
 return cat >= 1 && cat <= 4 && antEnabled &&
        (sensCatBind[cat-1].proto == PROTO_NONE || addProtocolCat==cat) && getSensorCategoryPref(cat) == PROTO_ANT;
}

static bool antSearchRequested(){
 return antUiWantsScan() && !antPausedForNet();
}

static void startAntCoexistScan(bool discovery = false){
 if(!antReady || antPausedForNet() || !antEnabled)return;
 auto scan=NimBLEDevice::getScan();
 if(!scan || scan->isScanning())return;
 scan->setScanCallbacks(nullptr, true);
 scan->setActiveScan(false);
 scan->setDuplicateFilter(false);
 scan->setMaxResults(0);
 // NimBLE takes milliseconds. Shorten discovery windows around BLE connection
 // events while preserving the existing background receive schedule.
 scan->setInterval(discovery ? 30 : 48);
 scan->setWindow(discovery ? 25 : 40);
 scan->start(0,false,false);
}

static void stopAnyBleScan(){
 auto scan=NimBLEDevice::getScan();
 if(scan && scan->isScanning()) scan->stop();
}

static void sensorsStartAutoScan(int cat) {
 if (cat < 1 || cat > 4) return;
 if (sensScanCat != cat) {
  if (bleMutex) {
   xSemaphoreTake(bleMutex, portMAX_DELAY);
   bleFoundCount = 0;
   bleResult[0] = 0;
   xSemaphoreGive(bleMutex);
  }
  antClearDiscovery();
  sensScanPhase = SCAN_IDLE;
  sensPhaseStartMs = 0;
 }
 sensScanCat = cat;
}

static void sensorsStopAutoScan() {
 addProtocolCat = 0;
 sensScanCat = 0;
 sensScanPhase = SCAN_IDLE;
 antSetDiscoveryFilter(0);
 stopAnyBleScan();
}

static void setSensorCategoryPref(int cat, uint8_t proto) {
 if (cat < 1 || cat > 4) return;
 uint8_t norm = (proto == PROTO_BLE) ? PROTO_BLE : PROTO_ANT;
 int idx = cat - 1;
 bool changed = (sensCatPref[idx] != norm);
 sensCatPref[idx] = norm;
 saveSensBindings();
 if (changed && sensScanCat == cat) {
  stopAnyBleScan();
  antSetDiscoveryFilter(0);
  antClearDiscovery();
  if (bleMutex) {
   xSemaphoreTake(bleMutex, portMAX_DELAY);
   bleFoundCount = 0;
   bleResult[0] = 0;
   xSemaphoreGive(bleMutex);
  }
  sensScanPhase = SCAN_IDLE;
  sensPhaseStartMs = 0;
 }
 uiRevision++;
}

static int sensorsAutoScanRemainingSec() {
 if (!sensScanCat || sensScanPhase == SCAN_IDLE) return 0;
 uint32_t elapsed = millis() - sensPhaseStartMs;
 if (elapsed >= SENS_SCAN_WINDOW_MS) return 0;
 return (int)((SENS_SCAN_WINDOW_MS - elapsed + 999UL) / 1000UL);
}

static void setBleSystemEnabled(bool en) {
 bleEnabled = en;
 Preferences p;
 if (p.begin("cyclo", false)) {
  p.putBool("bleEn", en);
  p.end();
 }
 if (!en) {
  stopAnyBleScan();
  if (bleMutex) {
   xSemaphoreTake(bleMutex, portMAX_DELAY);
   bleFoundCount = 0;
   bleCommand = 0;
   bleUserWait = false;
   ctsSyncPending = false;
   xSemaphoreGive(bleMutex);
  }
 }
 uiRevision++;
}

static void setAntSystemEnabled(bool en) {
 antEnabled = en;
 Preferences p;
 if (p.begin("cyclo", false)) {
  p.putBool("antEn", en);
  p.end();
 }
 if (!en) {
  antSensorsUpdate();
 }
 uiRevision++;
}

static void bindAntCategory(int cat, uint16_t devNum, uint8_t devType, uint8_t transType) {
 if (cat < 1 || cat > 4 || devNum == 0) return;
 sensorsStopAutoScan();
 if (!antEnabled) setAntSystemEnabled(true);
 int idx = cat - 1;
 if (bleMutex) {
  xSemaphoreTake(bleMutex, portMAX_DELAY);
  sensCatBind[idx].proto = PROTO_ANT;
  sensCatPref[idx] = PROTO_ANT;
  sensCatBind[idx].antDevNum = devNum;
  sensCatBind[idx].antDevType = devType & 0x7F;
  sensCatBind[idx].antTransType = transType;
  if (!sensCatBind[idx].addr[0])
   snprintf(sensCatBind[idx].name, sizeof(sensCatBind[idx].name), "ANT+ #%u", (unsigned)devNum);
  xSemaphoreGive(bleMutex);
  saveSensBindings();
 }
 antBindSensor(cat, devNum, devType, transType);
 uiRevision++;
}

static void unpairSensorCategory(int cat) {
 if (cat < 1 || cat > 4) return;
 int idx = cat - 1;
 char oldAddr[24] = {0};
 if (bleMutex) {
  xSemaphoreTake(bleMutex, portMAX_DELAY);
  if (sensCatBind[idx].addr[0]) snprintf(oldAddr, sizeof(oldAddr), "%s", sensCatBind[idx].addr);
  sensCatBind[idx] = {};
  bleResult[0] = 0;
  if (oldAddr[0] && !bleAddressStillBound(oldAddr, idx)) {
   for (auto& s : bleSlots) {
    if (!strcmp(s.peer.address, oldAddr)) {
     auto cl = s.client;
     s = BleSlot();
     s.client = cl;
     if (cl && cl->isConnected()) cl->disconnect();
    }
   }
  }
  xSemaphoreGive(bleMutex);
  saveSensBindings();
  if (oldAddr[0]) bleSave();
 }
 antUnbindSensor(cat);
 antClearDiscovery();
 if (bleMutex) {
  xSemaphoreTake(bleMutex, portMAX_DELAY);
  bleFoundCount = 0;
  xSemaphoreGive(bleMutex);
 }
 sensorsStartAutoScan(cat);
 uiRevision++;
}

static void bleWorker(void*){
 uint32_t retry=millis();
 uint32_t lastCtsTryMs=0;
 AntPriority priority;
 bool fastScan=false;
 uint8_t previousFresh=0;
 uint32_t lastRetryEnd=0;
 bool firstBootRetry=true;
 bool droppedFastRetry=false;
 bool prevBleEn=bleEnabled;
 for(;;){
  bool curBleEn=bleEnabled;
  if (!curBleEn) {
   auto adv = NimBLEDevice::getAdvertising();
   if (adv && adv->isAdvertising()) adv->stop();
   if (phoneConnected && bleServer && phoneConnHandle != 0xFFFF) {
    bleServer->disconnect(phoneConnHandle);
   }
   for (auto& s : bleSlots) {
    if (s.client && s.client->isConnected()) s.client->disconnect();
    if (s.connected) {
     xSemaphoreTake(bleMutex, portMAX_DELAY);
     s.connected = false;
     s.hrMs = s.cadMs = s.speedMs = s.powerMs = 0;
     snprintf(s.status, sizeof(s.status), "Bluetooth OFF");
     xSemaphoreGive(bleMutex);
    }
   }
   if (prevBleEn && !antEnabled) stopAnyBleScan();
   prevBleEn = false;
  } else if (!prevBleEn) {
   auto adv = NimBLEDevice::getAdvertising();
   if (adv && !phoneConnected && !adv->isAdvertising()) adv->start();
   prevBleEn = true;
   firstBootRetry = true; // Prompt reconnect of bound BLE sensors cleanly
   bleFastReconnectRequested = true;
  }

  int cmd,arg,cat;
  xSemaphoreTake(bleMutex,portMAX_DELAY);
  cmd=bleCommand;arg=bleArg;cat=bleCmdCat;bleCommand=0;bleCmdCat=0;
  bleBusy=cmd!=0;
  if(cmd==1||cmd==2)bleUserWait=true;
  xSemaphoreGive(bleMutex);

  if(cmd==1 && curBleEn){
   xSemaphoreTake(bleMutex,portMAX_DELAY);
   bleResult[0]=0;
   xSemaphoreGive(bleMutex);
   stopAnyBleScan();
   if(antReady){antDesiredOn=true;antSensorsStop();}
   auto scan=NimBLEDevice::getScan();
   scan->setScanCallbacks(nullptr, false);
   scan->setActiveScan(true);scan->setDuplicateFilter(true);scan->setMaxResults(40);scan->setInterval(100);scan->setWindow(90);
   auto results=scan->getResults(4500);
   recordDiscoveredBle(results);
   scan->clearResults();
  }else if(cmd==2 && curBleEn){
   stopAnyBleScan();
   if(antReady){antDesiredOn=true;antSensorsStop();}
   int targetCat=cat;
   xSemaphoreTake(bleMutex,portMAX_DELAY);
   int slot=(arg>=0&&arg<bleFoundCount)?bleMatchSlot(bleFound[arg]):-1;
   BlePeer previous{};
   bool attempt=slot>=0&&(arg>=0&&arg<bleFoundCount);
   if(attempt){
    if(!targetCat) targetCat=inferBleCategory(bleFound[arg]);
    previous=bleSlots[slot].peer;
    if(!bleSlots[slot].connected || strcmp(bleSlots[slot].peer.address,bleFound[arg].address)){
     if(bleSlots[slot].connected && bleSlots[slot].client) bleSlots[slot].client->disconnect();
     bleSlots[slot].connected=false;
     bleSlots[slot].peer=bleFound[arg];
    }
   } else snprintf(bleResult,sizeof(bleResult),"%s","Slots full");
   xSemaphoreGive(bleMutex);
   if(attempt){
    bool connectedOk=bleSlots[slot].connected;
    if(!connectedOk) connectedOk=bleConnect(slot,true,targetCat);
    if(connectedOk){
     xSemaphoreTake(bleMutex,portMAX_DELAY);
     int app=bleApp(bleSlots[slot].peer);
     bleSlots[slot].verifiedApp=app!=0;
     for(int j=0;j<4;j++)if(j!=slot && app && !bleSlots[j].connected &&
          bleApp(bleSlots[j].peer)==app && !strcmp(bleSlots[j].peer.name,bleSlots[slot].peer.name))
       bleSlots[j].peer=BlePeer{};
     if(targetCat>=1 && targetCat<=4){
      int idx=targetCat-1;
      char replacedAddr[24]={0};
      if(sensCatBind[idx].addr[0]) snprintf(replacedAddr,sizeof(replacedAddr),"%s",sensCatBind[idx].addr);
      sensCatBind[idx].proto=sensCatBind[idx].antDevNum ? PROTO_ANT : PROTO_BLE;
      sensCatPref[idx]=PROTO_BLE;
      snprintf(sensCatBind[idx].addr,sizeof(sensCatBind[idx].addr),"%s",bleSlots[slot].peer.address);
      sensCatBind[idx].addrType=bleSlots[slot].peer.type;
      snprintf(sensCatBind[idx].name,sizeof(sensCatBind[idx].name),"%s",bleSlots[slot].peer.name);
      sensCatBind[idx].verifiedApp=bleSlots[slot].verifiedApp;
      if(replacedAddr[0] && strcmp(replacedAddr,bleSlots[slot].peer.address) && !bleAddressStillBound(replacedAddr,idx)){
       for(auto& os:bleSlots){
        if(!strcmp(os.peer.address,replacedAddr)){
         auto ocl=os.client; os=BleSlot(); os.client=ocl;
         if(ocl && ocl->isConnected()) ocl->disconnect();
        }
       }
      }
      addProtocolCat=0;
      if(sensScanCat==targetCat) sensScanCat=0;
     }
     xSemaphoreGive(bleMutex);
     bleSave();
     saveSensBindings();
     uiRevision++;
    }else{
     xSemaphoreTake(bleMutex,portMAX_DELAY);
     bleSlots[slot].peer=previous;
     xSemaphoreGive(bleMutex);
    }
   }
   retry=millis();
  }else if(cmd==3&&arg>=0&&arg<4){
   auto c=bleSlots[arg].client;if(c)c->disconnect();
   xSemaphoreTake(bleMutex,portMAX_DELAY);
   char rmAddr[24]={0};
   snprintf(rmAddr,sizeof(rmAddr),"%s",bleSlots[arg].peer.address);
   bleSlots[arg]=BleSlot();bleSlots[arg].client=c;
   for(auto& b:sensCatBind) if(rmAddr[0] && !strcmp(b.addr,rmAddr)){
    if(!b.antDevNum) b={};
    else {
     b.addr[0]=0; b.addrType=0; b.verifiedApp=false;
     snprintf(b.name,sizeof(b.name),"ANT+ #%u",(unsigned)b.antDevNum);
    }
   }
   xSemaphoreGive(bleMutex);
   bleSave();
   saveSensBindings();
  }

  if(!antEnabled || antPausedForNet()) {
    if(antReady) { stopAnyBleScan(); antSensorsStop(); }
    antRadioActive = false;
  }
  uint8_t boundMask=0;
  xSemaphoreTake(bleMutex,portMAX_DELAY);
  for(int k=0;k<4;k++) if(antEnabled && sensCatBind[k].antDevNum) boundMask |= 1<<k;
  xSemaphoreGive(bleMutex);
  const uint8_t fresh = freshAntMask();
  bool fast = priority.update(millis(),boundMask,fresh,rideStarted,isFootSport());
  // A lost ANT source should make its paired backup eligible on the next retry.
  if (previousFresh & ~fresh & boundMask) bleFastReconnectRequested=true;
  previousFresh=fresh;
  antAcquiring = fast;
  if (fastScan != fast && !sensScanCat) {
   stopAnyBleScan();
   fastScan=fast;
   Serial.printf("ANT priority %s mask=%u fresh=%u elapsed=%lu ms\n",
                 fast?"start":"end",boundMask,fresh,(unsigned long)(millis()-priority.start));
  }
  // CTS Time Sync Handshake with connected phone (keep ANT+ paused only during the active GATT read)
  if(!fast && !antSearchRequested() && curBleEn && ctsSyncPending && phoneConnected && phoneClient && (millis()-lastCtsTryMs >= 2000UL)){
    lastCtsTryMs=millis();
    stopAnyBleScan();
    if(antReady){antDesiredOn=true;antSensorsStop();}
    bool success=false;
    if(phoneClient->isConnected()){
      phoneClient->secureConnection();
      auto pCtsService=phoneClient->getService(NimBLEUUID((uint16_t)0x1805));
      if(pCtsService){
        auto pCtsChar=pCtsService->getCharacteristic(NimBLEUUID((uint16_t)0x2A2B));
        if(pCtsChar && pCtsChar->canRead()){
          std::string val=pCtsChar->readValue();
          time_t epoch=0;
          if(parseCtsTime((const uint8_t*)val.data(),val.length(),epoch)){
            timeval tv={};tv.tv_sec=epoch;settimeofday(&tv,nullptr);
            RtcClock::instance().queueSyncFromWorker(epoch);
            ctsSynced=true;ctsLastSyncMs=millis();ctsSyncPending=false;success=true;uiRevision++;
            Serial.printf("CTS: Successfully synced time from phone (epoch %lld)!\n",(long long)epoch);
            if(pCtsChar->canNotify())pCtsChar->subscribe(true,ctsNotifyCallback);
          }
        }
      }
    }
    if(!success){
      ctsSyncAttempts++;
      if(ctsSyncAttempts>=8){
        ctsSyncPending=false;
        Serial.println("CTS: Sync attempts exhausted; will retry on next reconnect or auth");
      }
    }
  }

  // Track unexpected link drops and run scan-first smart auto-reconnect for offline bound BLE sensors
  for(auto&s:bleSlots)if(s.connected&&(!s.client||!s.client->isConnected())){xSemaphoreTake(bleMutex,portMAX_DELAY);s.connected=false;snprintf(s.status,sizeof(s.status),"Reconnecting...");xSemaphoreGive(bleMutex);if(curBleEn)droppedFastRetry=true;}
  bool hasBoundAnt = priority.targets != 0;
  bool anyOfflineBle=false;
  if(curBleEn){
   xSemaphoreTake(bleMutex,portMAX_DELAY);
   for(int i=0;i<4;i++){
    if(bleSlots[i].peer.address[0]&&!bleSlots[i].connected&&needsBleSlot(i,fresh)&&(!bleApp(bleSlots[i].peer)||bleSlots[i].verifiedApp)){
     anyOfflineBle=true;break;
    }
   }
   xSemaphoreGive(bleMutex);
  }
  // Leave retry flags pending until the foreground ANT search finishes.
  bool allowAutoRetryDuringScan = !sensScanCat && !fast &&
    (!hasBoundAnt || !lastRetryEnd || millis()-lastRetryEnd>=5000UL);
  uint32_t retryCooldownMs = hasBoundAnt ? (rideStarted ? 15000UL : 12000UL) : (rideStarted ? 6000UL : 5000UL);
  if(curBleEn && anyOfflineBle && !cmd && !bleCommand && allowAutoRetryDuringScan &&
     ((firstBootRetry && millis() >= 1500UL) || droppedFastRetry || bleFastReconnectRequested || (millis()-retry >= retryCooldownMs))){
   bool immediateReq = firstBootRetry || droppedFastRetry || bleFastReconnectRequested;
   firstBootRetry=false;
   droppedFastRetry=false;
   bleFastReconnectRequested=false;
   retry=millis();
   {
    stopAnyBleScan();
    if(antReady){antDesiredOn=true;antSensorsStop();}
    xSemaphoreTake(bleMutex,portMAX_DELAY);bleBusy=true;xSemaphoreGive(bleMutex);

    // Scan first so rotated RPAs (HeartBLE/HeartCast) and sleeping sensors (Magene S314 etc.)
    // are discovered in a single short window without wasting 4s connecting to dead MACs.
    auto scan=NimBLEDevice::getScan();
    scan->setScanCallbacks(nullptr,false);
    scan->setActiveScan(true);
    scan->setDuplicateFilter(true);
    scan->setMaxResults(36);
    scan->setInterval(100);
    scan->setWindow(90);
    auto results=scan->getResults(hasBoundAnt ? 1400 : 2800);

    bool updatedAny=false;
    for(int i=0;i<4;i++){
     if(!bleEnabled || bleCommand || antSearchRequested()) break;
     if(!bleSlots[i].peer.address[0]||bleSlots[i].connected||!needsBleSlot(i,fresh)) continue;
     int wantApp=bleApp(bleSlots[i].peer);
     if(wantApp && !bleSlots[i].verifiedApp) continue;

     BlePeer matchedPeer{};
     bool foundMatch=false;
     for(int r=0;r<results.getCount();r++){
      auto dev=results.getDevice(r);
      if(!dev) continue;
      BlePeer cand{};
      snprintf(cand.address,sizeof(cand.address),"%s",dev->getAddress().toString().c_str());
      cand.type=dev->getAddress().getType();
      snprintf(cand.name,sizeof(cand.name),"%s",dev->getName().c_str());
      cand.rssi=(int8_t)dev->getRSSI();
      if(dev->isAdvertisingService(NimBLEUUID((uint16_t)0x180D))) cand.profiles|=1;
      if(dev->isAdvertisingService(NimBLEUUID((uint16_t)0x1816))) cand.profiles|=2;
      if(dev->isAdvertisingService(NimBLEUUID((uint16_t)0x1818))) cand.profiles|=4;
      if(wantApp){
       if(bleApp(cand)==wantApp && ((cand.profiles&1) || !strcmp(cand.name,bleSlots[i].peer.name))){
        matchedPeer=cand;foundMatch=true;break;
       }
      } else if(!strcmp(cand.address,bleSlots[i].peer.address)){
       matchedPeer=cand;foundMatch=true;break;
      }
     }

     int catGuess=0;
     for(int k=0;k<4;k++) if(sensCatBind[k].addr[0] && !strcmp(sensCatBind[k].addr,bleSlots[i].peer.address)){catGuess=k+1;break;}

     if(foundMatch){
      char oldAddr[24]={0};
      xSemaphoreTake(bleMutex,portMAX_DELAY);
      snprintf(oldAddr,sizeof(oldAddr),"%s",bleSlots[i].peer.address);
      if(wantApp || strcmp(matchedPeer.address,oldAddr) || matchedPeer.type!=bleSlots[i].peer.type){
       updatedAny=true;
      }
      if(!matchedPeer.name[0] && bleSlots[i].peer.name[0]){
       snprintf(matchedPeer.name,sizeof(matchedPeer.name),"%s",bleSlots[i].peer.name);
      }
      bleSlots[i].peer=matchedPeer;
      if(wantApp) bleSlots[i].verifiedApp=true;
      for(int k=0;k<4;k++){
       if(sensCatBind[k].addr[0] && (!strcmp(sensCatBind[k].addr,oldAddr) || (wantApp && k==0 && bleApp(bleSlots[i].peer)==wantApp))){
        if(!catGuess) catGuess=k+1;
        snprintf(sensCatBind[k].addr,sizeof(sensCatBind[k].addr),"%s",matchedPeer.address);
        sensCatBind[k].addrType=matchedPeer.type;
        if(matchedPeer.name[0]) snprintf(sensCatBind[k].name,sizeof(sensCatBind[k].name),"%s",matchedPeer.name);
        if(wantApp) sensCatBind[k].verifiedApp=true;
       }
      }
      xSemaphoreGive(bleMutex);
      if(bleConnect(i,false,catGuess?catGuess:1,hasBoundAnt ? 3500UL : 10000UL)){
       updatedAny=true;
      }
      // Resume listening before another connection attempt on a live ANT ride.
      if (fresh && rideStarted) break;
     } else if(!hasBoundAnt && immediateReq && !wantApp){
      // One direct connect attempt for fixed-MAC sensors whose slow adv interval missed the short scan
      if(bleConnect(i,false,catGuess,6000UL)){
       updatedAny=true;
      }
     }
    }
    scan->clearResults();
    if(updatedAny){
     bleSave();
     saveSensBindings();
     uiRevision++;
    }
    lastRetryEnd=retry=millis();
   }
  }

  // Preference-locked Scanner for Sensors category view (ANT+ or BLE per saved category preference)
  int scanCat = sensScanCat;
  bool boundAlready = (scanCat >= 1 && scanCat <= 4 && addProtocolCat!=scanCat && sensCatBind[scanCat - 1].proto != PROTO_NONE);
  bool pendingCmd = false;
  xSemaphoreTake(bleMutex,portMAX_DELAY);pendingCmd=(bleCommand!=0);xSemaphoreGive(bleMutex);

  if (scanCat >= 1 && scanCat <= 4 && !boundAlready && !pendingCmd) {
   uint8_t wantProto = getSensorCategoryPref(scanCat);
   if (wantProto == PROTO_BLE) {
    antSetDiscoveryFilter(0);
    if (curBleEn) {
     if (sensScanPhase != SCAN_BLE) {
      sensScanPhase = SCAN_BLE;
      sensPhaseStartMs = millis();
      uiRevision++;
     }
     stopAnyBleScan();
     if (antReady) { antDesiredOn = true; antSensorsStop(); }
     antRadioActive = false;
     auto scan = NimBLEDevice::getScan();
     scan->setScanCallbacks(&bleScanAdvCallbacks, false);
     scan->setActiveScan(true);
     scan->setDuplicateFilter(true);
     scan->setMaxResults(0);
     scan->setInterval(100);
     scan->setWindow(90);
     scan->start(SENS_SCAN_WINDOW_MS, false, false);
     while (scan->isScanning()) {
      if (!bleEnabled || bleCommand != 0 || sensScanCat != scanCat ||
          (addProtocolCat!=scanCat && sensCatBind[scanCat - 1].proto != PROTO_NONE) || getSensorCategoryPref(scanCat) != PROTO_BLE) {
       scan->stop();
       break;
      }
      pruneStaleBleFound();
      vTaskDelay(pdMS_TO_TICKS(150));
     }
     scan->setScanCallbacks(nullptr, false);
     scan->clearResults();
     pruneStaleBleFound();
     sensPhaseStartMs = millis();
     vTaskDelay(pdMS_TO_TICKS(40));
    } else {
     if (sensScanPhase != SCAN_IDLE) {
      sensScanPhase = SCAN_IDLE;
      uiRevision++;
     }
     stopAnyBleScan();
     antRadioActive = true;
     if (antEnabled && !antPausedForNet()) {
      if (antDesiredOn && !antReady) antSensorsBegin();
      if (antReady) startAntCoexistScan();
     } else if (antReady) {
      antSensorsStop();
     }
     antRadioActive = antReady;
    }
   } else {
    // PROTO_ANT preferred: keep ANT+ discovery active continuously without BLE scan switching
    if (antEnabled && !antPausedForNet()) {
     if (curBleEn) {
      auto adv = NimBLEDevice::getAdvertising();
      if (adv && adv->isAdvertising()) adv->stop();
     }
     static bool retriedSearch = false;
     if (sensScanPhase != SCAN_ANT) {
      stopAnyBleScan(); // Replace the background scan without disconnecting GATT clients.
      retriedSearch = false;
      sensScanPhase = SCAN_ANT;
      sensPhaseStartMs = millis();
      uiRevision++;
     }
     antRadioActive = true;
     antDesiredOn = true;
     if (!antReady) antSensorsBegin();
     if (antReady) {
      // Re-phase once if the passive windows keep missing periodic ANT packets.
      if (!retriedSearch && millis() - sensPhaseStartMs >= 5000UL) {
       retriedSearch = true;
       if (!antGetDiscovered(scanCat, nullptr, 1)) {
        stopAnyBleScan();
        antSetDiscoveryFilter(0);
       }
      }
      antSetDiscoveryFilter(scanCat);
      startAntCoexistScan(true);
     }
     antRadioActive = antReady;
    } else {
     if (sensScanPhase != SCAN_IDLE) {
      sensScanPhase = SCAN_IDLE;
      antSetDiscoveryFilter(0);
      uiRevision++;
     }
     if (antReady) { stopAnyBleScan(); antSensorsStop(); }
     antRadioActive = false;
    }
   }
  } else {
   if (sensScanPhase != SCAN_IDLE) {
    sensScanPhase = SCAN_IDLE;
    antSetDiscoveryFilter(0);
   }
   if (curBleEn && !phoneConnected) {
    auto adv = NimBLEDevice::getAdvertising();
    if (fast && adv && adv->isAdvertising()) adv->stop();
    if (!fast && adv && !adv->isAdvertising()) adv->start();
   }
   antRadioActive = true;
   if(antEnabled && !pendingCmd && !antPausedForNet()){
    if(antDesiredOn && !antReady) antSensorsBegin();
    if(antReady) startAntCoexistScan(fastScan);
   }else if(antReady){
    stopAnyBleScan();
    antSensorsStop();
   }
   if (antPausedForNet() && antReady) {
    stopAnyBleScan();
    antSensorsStop();
   }
   antRadioActive = antReady;
  }

  xSemaphoreTake(bleMutex,portMAX_DELAY);bleBusy=false;if(!bleCommand)bleUserWait=false;xSemaphoreGive(bleMutex);vTaskDelay(pdMS_TO_TICKS(100));
 }
}

static void bleBegin(){
 bleMutex=xSemaphoreCreateMutex();if(!bleMutex)return;
 antSensorsLoadBindings();
 if(!NimBLEDevice::init("SpeedTracer")){Serial.println("Bluetooth unavailable: initialization failed");return;}

 // Enable Security & Bonding for Apple iOS CTS
 NimBLEDevice::setSecurityAuth(true, false, true); // bonding, mitm, sc
 NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT); // Just Works

 // Start Server for incoming phone connections
 bleServer=NimBLEDevice::createServer();
 if(bleServer){
   bleServer->setCallbacks(&bleServerCallbacks);
   bleServer->advertiseOnDisconnect(true);

   // Device Information Service (0x180A)
   auto pDis=bleServer->createService(NimBLEUUID((uint16_t)0x180A));
   if(pDis){
     auto pMfr=pDis->createCharacteristic(NimBLEUUID((uint16_t)0x2A29),NIMBLE_PROPERTY::READ);
     if(pMfr)pMfr->setValue("SpeedTracer");
     auto pModel=pDis->createCharacteristic(NimBLEUUID((uint16_t)0x2A24),NIMBLE_PROPERTY::READ);
     if(pModel)pModel->setValue("V2");
   }

   // Current Time Service (0x1805) - Local server for Android / Web writes
   auto pCts=bleServer->createService(NimBLEUUID((uint16_t)0x1805));
   if(pCts){
     auto pTimeChar=pCts->createCharacteristic(
       NimBLEUUID((uint16_t)0x2A2B),
       NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::NOTIFY
     );
     if(pTimeChar)pTimeChar->setCallbacks(&ctsCharCallbacks);
   }
 }

 // Configure Advertising for iPhone discovery with Apple ANCS solicitation
 NimBLEAdvertising* pAdv=NimBLEDevice::getAdvertising();
 if(pAdv){
   NimBLEAdvertisementData advData;
   advData.setFlags(0x06); // General Discoverable + BR/EDR Not Supported
   advData.addServiceUUID(NimBLEUUID((uint16_t)0x1805)); // CTS

   const uint8_t ancsSolicit[] = {
     0x11, 0x15,
     0xD0, 0x00, 0x2D, 0x12, 0x1E, 0x4B, 0x0F, 0xA4,
     0x99, 0x4E, 0xCE, 0xB5, 0x31, 0xF4, 0x05, 0x79
   };
   advData.addData(ancsSolicit, sizeof(ancsSolicit));
   pAdv->setAdvertisementData(advData);

   NimBLEAdvertisementData scanData;
   scanData.setName("SpeedTracer");
   scanData.setAppearance(0x0440); // Generic Cycling Computer
   pAdv->setScanResponseData(scanData);
   pAdv->setMinInterval(160); // 100 ms (reduces BLE adv collisions with ANT+ coexist windows)
   pAdv->setMaxInterval(320); // 200 ms

   if (bleEnabled) {
     pAdv->start();
     Serial.println("BLE: Advertising as 'SpeedTracer' with ANCS solicitation and CTS");
   } else {
     Serial.println("BLE: Controller ready (advertising paused because Bluetooth is OFF)");
   }
 }

 Preferences p;
 if(p.begin("ble-sensors",false)) {
   for(int i=0;i<4;i++) {
     String k=String(i), addressKey=k+"a", nameKey=k+"n";
     if(p.isKey(addressKey.c_str()))
       snprintf(bleSlots[i].peer.address,24,"%s",p.getString(addressKey.c_str(),"").c_str());
     if(p.isKey(nameKey.c_str()))
       snprintf(bleSlots[i].peer.name,32,"%s",p.getString(nameKey.c_str(),"").c_str());
     bleSlots[i].verifiedApp=p.getBool((k+"v").c_str(),false);
     bleSlots[i].peer.type=p.getUChar((k+"t").c_str(),0);
   }
   p.end();
 }

 bool anyBound=false;
 Preferences bp;
 if(bp.begin("sens-bind",true)) {
   for(int i=0;i<4;i++) {
     String k=String(i);
     sensCatBind[i].proto = bp.getUChar((k+"p").c_str(), PROTO_NONE);
     if(bp.isKey((k+"a").c_str())) snprintf(sensCatBind[i].addr,24,"%s",bp.getString((k+"a").c_str(),"").c_str());
     sensCatBind[i].addrType = bp.getUChar((k+"t").c_str(), 0);
     if(bp.isKey((k+"n").c_str())) snprintf(sensCatBind[i].name,32,"%s",bp.getString((k+"n").c_str(),"").c_str());
     sensCatBind[i].verifiedApp = bp.getBool((k+"v").c_str(), false);
     sensCatBind[i].antDevNum = bp.getUShort((k+"dn").c_str(), 0);
     sensCatBind[i].antDevType = bp.getUChar((k+"dt").c_str(), 0);
     sensCatBind[i].antTransType = bp.getUChar((k+"tr").c_str(), 0);
     uint8_t savedPref = bp.isKey((k+"m").c_str()) ? bp.getUChar((k+"m").c_str(), PROTO_ANT) : PROTO_ANT;
     sensCatPref[i] = (savedPref == PROTO_BLE) ? PROTO_BLE : PROTO_ANT;
     if(sensCatBind[i].proto != PROTO_NONE) anyBound=true;
   }
   bp.end();
 }
 // Reconcile any bound PROTO_BLE category into bleSlots if missing from ble-sensors NVS
 bool syncedSlot=false;
 for(int i=0;i<4;i++){
   if(sensCatBind[i].addr[0]){
     bool foundSlot=false;
     int emptyIdx=-1;
     for(int s=0;s<4;s++){
       if(!strcmp(bleSlots[s].peer.address,sensCatBind[i].addr)){ foundSlot=true; break; }
       if(!bleSlots[s].peer.address[0] && emptyIdx<0) emptyIdx=s;
     }
     if(!foundSlot && emptyIdx>=0){
       snprintf(bleSlots[emptyIdx].peer.address,24,"%s",sensCatBind[i].addr);
       bleSlots[emptyIdx].peer.type=sensCatBind[i].addrType;
       snprintf(bleSlots[emptyIdx].peer.name,32,"%s",sensCatBind[i].name);
       bleSlots[emptyIdx].verifiedApp=sensCatBind[i].verifiedApp;
       syncedSlot=true;
     }
   }
 }
 if(syncedSlot) bleSave();
 // Sync ANT+ bindings if present in ant-bind or migrate legacy BLE slots
 if(!anyBound) {
   for(int i=0;i<4;i++){
     AntBoundTarget ab{};
     if(antGetBoundTarget(i+1,&ab)){
       sensCatBind[i].proto=PROTO_ANT;
       sensCatBind[i].antDevNum=ab.devNum;
       sensCatBind[i].antDevType=ab.devType;
       sensCatBind[i].antTransType=ab.transType;
       snprintf(sensCatBind[i].name,sizeof(sensCatBind[i].name),"ANT+ #%u",(unsigned)ab.devNum);
       anyBound=true;
     }
   }
   for(int s=0;s<4;s++){
     if(!bleSlots[s].peer.address[0]) continue;
     if(bleApp(bleSlots[s].peer) && sensCatBind[0].proto==PROTO_NONE){
       sensCatBind[0].proto=PROTO_BLE;
       snprintf(sensCatBind[0].addr,24,"%s",bleSlots[s].peer.address);
       sensCatBind[0].addrType=bleSlots[s].peer.type;
       snprintf(sensCatBind[0].name,32,"%s",bleSlots[s].peer.name);
       sensCatBind[0].verifiedApp=bleSlots[s].verifiedApp;
       anyBound=true;
     }
   }
   if(anyBound) saveSensBindings();
 } else {
   // Keep ant-bind mirror coherent with sens-bind
   for(int i=0;i<4;i++){
     if(sensCatBind[i].proto==PROTO_ANT && sensCatBind[i].antDevNum>0){
       AntBoundTarget cur{};
       if(!antGetBoundTarget(i+1,&cur) || cur.devNum!=sensCatBind[i].antDevNum){
         antBindSensor(i+1,sensCatBind[i].antDevNum,sensCatBind[i].antDevType,sensCatBind[i].antTransType);
       }
     }else{
       AntBoundTarget cur{};
       if(antGetBoundTarget(i+1,&cur)) antUnbindSensor(i+1);
     }
   }
 }

 for (auto& b : sensCatBind) if (antEnabled && b.antDevNum) antAcquiring=true;
 bleReady=xTaskCreate(bleWorker,"ble-sensors",8192,nullptr,1,nullptr)==pdPASS;
 if(!bleReady){antAcquiring=false;NimBLEDevice::deinit(true);Serial.println("Bluetooth unavailable: worker allocation failed");}
 else Serial.println("Bluetooth ready: controller, host, CTS server and sensor worker initialized");
}

static int bleHR=0;static bool bleHRReady=false,bleCadReady=false,bleSpeedReady=false,blePowerReady=false;
static int bleSlotHR=0,bleSlotCad=0,bleSlotPower=0;static float bleSlotSpeed=0;
static uint32_t wheelTurns = 0, wheelSource = 0;
static bool bleSlotHrReady=false,bleSlotCadReady=false,bleSlotSpeedReady=false,bleSlotPowerReady=false;
static float bleSpeed=0;static int bleCad=0,blePower=0;
static bool bleHrFromBle=false,bleHrFromAnt=false;
static uint32_t bleHrmLastBeatMs=0,bleHrmPkts=0;
static uint16_t bleHrmRrMs=0;
static char bleHrmDevName[32]={0};

// Rolling real-time sensor telemetry buffers (2 Hz x 96 pts = 48s per category)
static constexpr int SENS_HIST_MAX = 96;
struct SensorHistoryBuf {
 float vals[SENS_HIST_MAX] = {};
 uint8_t count = 0;
 uint8_t head = 0;
 uint32_t lastSampleMs = 0;
 double sum = 0.0;
 uint32_t totalCount = 0;
 float peakVal = 0.0f;
 void clear() { count = 0; head = 0; lastSampleMs = 0; sum = 0.0; totalCount = 0; peakVal = 0.0f; }
 void push(float v) {
  vals[head] = v;
  head = (head + 1) % SENS_HIST_MAX;
  if (count < SENS_HIST_MAX) count++;
  sum += (double)v;
  totalCount++;
  if (v > peakVal) peakVal = v;
 }
 float average() const {
  return (totalCount > 0) ? (float)(sum / (double)totalCount) : 0.0f;
 }
 float sessionMax() const {
  return peakVal;
 }
 float getOldest(int idx) const {
  if (idx < 0 || idx >= count) return 0.0f;
  int start = (count < SENS_HIST_MAX) ? 0 : head;
  return vals[(start + idx) % SENS_HIST_MAX];
 }
};
static SensorHistoryBuf sensHist[4];

struct BoundSensorUiDetails {
 bool isBle = false;
 bool connected = false;
 int8_t batPct = -1;
 uint8_t batStatus = 0; // ANT+ 1=New..5=Crit
 float batVolts = 0.0f;
 int8_t rssi = 0;
 uint32_t pkts = 0;
 uint16_t antDevNum = 0;
 uint8_t antDevType = 0;
 uint8_t antMfgId = 0;
 uint8_t antHwVer = 0, antSwVer = 0, antModel = 0;
 uint16_t rrMs = 0;
 uint32_t validTurns = 0;
 uint32_t connectedAtMs = 0;
 char addr[24] = {0};
 char mfgName[20] = {0};
 char fwRev[16] = {0};
 char status[48] = {0};
};

static BoundSensorUiDetails getBoundSensorUiDetails(int catIdx) {
 BoundSensorUiDetails d{};
 if (catIdx < 0 || catIdx >= 4) return d;
 SensorCatBinding bind{};
 if (bleMutex) {
  xSemaphoreTake(bleMutex, portMAX_DELAY);
  bind = sensCatBind[catIdx];
  if (bleEnabled && bind.addr[0] && !(freshAntMask() & (1<<catIdx))) {
   for(const auto& slot:bleSlots)
    if (slot.connected && !strcmp(slot.peer.address,bind.addr)) bind.proto=PROTO_BLE;
  }
  if (bind.proto == PROTO_BLE) {
   d.isBle = true;
   snprintf(d.addr, sizeof(d.addr), "%s", bind.addr);
   for (const auto& s : bleSlots) {
    if (!strcmp(s.peer.address, bind.addr)) {
     d.connected = s.connected;
     d.batPct = s.batteryPct;
     d.rssi = s.peer.rssi;
     d.pkts = s.dataPkts ? s.dataPkts : s.hrPkts;
     d.rrMs = s.rrMs;
     d.validTurns = s.validTurns;
     d.connectedAtMs = s.connectedAtMs;
     snprintf(d.mfgName, sizeof(d.mfgName), "%s", s.mfgName);
     snprintf(d.fwRev, sizeof(d.fwRev), "%s", s.fwRev);
     snprintf(d.status, sizeof(d.status), "%s", s.status);
     break;
    }
   }
  }
  xSemaphoreGive(bleMutex);
 }
 if (bind.proto == PROTO_ANT) {
  d.isBle = false;
  d.antDevNum = bind.antDevNum;
  d.antDevType = bind.antDevType;
  uint32_t now = millis();
  if (catIdx == 0) {
   d.connected = (antEnabled && antHRMs && (now - antHRMs < 7500));
   d.batPct = antHrmBatPct; d.batStatus = antHrmBatStatus; d.batVolts = antHrmBatV;
   d.rssi = antHrmRssi; d.pkts = antHrmPagesRx; d.antMfgId = antHrmMfgId;
   d.antHwVer = antHrmHwVer; d.antSwVer = antHrmSwVer; d.antModel = antHrmModel;
  } else if (catIdx == 1) {
   d.connected = (antEnabled && antSpeedMs && (now - antSpeedMs < 7500));
   d.batPct = antSpdBatPct; d.batStatus = antSpdBatStatus; d.batVolts = antSpdBatV;
   d.rssi = antSpdRssi; d.pkts = antSpdPagesRx; d.validTurns = antWheelTurns;
  } else if (catIdx == 2) {
   d.connected = (antEnabled && antCadMs && (now - antCadMs < 7500));
   d.batPct = antCadBatPct; d.batStatus = antCadBatStatus; d.batVolts = antCadBatV;
   d.rssi = antCadRssi; d.pkts = antCadPagesRx;
  } else {
   d.connected = (antEnabled && antPowerMs && (now - antPowerMs < 7500));
   d.batPct = antPowerBatPct; d.batStatus = antPowerBatStatus; d.batVolts = antPowerBatV;
   d.rssi = antPowerRssi; d.pkts = antPowerPagesRx;
  }
  snprintf(d.status, sizeof(d.status), "%s", d.connected ? "Receiving ANT+" : (antEnabled ? "Listening ANT+" : "ANT+ Off"));
 }
 return d;
}

static void sampleSensorHistory() {
 uint32_t now = millis();
 bool ready[4] = { bleHRReady, bleSpeedReady, bleCadReady, blePowerReady };
 float val[4]  = { (float)bleHR, bleSpeed, (float)bleCad, (float)blePower };
 for (int i = 0; i < 4; i++) {
  if (sensCatBind[i].proto == PROTO_NONE) {
   sensHist[i].clear();
   continue;
  }
  if (!ready[i]) continue;
  if (sensHist[i].lastSampleMs == 0 || (now - sensHist[i].lastSampleMs >= 500UL)) {
   sensHist[i].lastSampleMs = now;
   sensHist[i].push(val[i]);
  }
 }
}

static const BleSlot* findBoundBleSlotLocked(int catIdx, uint32_t graceDisconnectMs=0) {
 if (catIdx < 0 || catIdx >= 4 || !sensCatBind[catIdx].addr[0]) return nullptr;
 uint32_t now = millis();
 for (const auto& s : bleSlots) {
  if (strcmp(s.peer.address, sensCatBind[catIdx].addr)) continue;
  if (s.connected) return &s;
  if (graceDisconnectMs > 0) {
   uint32_t lastMs = (catIdx == 0) ? s.hrMs : ((catIdx == 1) ? s.speedMs : ((catIdx == 2) ? s.cadMs : s.powerMs));
   if (lastMs && (now - lastMs < graceDisconnectMs)) return &s;
  }
 }
 return nullptr;
}

static void bleReadings(){
 bleHRReady=bleCadReady=bleSpeedReady=blePowerReady=false;
 bleSlotHrReady=bleSlotCadReady=bleSlotSpeedReady=bleSlotPowerReady=false;
 bleSlotHR=bleSlotCad=bleSlotPower=0; bleSlotSpeed=0.0f;
 bleHrFromBle=bleHrFromAnt=false;
 wheelSource=0;
 if(bleEnabled && bleMutex){
  xSemaphoreTake(bleMutex,portMAX_DELAY);
  bleCircum=cfg.wheelCircumM;
  antWheelCircumMm=(uint32_t)lroundf(cfg.wheelCircumM*1000.0f);

  if (auto s = findBoundBleSlotLocked(0, 4000UL)) {
   if ((s->connected ? bleFresh(s->hrMs) : (s->hrMs && millis() - s->hrMs < 4000UL)) && s->hr > 0) {
    bleHR=s->hr;bleHRReady=true;bleHrFromBle=true;
    bleSlotHR=s->hr;bleSlotHrReady=true;
    bleHrmLastBeatMs=s->lastBeatMs;bleHrmPkts=s->hrPkts;bleHrmRrMs=s->rrMs;
    snprintf(bleHrmDevName,sizeof(bleHrmDevName),"%s",s->peer.name[0]?s->peer.name:"BLE HRM");
   }
  }
  if (auto s = findBoundBleSlotLocked(1, 5000UL)) {
   if (s->connected ? bleFresh(s->speedMs) : (s->speedMs && millis() - s->speedMs < 5000UL)) {
    wheelSource=1+(s-bleSlots);wheelTurns=s->validTurns;
    bleSpeed=s->speed;bleSpeedReady=true;
    bleSlotSpeed=s->speed;bleSlotSpeedReady=true;
   }
  }
  if (auto s = findBoundBleSlotLocked(2, 5000UL)) {
   if (s->connected ? bleFresh(s->cadMs) : (s->cadMs && millis() - s->cadMs < 5000UL)) {
    bleCad=s->cad;bleCadReady=true;bleSlotCad=s->cad;bleSlotCadReady=true;
   }
  }
  if (auto s = findBoundBleSlotLocked(3, 5000UL)) {
   if (s->connected ? bleFresh(s->powerMs) : (s->powerMs && millis() - s->powerMs < 5000UL)) {
    blePower=s->power;blePowerReady=true;bleSlotPower=s->power;bleSlotPowerReady=true;
   }
  }
  xSemaphoreGive(bleMutex);
 } else {
  antWheelCircumMm=(uint32_t)lroundf(cfg.wheelCircumM*1000.0f);
 }
 antSensorsUpdate();
 if (sensCatBind[0].proto == PROTO_ANT && antEnabled && antHRMs && (millis() - antHRMs < 7500) && antHR > 0) {
  bleHR = antHR;
  bleHRReady = true;
  bleHrFromAnt = true;
  bleHrFromBle = false;
 }
 if (sensCatBind[1].proto == PROTO_ANT && antEnabled && antSpeedMs && (millis() - antSpeedMs < 7500)) {
  wheelSource = 0x10000UL + antSpdDevId; wheelTurns = antWheelTurns;
  bleSpeed = antSpeed;
  bleSpeedReady = true;
 }
 if (sensCatBind[2].proto == PROTO_ANT && antEnabled && antCadMs && (millis() - antCadMs < 7500)) {
  bleCad = antCad;
  bleCadReady = true;
 }
 if (sensCatBind[3].proto == PROTO_ANT && antEnabled && antPowerMs && (millis() - antPowerMs < 7500)) {
  blePower = antPower;
  blePowerReady = true;
 }
}

static void bleHttp(){
 server.on("/ble",HTTP_GET,[](){JsonDocument d;d["ready"]=bleReady;d["enabled"]=(bool)bleEnabled;d["phoneConnected"]=blePhoneConnected();d["ctsSynced"]=bleCtsSynced();if(bleMutex){xSemaphoreTake(bleMutex,portMAX_DELAY);d["busy"]=bleBusy||bleCommand;d["result"]=bleResult;for(int i=0;i<bleFoundCount;i++){auto o=d["found"].add<JsonObject>();o["index"]=i;o["name"]=bleFound[i].name;o["address"]=bleFound[i].address;o["profiles"]=bleFound[i].profiles;}for(int i=0;i<4;i++){auto&s=bleSlots[i];auto o=d["saved"].add<JsonObject>();o["slot"]=i;o["name"]=s.peer.name;o["address"]=s.peer.address;o["connected"]=s.connected;o["status"]=s.status;o["heartRateReady"]=s.connected&&bleFresh(s.hrMs);o["cadenceReady"]=s.connected&&bleFresh(s.cadMs);o["speedReady"]=s.connected&&bleFresh(s.speedMs);o["powerReady"]=s.connected&&bleFresh(s.powerMs);}xSemaphoreGive(bleMutex);}String text;serializeJson(d,text);server.send(200,"application/json",text);});
 server.on("/ble",HTTP_POST,[](){JsonDocument d;if(deserializeJson(d,server.arg("plain"))){server.send(400,"text/plain","Invalid JSON");return;}String a=d["action"]|"";int cmd=a=="scan"?1:a=="connect"?2:a=="forget"?3:0;int index=d["index"]|-1;
 if(!cmd||(cmd==2&&(index<0||index>=bleFoundCount))||(cmd==3&&(index<0||index>=4))){server.send(400,"text/plain","Invalid action/index");return;} bool ok=bleRequest(cmd,index);server.send(ok?202:409,"text/plain",ok?"Request queued":"Bluetooth busy, OFF, or not ready; retry shortly");});
}
