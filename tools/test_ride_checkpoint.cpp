// C++20 host test. Run in an empty temp directory. Uses in-memory SD files.
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <cstddef>
#include <map>
#include <string>
#include <vector>
using namespace std;
using String = string;
using Bytes = vector<uint8_t>;
static map<String, Bytes> disk;
static bool failJournalOpen;
enum { FILE_READ, FILE_WRITE, FILE_APPEND };
struct File {
  String name;
  size_t pos = 0;
  operator bool() const { return !name.empty(); }
  String path() { return name; }
  void close() { name.clear(); }
  size_t size() {
    // A newly created VFS file has no valid cached stat until the first write.
    if (name.ends_with(".journal") && disk[name].empty()) return 123;
    return disk[name].size();
  }
  size_t position() { return pos; }
  void flush() {}
  bool getWriteError() { return false; }
  bool seek(size_t n) { pos = n; return n <= size(); }
  size_t read(uint8_t* p, size_t n) {
    n = min(size()-pos, n);
    if (n) memcpy(p, disk[name].data()+pos, n);
    pos += n;
    return n;
  }
  size_t write(const uint8_t* p, size_t n) {
    disk[name].resize(max(size(), pos+n));
    memcpy(disk[name].data()+pos, p, n);
    pos += n;
    return n;
  }
  size_t print(const char* p) { return write((const uint8_t*)p, strlen(p)); }
  File openNextFile() {
    if (pos++) return {};
    return {"/activities/test.journal"};
  }
} activityFile, gpxFile, samplesFile;
struct {
  bool exists(String p) { return p == "/activities" || disk.count(p); }
  File open(String p, int mode = FILE_READ) {
    if (failJournalOpen && p.ends_with(".journal")) return {};
    if (mode == FILE_WRITE) disk[p].clear();
    return {p, mode == FILE_APPEND ? disk[p].size() : 0};
  }
  bool rename(String a, String b) { disk[b]=disk[a];disk.erase(a);return true; }
  void remove(String p) { disk.erase(p); }
} SD_MMC;
struct SystemLogs {
  static SystemLogs instance() { return {}; }
  void logWarning(const char*) {}
};
String activityPath="/activities/test.fit", activityMessage;
String companion(String p, String ext) { return p.substr(0,p.rfind('.'))+ext; }
uint32_t uptime, externalSensorMs, uiRevision, activityPoints;
uint32_t millis() { return uptime; }
time_t clockTime(time_t*) { return 1797350000 + uptime/1000; }
void yield() {}
enum { SPORT_RIDE, SPORT_RUN, SPORT_WALK };
int sportMode, bleHR=145, blePower=200, calorieSeconds, hrSamples, hrSum, hrMax,
    hrMin, footCadSamples, footCadSum, footCadMax, bikeCadSamples, bikeCadSum,
    bikeCadMax, powerSamples, powerSum;
float calorieEstimate, bikeTotalCycles;
bool altHadValid=true, bleHRReady=true, blePowerReady=true, bleCadReady=true;
bool isFootSport() { return sportMode != SPORT_RIDE; }
bool altitudeAvailable() { return true; }
bool gradeAvailableForRecord() { return true; }
bool speedAvailable() { return true; }
struct { bool cadencePhysical; } sensors;
struct { bool isReady() { return true; } } imu;
struct {
  int stepCount,stepCadenceSpm,cadenceRpm=85,maxPowerW;
  float strideLengthM,distanceKm,altM,speedKmh=24,avgSpeedKmh,maxSpeedKmh,gradePercent,
        elevationGainM,elevationLossM;
  uint32_t elapsedSec;
} ride;
#ifdef _WIN32
#define localtime_r(t,r) localtime_s(r,t)
#define gmtime_r(t,r) gmtime_s(r,t)
#endif
#define constrain(x,l,h) (((x)<(l))?(l):((x)>(h)?(h):(x)))
#define time clockTime
#define isEmpty empty
#define endsWith ends_with
#include "../firmware/src/activity_fit.h"
#include "../firmware/src/activity_recovery.h"

int main() {
  activityFile=SD_MMC.open(activityPath,FILE_WRITE);
  gpxFile=SD_MMC.open("/activities/test.gpx",FILE_WRITE);
  samplesFile=SD_MMC.open("/activities/test.csv",FILE_WRITE);
  gpxFile.print("<gpx><trk><trkseg>");
  fitBegin();
  checkpointStart();
  for (int s=1;s<=11;s++) {
    uptime=s*1000;
    ride.elapsedSec=s;
    ride.distanceKm=s*0.006f;
    fitPoint(22.5,88.4);
    samplesFile.print("sample\n");
    if (s==6) {
      failJournalOpen=true;
      checkpointSample();
      assert(journalFault && !recorderFault && checkpointSeq==1);
      failJournalOpen=false;
      checkpointSample(true);
      assert(!journalFault && checkpointSeq==2);
    } else checkpointSample();
  }
  assert(!recorderFault && !journalFault && checkpointSeq==3);
  auto& journal=disk["/activities/test.journal"];
  assert(journal.size()==3*sizeof(RideCommit));
  journal.back()^=1; // damaged latest checkpoint
  journal.push_back(0); // torn next checkpoint
  Bytes prefix=disk[activityPath];
  recoverCheckpoints();
  assert(prefix==disk[activityPath]);
  assert(disk["/activities/test-recovered.csv"].size()==6*7);
  assert(fitFinish());
  for (String key : {activityPath, String("/activities/test-recovered.fit")}) {
    auto& data=disk[key];
    uint32_t size;
    assert(data.size()>16);
    memcpy(&size,data.data()+4,4);
    assert(size+16==data.size());
    uint16_t crc=0;
    for (auto byte : data) crc=fitCRC(crc,byte);
    assert(!crc);
    printf("%s: %zu bytes, CRC OK\n",key.c_str(),data.size());
    auto f=fopen(key.substr(12).c_str(),"wb");
    assert(f);
    fwrite(data.data(),1,data.size(),f);
    fclose(f);
  }
}
