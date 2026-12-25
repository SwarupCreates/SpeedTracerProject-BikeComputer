#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <vector>
#include "../firmware/src/stitcher_core.h"

using namespace speedtracer;

static bool vecWrite(void* ctx, const uint8_t* data, size_t len) {
  auto* v = static_cast<std::vector<uint8_t>*>(ctx);
  v->insert(v->end(), data, data + len);
  return true;
}

static void testSuggestedStitchDetection() {
  // Real-world inspired 2026-12-25 rides (32.61 km + 34.62 km, 34m gap) + older walk
  StitchCandidate items[] = {
    {0, 0, 1798167534UL, 1798175448UL, 7667UL, 34.62f}, // Ride 2 (newest)
    {1, 1, 1798165000UL, 1798166000UL, 1000UL,  1.20f}, // Walk between rides (different sport)
    {2, 0, 1798155446UL, 1798164216UL, 6516UL, 32.61f}, // Ride 1
    {3, 0, 1798000000UL, 1798003600UL, 3600UL, 15.00f}, // Old ride (days earlier)
  };
  StitchSuggestion s = findSuggestedStitchGroup(items, 4);
  assert(s.valid);
  assert(s.sport == 0);
  assert(s.origIndices.size() == 2);
  assert(s.origIndices[0] == 2); // chronological: Ride 1 first
  assert(s.origIndices[1] == 0); // Ride 2 second
  assert(s.gapSec == (1798167534UL - 1798164216UL));
  assert(std::fabs(s.totalDistKm - 67.23f) < 0.01f);

  // Gap > 2h must NOT suggest
  StitchCandidate farItems[] = {
    {0, 0, 1798100000UL, 1798103600UL, 3600UL, 20.0f},
    {1, 0, 1798115000UL, 1798118600UL, 3600UL, 22.0f},
  };
  StitchSuggestion sFar = findSuggestedStitchGroup(farItems, 2);
  assert(!sFar.valid);

  // 3-ride chain within 2h gaps
  StitchCandidate chain[] = {
    {0, 0, 1798100000UL, 1798101000UL, 1000UL, 10.0f},
    {1, 0, 1798102000UL, 1798103000UL, 1000UL, 12.0f},
    {2, 0, 1798104000UL, 1798105000UL, 1000UL, 14.0f},
  };
  StitchSuggestion sChain = findSuggestedStitchGroup(chain, 3);
  assert(sChain.valid);
  assert(sChain.origIndices.size() == 3);
  assert(sChain.origIndices[0] == 0 && sChain.origIndices[1] == 1 && sChain.origIndices[2] == 2);
  assert(std::fabs(sChain.totalDistKm - 36.0f) < 0.01f);
  assert(sChain.gapSec == 1000UL);
}

