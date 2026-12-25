#pragma once
// Pure C++ stitching core (no Arduino/ESP dependencies) so FIT/CSV/summary math
// and auto-suggestion logic can be unit-tested on the host.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace speedtracer {

static constexpr uint32_t kStitchFitEpochOffset = 631065600UL;
static constexpr uint32_t kDefaultMaxStitchGapSec = 7200UL; // 2 hours
static constexpr int32_t  kMaxNegativeOverlapSec = 60;      // tolerate minor RTC/recovery overlap

inline uint16_t stitchFitCrcStep(uint16_t c, uint8_t b) {
  c ^= b;
  for (int i = 0; i < 8; ++i) c = (c & 1U) ? (uint16_t)((c >> 1) ^ 0xA001U) : (uint16_t)(c >> 1);
  return c;
}

inline uint16_t stitchFitCrcBuf(const uint8_t* data, size_t len, uint16_t seed = 0) {
  uint16_t c = seed;
  for (size_t i = 0; i < len; ++i) c = stitchFitCrcStep(c, data[i]);
  return c;
}

inline uint16_t readU16Le(const uint8_t* p) {
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

inline uint16_t readU16Be(const uint8_t* p) {
  return ((uint16_t)p[0] << 8) | (uint16_t)p[1];
}

inline uint32_t readU32Le(const uint8_t* p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

inline uint32_t readU32Be(const uint8_t* p) {
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

inline void writeU16Le(uint8_t* p, uint16_t v) {
  p[0] = (uint8_t)(v & 0xFFU);
  p[1] = (uint8_t)((v >> 8) & 0xFFU);
}

inline void writeU32Le(uint8_t* p, uint32_t v) {
  p[0] = (uint8_t)(v & 0xFFU);
  p[1] = (uint8_t)((v >> 8) & 0xFFU);
  p[2] = (uint8_t)((v >> 16) & 0xFFU);
  p[3] = (uint8_t)((v >> 24) & 0xFFU);
}

struct StitchCandidate {
  int origIndex = -1;
  uint8_t sport = 0;       // 0=RIDE, 1=WALK, 2=RUN (matches firmware enum)
  uint32_t startEpoch = 0; // Unix epoch seconds
  uint32_t endEpoch = 0;   // Unix epoch seconds
  uint32_t elapsedSec = 0; // Moving/timer seconds
  float distanceKm = 0.0f;
};

struct StitchSuggestion {
  bool valid = false;
  uint8_t sport = 0;
  uint32_t gapSec = 0;       // Maximum gap between consecutive rides in suggested group
  float totalDistKm = 0.0f;
  std::vector<int> origIndices; // Chronological order (oldest -> newest)
};

// Finds the most recent contiguous chronological group of 2+ same-sport activities
// whose consecutive gaps are within [-kMaxNegativeOverlapSec, maxGapSec].
inline StitchSuggestion findSuggestedStitchGroup(const StitchCandidate* items,
                                                 int count,
                                                 uint32_t maxGapSec = kDefaultMaxStitchGapSec) {
  StitchSuggestion best;
  if (!items || count < 2) return best;

  std::vector<StitchCandidate> sorted;
  sorted.reserve(count);
  for (int i = 0; i < count; ++i) {
    if (items[i].startEpoch > 946684800UL) {
      StitchCandidate c = items[i];
      if (c.endEpoch < c.startEpoch) c.endEpoch = c.startEpoch + c.elapsedSec;
      sorted.push_back(c);
    }
  }
  if ((int)sorted.size() < 2) return best;

  std::sort(sorted.begin(), sorted.end(), [](const StitchCandidate& a, const StitchCandidate& b) {
    if (a.startEpoch != b.startEpoch) return a.startEpoch < b.startEpoch;
    return a.endEpoch < b.endEpoch;
  });

  // Walk backwards from most recent ride to find the freshest stitchable pair/chain of the same sport.
  for (int endIdx = (int)sorted.size() - 1; endIdx >= 1; --endIdx) {
    const uint8_t sport = sorted[endIdx].sport;
    std::vector<int> chain;
    chain.push_back(endIdx);
    uint32_t maxGap = 0;

    int cur = endIdx;
    for (int prev = endIdx - 1; prev >= 0; --prev) {
      if (sorted[prev].sport != sport) continue;
      int64_t gap = (int64_t)sorted[cur].startEpoch - (int64_t)sorted[prev].endEpoch;
      if (gap >= -kMaxNegativeOverlapSec && gap <= (int64_t)maxGapSec) {
        if (gap > (int64_t)maxGap) maxGap = (uint32_t)gap;
        chain.push_back(prev);
        cur = prev;
      } else if (gap > (int64_t)maxGapSec) {
        break;
      }
    }

    if (chain.size() >= 2) {
      std::reverse(chain.begin(), chain.end());
      best.valid = true;
      best.sport = sport;
      best.gapSec = maxGap;
      best.totalDistKm = 0.0f;
      best.origIndices.clear();
      for (int idx : chain) {
        best.origIndices.push_back(sorted[idx].origIndex);
        best.totalDistKm += (sorted[idx].distanceKm > 0.0f) ? sorted[idx].distanceKm : 0.0f;
      }
      return best;
    }
  }
  return best;
}

// Decoded FIT record (matches SpeedTracer global msg 20 fields).
struct StitchFitRecord {
  uint32_t timestamp = 0xFFFFFFFFUL;
  int32_t  lat = 0x7FFFFFFF;
  int32_t  lon = 0x7FFFFFFF;
  uint16_t altitude = 0xFFFFU;
  uint8_t  heartRate = 0xFFU;
  uint8_t  cadence = 0xFFU;
  uint32_t distanceCm = 0xFFFFFFFFUL;
  uint16_t speedMmS = 0xFFFFU;
  uint16_t powerW = 0xFFFFU;
  int16_t  gradePct100 = 0x7FFF;
  uint32_t totalCycles = 0xFFFFFFFFUL;
  uint16_t calories = 0xFFFFU;
  uint8_t  fracCadence = 0xFFU;
  uint32_t enhancedSpeedMmS = 0xFFFFFFFFUL;
  uint32_t enhancedAlt = 0xFFFFFFFFUL;
  uint16_t stepLength = 0xFFFFU;
};

struct StitchFitFieldDef {
  uint8_t num = 0;
  uint8_t size = 0;
  uint8_t baseType = 0;
};

struct StitchFitLocalDef {
  bool valid = false;
  bool bigEndian = false;
  uint16_t globalMsg = 0;
  uint8_t numFields = 0;
  uint16_t dataSize = 0;
  StitchFitFieldDef fields[32];
};

struct StitchFitAgg {
  uint32_t firstTs = 0;
  uint32_t lastTs = 0;
  uint32_t maxDistCm = 0;
  uint32_t maxCycles = 0;
  uint16_t maxCal = 0;
  uint32_t recordCount = 0;

  double   spdSumMmS = 0.0;
  uint32_t spdCount = 0;
  uint32_t maxSpdMmS = 0;

  uint64_t hrSum = 0;
  uint32_t hrCount = 0;
  uint8_t  hrMax = 0;
  uint8_t  hrMin = 255;

  double   cadSum = 0.0; // includes fracCadence / 128.0
  uint32_t cadCount = 0;
  float    cadMax = 0.0f;

  uint64_t pwrSum = 0;
  uint32_t pwrCount = 0;
  uint16_t pwrMax = 0;

  bool     hasAlt = false;
  bool     elevInit = false;
  float    elevMin = 0.0f;
  float    elevMax = 0.0f;
  float    descMin = 0.0f;
  float    descMax = 0.0f;
  double   ascentM = 0.0;
  double   descentM = 0.0;

  uint8_t  fitSport = 2; // 2=cycling, 11=walking, 1=running

  void reset(uint8_t sportCode = 2) {
    *this = StitchFitAgg{};
    fitSport = sportCode;
  }

  void addRecord(const StitchFitRecord& r) {
    if (r.timestamp != 0xFFFFFFFFUL) {
      if (recordCount == 0 || r.timestamp < firstTs) firstTs = r.timestamp;
      if (r.timestamp > lastTs) lastTs = r.timestamp;
    }
    recordCount++;
    if (r.distanceCm != 0xFFFFFFFFUL && r.distanceCm > maxDistCm) maxDistCm = r.distanceCm;
    if (r.totalCycles != 0xFFFFFFFFUL && r.totalCycles > maxCycles) maxCycles = r.totalCycles;
    if (r.calories != 0xFFFFU && r.calories > maxCal) maxCal = r.calories;

    uint32_t spd = (r.enhancedSpeedMmS != 0xFFFFFFFFUL) ? r.enhancedSpeedMmS : (r.speedMmS != 0xFFFFU ? r.speedMmS : 0xFFFFFFFFUL);
    if (spd != 0xFFFFFFFFUL) {
      spdSumMmS += (double)spd;
      spdCount++;
      if (spd > maxSpdMmS) maxSpdMmS = spd;
    }
    if (r.heartRate > 0 && r.heartRate < 255) {
      hrSum += r.heartRate;
      hrCount++;
      if (r.heartRate > hrMax) hrMax = r.heartRate;
      if (r.heartRate < hrMin) hrMin = r.heartRate;
    }
    if (r.cadence < 255) {
      float c = (float)r.cadence + ((r.fracCadence < 255) ? ((float)r.fracCadence / 128.0f) : 0.0f);
      cadSum += c;
      cadCount++;
      if (c > cadMax) cadMax = c;
    }
    if (r.powerW < 65535) {
      pwrSum += r.powerW;
      pwrCount++;
      if (r.powerW > pwrMax) pwrMax = r.powerW;
    }
    uint32_t rawAlt = (r.enhancedAlt != 0xFFFFFFFFUL) ? r.enhancedAlt : (r.altitude != 0xFFFFU ? r.altitude : 0xFFFFFFFFUL);
    if (rawAlt != 0xFFFFFFFFUL) {
      float altM = (float)rawAlt * 0.2f - 500.0f;
      if (altM > -100.0f) {
        hasAlt = true;
        // Symmetric 2.5m climb/descent hysteresis matching firmware.cpp
        if (!elevInit) {
          elevMin = elevMax = descMin = descMax = altM;
          elevInit = true;
        } else {
          if (altM < elevMin) {
            elevMin = elevMax = altM;
          } else if (altM > elevMax) {
            if (altM - elevMin >= 2.5f) {
              ascentM += (altM - elevMin);
              elevMin = elevMax = altM;
            } else {
              elevMax = altM;
            }
          } else if (elevMax - altM >= 2.0f) {
            elevMin = elevMax = altM;
          }

          if (altM > descMax) {
            descMax = descMin = altM;
          } else if (altM < descMin) {
            if (descMax - altM >= 2.5f) {
              descentM += (descMax - altM);
              descMax = descMin = altM;
            } else {
              descMin = altM;
            }
          } else if (altM - descMin >= 2.0f) {
            descMax = descMin = altM;
          }
        }
      }
    }
  }

  void mergeFrom(const StitchFitAgg& o, bool resetAltAnchor = true) {
    if (o.recordCount == 0) return;
    if (recordCount == 0 || (o.firstTs > 0 && (firstTs == 0 || o.firstTs < firstTs))) firstTs = o.firstTs;
    if (o.lastTs > lastTs) lastTs = o.lastTs;
    recordCount += o.recordCount;
    if (o.maxDistCm > maxDistCm) maxDistCm = o.maxDistCm;
    if (o.maxCycles > maxCycles) maxCycles = o.maxCycles;
    if (o.maxCal > maxCal) maxCal = o.maxCal;
    spdSumMmS += o.spdSumMmS;
    spdCount += o.spdCount;
    if (o.maxSpdMmS > maxSpdMmS) maxSpdMmS = o.maxSpdMmS;
    hrSum += o.hrSum;
    hrCount += o.hrCount;
    if (o.hrMax > hrMax) hrMax = o.hrMax;
    if (o.hrMin < hrMin) hrMin = o.hrMin;
    cadSum += o.cadSum;
    cadCount += o.cadCount;
    if (o.cadMax > cadMax) cadMax = o.cadMax;
    pwrSum += o.pwrSum;
    pwrCount += o.pwrCount;
    if (o.pwrMax > pwrMax) pwrMax = o.pwrMax;
    if (o.hasAlt) {
      hasAlt = true;
      ascentM += o.ascentM;
      descentM += o.descentM;
      if (resetAltAnchor) {
        elevInit = false; // re-anchor cleanly at start of next stitched segment
      }
    }
  }
};

// Reads 1/2/4-byte unsigned value according to field size and endianness.
inline uint32_t readFitFieldU(const uint8_t* p, uint8_t size, bool be) {
  if (size == 1) return p[0];
  if (size == 2) return be ? readU16Be(p) : readU16Le(p);
  if (size == 4) return be ? readU32Be(p) : readU32Le(p);
  return 0xFFFFFFFFUL;
}

inline void decodeFitRecord(const StitchFitLocalDef& def, const uint8_t* payload, StitchFitRecord& out) {
  out = StitchFitRecord{};
  uint16_t off = 0;
  for (uint8_t i = 0; i < def.numFields; ++i) {
    const auto& f = def.fields[i];
    const uint8_t* p = payload + off;
    uint32_t u = readFitFieldU(p, f.size, def.bigEndian);
    switch (f.num) {
      case 253: if (f.size == 4) out.timestamp = u; break;
      case 0:   if (f.size == 4) out.lat = (int32_t)u; break;
      case 1:   if (f.size == 4) out.lon = (int32_t)u; break;
      case 2:   if (f.size == 2) out.altitude = (uint16_t)u; break;
      case 3:   if (f.size == 1) out.heartRate = (uint8_t)u; break;
      case 4:   if (f.size == 1) out.cadence = (uint8_t)u; break;
      case 5:   if (f.size == 4) out.distanceCm = u; break;
      case 6:   if (f.size == 2) out.speedMmS = (uint16_t)u; break;
      case 7:   if (f.size == 2) out.powerW = (uint16_t)u; break;
      case 9:   if (f.size == 2) out.gradePct100 = (int16_t)(uint16_t)u; break;
      case 19:  if (f.size == 4) out.totalCycles = u; break;
      case 33:  if (f.size == 2) out.calories = (uint16_t)u; break;
      case 53:  if (f.size == 1) out.fracCadence = (uint8_t)u; break;
      case 73:  if (f.size == 4) out.enhancedSpeedMmS = u; break;
      case 78:  if (f.size == 4) out.enhancedAlt = u; break;
      case 85:  if (f.size == 2) out.stepLength = (uint16_t)u; break;
      default:  break;
    }
    off += f.size;
  }
}

// Pure byte-stream callback FIT writer helpers (reusable on host tests and ESP32 SD_MMC).
struct StitchFitWriter {
  bool (*writeFn)(void* ctx, const uint8_t* data, size_t len) = nullptr;
  void* ctx = nullptr;
  uint32_t bytesWritten = 0; // total including 14-byte header
  uint16_t bodyCrc = 0;
  bool failed = false;

  void writeRaw(const uint8_t* data, size_t len) {
    if (failed) return;
    if (!writeFn || !writeFn(ctx, data, len)) { failed = true; return; }
    bytesWritten += (uint32_t)len;
  }

  void writeBody(const uint8_t* data, size_t len) {
    if (failed) return;
    bodyCrc = stitchFitCrcBuf(data, len, bodyCrc);
    writeRaw(data, len);
  }

  void writeU(uint32_t v, int n) {
    uint8_t b[4] = {0, 0, 0, 0};
    for (int i = 0; i < n; ++i) b[i] = (uint8_t)((v >> (8 * i)) & 0xFFU);
    writeBody(b, (size_t)n);
  }

  void writeDef(uint8_t local, uint16_t global, const StitchFitFieldDef* fields, uint8_t count) {
    writeU(0x40U | (local & 0x0FU), 1);
    writeU(0, 1);
    writeU(0, 1);
    writeU(global, 2);
    writeU(count, 1);
    for (uint8_t i = 0; i < count; ++i) {
      writeU(fields[i].num, 1);
      writeU(fields[i].size, 1);
      writeU(fields[i].baseType, 1);
    }
  }

  void begin(uint32_t startFitTs) {
    bytesWritten = 0;
    bodyCrc = 0;
    failed = false;
    uint8_t header[14] = {14, 0x10, 0xD0, 0x07, 0, 0, 0, 0, '.', 'F', 'I', 'T', 0, 0};
    writeRaw(header, 14);

    // Local 0: file_id (global 0)
    static const StitchFitFieldDef fFileId[] = {{0, 1, 0}, {1, 2, 0x84}, {2, 2, 0x84}, {4, 4, 0x86}};
    writeDef(0, 0, fFileId, 4);
    writeU(0, 1); writeU(4, 1); writeU(255, 2); writeU(0, 2); writeU(startFitTs, 4);

    // Local 1: record (global 20) — exact SpeedTracer layout
    static const StitchFitFieldDef fRec[] = {
      {253, 4, 0x86}, {0, 4, 0x85}, {1, 4, 0x85}, {2, 2, 0x84}, {3, 1, 0x02}, {4, 1, 0x02},
      {5, 4, 0x86}, {6, 2, 0x84}, {7, 2, 0x84}, {9, 2, 0x83}, {19, 4, 0x86}, {33, 2, 0x84},
      {53, 1, 0x02}, {73, 4, 0x86}, {78, 4, 0x86}, {85, 2, 0x84}
    };
    writeDef(1, 20, fRec, 16);

    // Local 4: event (global 21)
    static const StitchFitFieldDef fEvt[] = {{253, 4, 0x86}, {0, 1, 0}, {1, 1, 0}};
    writeDef(4, 21, fEvt, 3);
  }

  void writeEvent(uint32_t ts, uint8_t eventType) {
    writeU(4, 1);
    writeU(ts, 4);
    writeU(0, 1);         // timer event
    writeU(eventType, 1); // 0=start, 4=stop_all
  }

  void writeRecord(const StitchFitRecord& r) {
    writeU(1, 1);
    writeU(r.timestamp, 4);
    writeU((uint32_t)r.lat, 4);
    writeU((uint32_t)r.lon, 4);
    writeU(r.altitude, 2);
    writeU(r.heartRate, 1);
    writeU(r.cadence, 1);
    writeU(r.distanceCm, 4);
    writeU(r.speedMmS, 2);
    writeU(r.powerW, 2);
    writeU((uint16_t)r.gradePct100, 2);
    writeU(r.totalCycles, 4);
    writeU(r.calories, 2);
    writeU(r.fracCadence, 1);
    writeU(r.enhancedSpeedMmS, 4);
    writeU(r.enhancedAlt, 4);
    writeU(r.stepLength, 2);
  }

  void writeSummary(bool isSession, const StitchFitAgg& a, uint32_t timerMs, uint32_t numLaps = 1) {
    if (isSession) {
      static const StitchFitFieldDef fSess[] = {
        {253, 4, 0x86}, {2, 4, 0x86}, {7, 4, 0x86}, {8, 4, 0x86}, {9, 4, 0x86}, {10, 4, 0x86}, {11, 2, 0x84},
        {14, 2, 0x84}, {15, 2, 0x84}, {16, 1, 0x02}, {17, 1, 0x02}, {18, 1, 0x02}, {19, 1, 0x02},
        {20, 2, 0x84}, {21, 2, 0x84}, {22, 2, 0x84}, {23, 2, 0x84},
        {5, 1, 0x00}, {6, 1, 0x00}, {64, 1, 0x02}, {92, 1, 0x02}, {93, 1, 0x02},
        {124, 4, 0x86}, {125, 4, 0x86}, {25, 2, 0x84}, {26, 2, 0x84}
      };
      writeDef(2, 18, fSess, 26);
    } else {
      static const StitchFitFieldDef fLap[] = {
        {253, 4, 0x86}, {2, 4, 0x86}, {7, 4, 0x86}, {8, 4, 0x86}, {9, 4, 0x86}, {10, 4, 0x86}, {11, 2, 0x84},
        {13, 2, 0x84}, {14, 2, 0x84}, {15, 1, 0x02}, {16, 1, 0x02}, {17, 1, 0x02}, {18, 1, 0x02},
        {19, 2, 0x84}, {20, 2, 0x84}, {21, 2, 0x84}, {22, 2, 0x84},
        {25, 1, 0x00}, {39, 1, 0x00}, {63, 1, 0x02}, {80, 1, 0x02}, {81, 1, 0x02},
        {110, 4, 0x86}, {111, 4, 0x86}
      };
      writeDef(2, 19, fLap, 24);
    }

    uint32_t elapsedMs = (a.lastTs > a.firstTs) ? (a.lastTs - a.firstTs) * 1000UL : timerMs;
    uint32_t avgSpdRaw = (a.spdCount > 0) ? (uint32_t)std::llround(a.spdSumMmS / (double)a.spdCount) : 0xFFFFFFFFUL;
    uint32_t maxSpdRaw = (a.spdCount > 0) ? a.maxSpdMmS : 0xFFFFFFFFUL;
    uint8_t avgHr = (a.hrCount > 0) ? (uint8_t)(a.hrSum / a.hrCount) : 0xFFU;
    uint8_t maxHr = (a.hrCount > 0) ? a.hrMax : 0xFFU;
    uint8_t minHr = (a.hrCount > 0 && a.hrMin < 255) ? a.hrMin : 0xFFU;

    uint8_t avgCad = 0xFFU, maxCad = 0xFFU, avgFrac = 0xFFU, maxFrac = 0xFFU;
    if (a.cadCount > 0) {
      double ac = a.cadSum / (double)a.cadCount;
      avgCad = (uint8_t)std::min(254.0, std::floor(ac));
      avgFrac = (uint8_t)std::min(127.0, std::round((ac - (double)avgCad) * 128.0));
      maxCad = (uint8_t)std::min(254.0f, std::floor(a.cadMax));
      maxFrac = (uint8_t)std::min(127.0f, std::round((a.cadMax - (float)maxCad) * 128.0f));
    }

    uint16_t avgPwr = (a.pwrCount > 0) ? (uint16_t)(a.pwrSum / a.pwrCount) : 0xFFFFU;
    uint16_t maxPwr = (a.pwrCount > 0) ? a.pwrMax : 0xFFFFU;
    uint16_t ascent = a.hasAlt ? (uint16_t)std::min(65534L, (long)std::lround(a.ascentM)) : 0xFFFFU;
    uint16_t descent = a.hasAlt ? (uint16_t)std::min(65534L, (long)std::lround(a.descentM)) : 0xFFFFU;
    uint32_t totalCycles = (a.maxCycles > 0) ? a.maxCycles : 0xFFFFFFFFUL;
    uint16_t totalCal = (a.maxCal > 0) ? a.maxCal : 0xFFFFU;

    writeU(2, 1);
    writeU(a.lastTs, 4);
    writeU(a.firstTs, 4);
    writeU(elapsedMs, 4);
    writeU(timerMs, 4);
    writeU(a.maxDistCm, 4);
    writeU(totalCycles, 4);
    writeU(totalCal, 2);
    writeU(avgSpdRaw == 0xFFFFFFFFUL ? 0xFFFFU : (uint16_t)std::min(avgSpdRaw, (uint32_t)65534U), 2);
    writeU(maxSpdRaw == 0xFFFFFFFFUL ? 0xFFFFU : (uint16_t)std::min(maxSpdRaw, (uint32_t)65534U), 2);
    writeU(avgHr, 1);
    writeU(maxHr, 1);
    writeU(avgCad, 1);
    writeU(maxCad, 1);
    writeU(avgPwr, 2);
    writeU(maxPwr, 2);
    writeU(ascent, 2);
    writeU(descent, 2);
    writeU(a.fitSport, 1);
    writeU(0, 1); // sub_sport generic
    writeU(minHr, 1);
    writeU(avgFrac, 1);
    writeU(maxFrac, 1);
    writeU(avgSpdRaw, 4);
    writeU(maxSpdRaw, 4);
    if (isSession) {
      writeU(0, 2);
      writeU((uint16_t)numLaps, 2);
    }
  }

  void writeActivityFooter(uint32_t endTs, uint32_t totalTimerMs, uint32_t localTs) {
    static const StitchFitFieldDef fAct[] = {
      {253, 4, 0x86}, {0, 4, 0x86}, {1, 2, 0x84}, {2, 1, 0}, {3, 1, 0}, {4, 1, 0}, {5, 4, 0x86}
    };
    writeDef(3, 34, fAct, 7);
    writeU(3, 1);
    writeU(endTs, 4);
    writeU(totalTimerMs, 4);
    writeU(1, 2);
    writeU(0, 1);
    writeU(26, 1);
    writeU(1, 1);
    writeU(localTs, 4);
  }

  void buildHeader(uint8_t outHeader[14]) const {
    uint32_t bodySize = (bytesWritten >= 14) ? (bytesWritten - 14) : 0;
    uint8_t h[14] = {14, 0x10, 0xD0, 0x07, 0, 0, 0, 0, '.', 'F', 'I', 'T', 0, 0};
    writeU32Le(h + 4, bodySize);
    uint16_t hcrc = stitchFitCrcBuf(h, 12, 0);
    writeU16Le(h + 12, hcrc);
    memcpy(outHeader, h, 14);
  }

  void writeBodyCrc() {
    uint8_t tail[2];
    writeU16Le(tail, bodyCrc);
    writeRaw(tail, 2);
  }
};

// Re-indexes a FIT record stream cleanly: applies cumulative distance/cycles/calories
// offsets and enforces strictly monotonic timestamps while preserving invalid sentinels.
inline void offsetFitRecord(StitchFitRecord& r,
                            uint32_t& lastOutTs,
                            uint32_t distOffsetCm,
                            uint32_t cyclesOffset,
                            uint16_t calOffset) {
  if (r.timestamp == 0xFFFFFFFFUL || r.timestamp <= lastOutTs) {
    r.timestamp = (lastOutTs > 0) ? (lastOutTs + 1UL) : r.timestamp;
  }
  if (r.timestamp != 0xFFFFFFFFUL) lastOutTs = r.timestamp;

  if (r.distanceCm != 0xFFFFFFFFUL) {
    r.distanceCm += distOffsetCm;
  }
  if (r.totalCycles != 0xFFFFFFFFUL) {
    r.totalCycles += cyclesOffset;
  }
  if (r.calories != 0xFFFFU) {
    uint32_t sum = (uint32_t)r.calories + (uint32_t)calOffset;
    r.calories = (uint16_t)std::min(sum, (uint32_t)65534U);
  }
}

} // namespace speedtracer
