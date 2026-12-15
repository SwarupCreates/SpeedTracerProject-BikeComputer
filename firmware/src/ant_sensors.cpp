#include "ant_sensors.h"
#include <esp_log.h>

volatile int antHR = 0;
volatile uint32_t antHRMs = 0;
volatile float antSpeed = 0.0f;
volatile uint32_t antSpeedMs = 0;
volatile int antCad = 0;
volatile uint32_t antCadMs = 0;
volatile int antPower = 0;
volatile uint32_t antPowerMs = 0;
volatile bool antReady = false;
volatile bool antEnabled = false;
volatile uint32_t antWheelCircumMm = 2096;

volatile uint16_t antHrmDevId = 0;
volatile int8_t antHrmRssi = 0;
volatile uint8_t antHrmBeatCount = 0;
volatile uint16_t antHrmBeatTime = 0;
volatile uint32_t antHrmLastBeatMs = 0;
volatile uint8_t antHrmMfgId = 0;
volatile uint32_t antHrmPagesRx = 0;
volatile uint16_t antSpdDevId = 0;
volatile int8_t antSpdRssi = 0;
volatile uint16_t antCadDevId = 0;
volatile int8_t antCadRssi = 0;
volatile uint16_t antPowerDevId = 0;
volatile int8_t antPowerRssi = 0;

static ant_node_t s_antNode;
static uint16_t s_prevCadTime = 0, s_prevCadRev = 0;
static uint16_t s_prevSpdTime = 0, s_prevSpdRev = 0;
static bool s_cadInit = false, s_spdInit = false;
static uint32_t s_lastCadPktMs = 0, s_lastCadNewRevMs = 0;
static uint32_t s_lastSpdPktMs = 0, s_lastSpdNewRevMs = 0;
static uint8_t s_prevHrmBeatCount = 0;
static bool s_hrmBeatInit = false;

static void updateAntCadence(uint16_t cadTime, uint16_t cadRev, uint32_t now) {
    if (s_cadInit && (now - s_lastCadPktMs <= 5000UL)) {
        uint16_t dt = (uint16_t)(cadTime - s_prevCadTime);
        uint16_t drev = (uint16_t)(cadRev - s_prevCadRev);
        if (dt > 0 && drev > 0) {
            uint16_t rpm = antplus_spdcad_rpm(s_prevCadTime, cadTime, s_prevCadRev, cadRev);
            if (rpm <= 250) {
                antCad = (int)rpm;
                s_lastCadNewRevMs = now;
            }
        } else if (s_lastCadNewRevMs == 0 || (now - s_lastCadNewRevMs > 2500UL)) {
            antCad = 0;
        }
    } else {
        s_lastCadNewRevMs = now;
    }
    antCadMs = now;
    s_lastCadPktMs = now;
    s_prevCadTime = cadTime;
    s_prevCadRev = cadRev;
    s_cadInit = true;
}

volatile uint32_t antWheelTurns = 0;
static void updateAntSpeed(uint16_t spdTime, uint16_t spdRev, uint32_t now) {
    uint32_t circMm = antWheelCircumMm;
    if (circMm < 500 || circMm > 3000) circMm = 2096;
    if (s_spdInit && (now - s_lastSpdPktMs <= 5000UL)) {
        uint16_t dt = (uint16_t)(spdTime - s_prevSpdTime);
        uint16_t drev = (uint16_t)(spdRev - s_prevSpdRev);
        if (dt > 0 && drev > 0) {
            uint32_t speed_mm_s = antplus_spdcad_speed_mm_s(s_prevSpdTime, spdTime, s_prevSpdRev, spdRev, circMm);
            float kmh = (float)speed_mm_s * 0.0036f;
            if (kmh <= 150.0f) {
                if (drev <= 500) antWheelTurns += drev;
                antSpeed = kmh;
                s_lastSpdNewRevMs = now;
            }
        } else if (s_lastSpdNewRevMs == 0 || (now - s_lastSpdNewRevMs > 2500UL)) {
            antSpeed = 0.0f;
        }
    } else {
        s_lastSpdNewRevMs = now;
    }
    antSpeedMs = now;
    s_lastSpdPktMs = now;
    s_prevSpdTime = spdTime;
    s_prevSpdRev = spdRev;
    s_spdInit = true;
}

