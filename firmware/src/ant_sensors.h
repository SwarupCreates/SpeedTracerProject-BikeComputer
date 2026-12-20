#pragma once
#include <Arduino.h>
#include "ant_node.h"
#include "antplus_profiles.h"

enum AntCatKind : uint8_t {
  ANT_CAT_HRM = 0,
  ANT_CAT_SPD = 1,
  ANT_CAT_CAD = 2,
  ANT_CAT_PWR = 3
};

struct AntDiscoveredPeer {
  uint16_t devNum;
  uint8_t  devType;   // Pairing bit stripped (120=HRM, 121=SPDCAD, 122=CAD, 123=SPD, 11=PWR)
  uint8_t  transType;
  int8_t   rssi;
  uint32_t lastSeenMs;
};

struct AntBoundTarget {
  bool     enabled;
  uint16_t devNum;
  uint8_t  devType;
  uint8_t  transType;
};

// Volatile sensor values updated atomically from ANT TDMA task on Core 0
extern volatile int antHR;
extern volatile uint32_t antHRMs;
extern volatile float antSpeed;
extern volatile uint32_t antSpeedMs, antWheelTurns;
extern volatile int antCad;
extern volatile uint32_t antCadMs;
extern volatile int antPower;
extern volatile uint32_t antPowerMs;
extern volatile bool antReady;
extern volatile bool antEnabled;
extern volatile uint32_t antWheelCircumMm;

// Learned / Paired device & HRM beat/debug telemetry
extern volatile uint16_t antHrmDevId;
extern volatile int8_t antHrmRssi;
extern volatile uint8_t antHrmBeatCount;
extern volatile uint16_t antHrmBeatTime;
extern volatile uint32_t antHrmLastBeatMs;
extern volatile uint8_t antHrmMfgId;
extern volatile uint32_t antHrmPagesRx;
extern volatile uint16_t antSpdDevId;
extern volatile int8_t antSpdRssi;
extern volatile uint16_t antCadDevId;
extern volatile int8_t antCadRssi;
extern volatile uint16_t antPowerDevId;
extern volatile int8_t antPowerRssi;
extern volatile int8_t antHrmBatPct, antSpdBatPct, antCadBatPct, antPowerBatPct;
extern volatile uint8_t antHrmBatStatus, antSpdBatStatus, antCadBatStatus, antPowerBatStatus;
extern volatile float antHrmBatV, antSpdBatV, antCadBatV, antPowerBatV;
extern volatile uint32_t antSpdPagesRx, antCadPagesRx, antPowerPagesRx;
extern volatile uint8_t antHrmHwVer, antHrmSwVer, antHrmModel;

void antSensorsLoadBindings();
void antSensorsBegin();
void antSensorsStop();
void antSensorsUpdate();
void antSearchAll();
void antSearchHrm();
void antSetDiscoveryFilter(int cat /* 0=off, 1..4=HRM/SPD/CAD/PWR */);
void antClearDiscovery();
void antBindSensor(int cat /* 1..4 */, uint16_t devNum, uint8_t devType, uint8_t transType);
void antUnbindSensor(int cat /* 1..4 */);
bool antGetBoundTarget(int cat /* 1..4 */, AntBoundTarget* out);
int  antGetDiscovered(int cat /* 1..4 */, AntDiscoveredPeer* out, int maxOut);
int  antConnectedCount();
String antGetResetTraceSummary(bool watchdog);
String antGetDebugSummary();