static void testFitStitchOffsetAndCrc() {
  std::vector<uint8_t> buf;
  StitchFitWriter w;
  w.writeFn = vecWrite;
  w.ctx = &buf;

  uint32_t t0 = 1167089846UL;
  w.begin(t0);

  uint32_t lastOutTs = 0;
  uint32_t distOff = 0, cycOff = 0;
  uint16_t calOff = 0;

  StitchFitAgg lap1, lap2, total;
  lap1.reset(2); lap2.reset(2); total.reset(2);

  // Segment 1: 2 records (10 km, HR 140 & 150, invalid power on rec 1)
  w.writeEvent(t0, 0);
  StitchFitRecord r1; r1.timestamp = t0; r1.distanceCm = 500000; r1.heartRate = 140; r1.cadence = 70; r1.totalCycles = 100; r1.calories = 200; r1.speedMmS = 7000; r1.enhancedSpeedMmS = 7000;
  offsetFitRecord(r1, lastOutTs, distOff, cycOff, calOff);
  w.writeRecord(r1); lap1.addRecord(r1);

  StitchFitRecord r2; r2.timestamp = t0 + 10; r2.distanceCm = 1000000; r2.heartRate = 150; r2.cadence = 80; r2.powerW = 120; r2.totalCycles = 250; r2.calories = 400; r2.speedMmS = 8000; r2.enhancedSpeedMmS = 8000;
  offsetFitRecord(r2, lastOutTs, distOff, cycOff, calOff);
  w.writeRecord(r2); lap1.addRecord(r2);
  w.writeEvent(lap1.lastTs, 1);

  total.mergeFrom(lap1, true);
  distOff = lap1.maxDistCm; cycOff = lap1.maxCycles; calOff = lap1.maxCal;

  // Segment 2: 2 records with overlapping timestamp (t0 + 5 -> clamped monotonic!)
  StitchFitRecord r3; r3.timestamp = t0 + 5; r3.distanceCm = 300000; r3.heartRate = 130; r3.cadence = 75; r3.powerW = 100; r3.totalCycles = 120; r3.calories = 150; r3.speedMmS = 6000; r3.enhancedSpeedMmS = 6000;
  offsetFitRecord(r3, lastOutTs, distOff, cycOff, calOff);
  assert(r3.timestamp == t0 + 11); // monotonic clamp!
  assert(r3.distanceCm == 1300000);
  assert(r3.totalCycles == 370);
  assert(r3.calories == 550);
  w.writeEvent(r3.timestamp, 0);
  w.writeRecord(r3); lap2.addRecord(r3);

  StitchFitRecord r4; r4.timestamp = t0 + 20; r4.distanceCm = 600000; r4.heartRate = 0xFF; r4.cadence = 0xFF; r4.powerW = 0xFFFF; r4.totalCycles = 0xFFFFFFFF; r4.calories = 0xFFFF;
  offsetFitRecord(r4, lastOutTs, distOff, cycOff, calOff);
  assert(r4.heartRate == 0xFF && r4.cadence == 0xFF && r4.powerW == 0xFFFF);
  assert(r4.totalCycles == 0xFFFFFFFF && r4.calories == 0xFFFF); // invalid sentinels preserved!
  assert(r4.distanceCm == 1600000);
  w.writeRecord(r4); lap2.addRecord(r4);

  total.mergeFrom(lap2, true);
  // Lap 2 relative totals subtract offsets
  assert(lap2.maxDistCm - distOff == 600000);
  assert(lap2.maxCycles - cycOff == 120);
  assert(lap2.maxCal - calOff == 150);

  // Merged session totals & weighted averages
  assert(total.maxDistCm == 1600000);
  assert(total.maxCycles == 370);
  assert(total.maxCal == 550);
  assert(total.hrCount == 3 && (total.hrSum / total.hrCount) == 140);
  assert(total.pwrCount == 2 && (total.pwrSum / total.pwrCount) == 110);

  w.writeEvent(total.lastTs, 4);
  w.writeSummary(false, lap1, 10000, 2);
  w.writeSummary(false, lap2, 10000, 2);
  w.writeSummary(true, total, 20000, 2);
  w.writeActivityFooter(total.lastTs, 20000, total.lastTs);
  w.writeBodyCrc();

  uint8_t h[14];
  w.buildHeader(h);
  uint32_t bodyOnly = (uint32_t)(buf.size() - 16);
  writeU32Le(h + 4, bodyOnly);
  writeU16Le(h + 12, stitchFitCrcBuf(h, 12, 0));
  std::copy(h, h + 14, buf.begin());

  // Validate header CRC and body CRC independently
  uint16_t calcHcrc = stitchFitCrcBuf(buf.data(), 12, 0);
  uint16_t storedHcrc = readU16Le(buf.data() + 12);
  assert(calcHcrc == storedHcrc);
  uint16_t calcBcrc = stitchFitCrcBuf(buf.data() + 14, bodyOnly, 0);
  uint16_t storedBcrc = readU16Le(buf.data() + buf.size() - 2);
  assert(calcBcrc == storedBcrc);
  assert(readU32Le(buf.data() + 4) == bodyOnly);
}

int main() {
  testSuggestedStitchDetection();
  testFitStitchOffsetAndCrc();
  std::printf("PASS: test_stitcher_core\n");
  return 0;
}