static void on_ant_data(ant_node_t *node, const ant_node_rx_t *rx, const uint8_t page[8], void *user) {
    (void)node;
    (void)user;
    if (!rx || !page) return;
    uint32_t now = millis();

    if (rx->device_type == ANTPLUS_DEVTYPE_HRM) {
        antHrmDevId = rx->device_num;
        antHrmRssi = rx->rssi;
        antHrmPagesRx++;
        antplus_hrm_data_t hr;
        if (antplus_hrm_decode(page, &hr)) {
            if (hr.page_number == 2 && hr.manufacturer_id > 0) {
                antHrmMfgId = hr.manufacturer_id;
            }
            antHrmBeatCount = hr.heart_beat_count;
            antHrmBeatTime = hr.heart_beat_event_time;
            if (!s_hrmBeatInit) {
                s_prevHrmBeatCount = hr.heart_beat_count;
                s_hrmBeatInit = true;
                if (hr.computed_heart_rate > 0) antHrmLastBeatMs = now;
            } else if (hr.heart_beat_count != s_prevHrmBeatCount) {
                s_prevHrmBeatCount = hr.heart_beat_count;
                antHrmLastBeatMs = now;
            }
            if (hr.computed_heart_rate > 0 && hr.computed_heart_rate <= 250) {
                antHR = (int)hr.computed_heart_rate;
                antHRMs = now;
            }
        }
    } else if (rx->device_type == ANTPLUS_DEVTYPE_BIKE_POWER) {
        antPowerDevId = rx->device_num;
        antPowerRssi = rx->rssi;
        antplus_power_data_t pwr;
        if (antplus_power_decode(page, &pwr)) {
            antPower = (int)pwr.instantaneous_power;
            antPowerMs = now;
            if (pwr.instantaneous_cadence != 0xFF) {
                antCad = (int)pwr.instantaneous_cadence;
                antCadMs = now;
                s_lastCadNewRevMs = now;
            }
        }
    } else if (rx->device_type == ANTPLUS_DEVTYPE_BIKE_SPDCAD) {
        antSpdDevId = rx->device_num;
        antSpdRssi = rx->rssi;
        antCadDevId = rx->device_num;
        antCadRssi = rx->rssi;
        antplus_spdcad_data_t sc;
        if (antplus_spdcad_decode(page, &sc)) {
            updateAntCadence(sc.cadence_event_time, sc.cumulative_cadence, now);
            updateAntSpeed(sc.speed_event_time, sc.cumulative_speed, now);
        }
    } else if (rx->device_type == ANTPLUS_DEVTYPE_BIKE_SPEED) {
        antSpdDevId = rx->device_num;
        antSpdRssi = rx->rssi;
        uint16_t spdTime = (uint16_t)page[4] | ((uint16_t)page[5] << 8);
        uint16_t spdRev  = (uint16_t)page[6] | ((uint16_t)page[7] << 8);
        updateAntSpeed(spdTime, spdRev, now);
    } else if (rx->device_type == ANTPLUS_DEVTYPE_BIKE_CADENCE) {
        antCadDevId = rx->device_num;
        antCadRssi = rx->rssi;
        uint16_t cadTime = (uint16_t)page[4] | ((uint16_t)page[5] << 8);
        uint16_t cadRev  = (uint16_t)page[6] | ((uint16_t)page[7] << 8);
        updateAntCadence(cadTime, cadRev, now);
    }
}

void antSensorsBegin() {
    if (antReady || !antEnabled) return;
    ant_node_config_t cfg = {};
    cfg.on_data = on_ant_data;
    cfg.store = &ant_node_store_ram;
    cfg.coexist = true; // Radio coexistence with BLE host/phone connection
    cfg.task_core = 0;  // Pin ANT TDMA protocol engine to Core 0

    ant_espphy_status_t status = ant_node_start(&s_antNode, &cfg);
    if (status == ANT_ESPPHY_OK) {
        antReady = true;
        // Open slave wildcard channels for HRM, Power, Speed/Cadence, Speed-only, Cadence-only
        ant_node_open_antplus_slave(&s_antNode, 0, ANTPLUS_DEVTYPE_HRM, 0, ANTPLUS_PERIOD_HRM);
        ant_node_open_antplus_slave(&s_antNode, 1, ANTPLUS_DEVTYPE_BIKE_POWER, 0, ANTPLUS_PERIOD_BIKE_POWER);
        ant_node_open_antplus_slave(&s_antNode, 2, ANTPLUS_DEVTYPE_BIKE_SPDCAD, 0, ANTPLUS_PERIOD_BIKE_SPDCAD);
        ant_node_open_antplus_slave(&s_antNode, 3, ANTPLUS_DEVTYPE_BIKE_SPEED, 0, 8118);
        ant_node_open_antplus_slave(&s_antNode, 4, ANTPLUS_DEVTYPE_BIKE_CADENCE, 0, 8102);
        Serial.println("ANT+: Node started on Core 0 with 5 wildcard channels (HRM, Power, Spd/Cad, Spd, Cad)");
    } else {
        Serial.printf("ANT+: Node start deferred/failed with code %d\n", (int)status);
    }
}

void antSensorsStop() {
    if (!antReady) return;
    antReady = false;
    ant_node_stop(&s_antNode);
    s_cadInit = false;
    s_spdInit = false;
    s_hrmBeatInit = false;
}

void antSensorsUpdate() {
    // Timeout stale readings after 4 seconds
    uint32_t now = millis();
    if (antHRMs && (now - antHRMs > 4000)) { antHR = 0; antHRMs = 0; antHrmRssi = 0; s_hrmBeatInit = false; }
    if (antSpeedMs && (now - antSpeedMs > 4000)) { antSpeed = 0.0f; antSpeedMs = 0; antSpdRssi = 0; s_spdInit = false; }
    if (antCadMs && (now - antCadMs > 4000)) { antCad = 0; antCadMs = 0; antCadRssi = 0; s_cadInit = false; }
    if (antPowerMs && (now - antPowerMs > 4000)) { antPower = 0; antPowerMs = 0; antPowerRssi = 0; }
}

void antSearchHrm() {
    if (!antReady) return;
    antHR = 0; antHRMs = 0; antHrmDevId = 0; antHrmRssi = 0; antHrmMfgId = 0; antHrmPagesRx = 0;
    s_hrmBeatInit = false;
    ant_node_forget_device(&s_antNode, ANTPLUS_DEVTYPE_HRM);
    ant_node_pair(&s_antNode, 0, ANTPLUS_DEVTYPE_HRM, ANTPLUS_PERIOD_HRM);
    Serial.println("ANT+: Wildcard HRM pair search triggered");
}

void antSearchAll() {
    if (!antReady) return;
    ant_node_pair(&s_antNode, 0, ANTPLUS_DEVTYPE_HRM, ANTPLUS_PERIOD_HRM);
    ant_node_pair(&s_antNode, 1, ANTPLUS_DEVTYPE_BIKE_POWER, ANTPLUS_PERIOD_BIKE_POWER);
    ant_node_pair(&s_antNode, 2, ANTPLUS_DEVTYPE_BIKE_SPDCAD, ANTPLUS_PERIOD_BIKE_SPDCAD);
    ant_node_pair(&s_antNode, 3, ANTPLUS_DEVTYPE_BIKE_SPEED, 8118);
    ant_node_pair(&s_antNode, 4, ANTPLUS_DEVTYPE_BIKE_CADENCE, 8102);
    Serial.println("ANT+: Wildcard search re-triggered on all 5 channels");
}

#include <SD_MMC.h>
extern bool sdOk;
String antGetResetTraceSummary(bool watchdog) {
    size_t n = ant_espphy_trace_count();
    if (!watchdog || n == 0) {
        ant_espphy_trace_reset(); // Never attribute an older boot's radio events to this run.
        return "";
    }
    String out = "ANT trace(";
    out += String((unsigned)n);
    out += "):";
    size_t start = (n > 4) ? (n - 4) : 0;
    File trace;
    if (sdOk) trace = SD_MMC.open("/crash_trace.txt", FILE_APPEND);
    if (trace) trace.printf("INT_WDT epoch=%lu events=%u\n", (unsigned long)time(nullptr), (unsigned)n);
    for (size_t i = 0; i < n; i++) {
        uint32_t t_us = 0;
        const char *tp = nullptr;
        uint8_t a = 0;
        uint16_t b = 0;
        if (ant_espphy_trace_get(i, &t_us, &tp, &a, &b) && tp) {
            if (trace) trace.printf("%lu %s %u %u\n", (unsigned long)t_us, tp, (unsigned)a, (unsigned)b);
            if (i < start) continue;
            out += " ";
            out += tp;
        }
    }
    if (trace) trace.close();
    ant_espphy_trace_reset();
    return out;
}
