#include "ant_sensors.h"
#include <Preferences.h>
#include <SD_MMC.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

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
volatile int8_t antHrmBatPct = -1, antSpdBatPct = -1, antCadBatPct = -1, antPowerBatPct = -1;
volatile uint8_t antHrmBatStatus = 0, antSpdBatStatus = 0, antCadBatStatus = 0, antPowerBatStatus = 0;
volatile float antHrmBatV = 0.0f, antSpdBatV = 0.0f, antCadBatV = 0.0f, antPowerBatV = 0.0f;
volatile uint32_t antSpdPagesRx = 0, antCadPagesRx = 0, antPowerPagesRx = 0;
volatile uint8_t antHrmHwVer = 0, antHrmSwVer = 0, antHrmModel = 0;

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

static SemaphoreHandle_t s_antMutex = nullptr;
static void ensureAntMutex() {
    if (!s_antMutex) s_antMutex = xSemaphoreCreateMutex();
}

static constexpr uint8_t ANT_SCAN_CH = 4;
static constexpr int MAX_ANT_FOUND = 12;
static AntBoundTarget s_antBind[4] = {};
static bool s_antBindingsLoaded = false;
static AntDiscoveredPeer s_antFound[MAX_ANT_FOUND] = {};
static int s_antFoundCount = 0;
static volatile int s_discoveryCat = 0; // 0 = off, 1..4 = HRM/SPD/CAD/PWR
static volatile bool s_scanReopenNeeded = false;
static uint32_t s_scanLastReopenMs = 0;

static uint16_t periodForAntDevType(uint8_t devType) {
    switch (devType) {
        case ANTPLUS_DEVTYPE_HRM:          return ANTPLUS_PERIOD_HRM;
        case ANTPLUS_DEVTYPE_BIKE_POWER:   return ANTPLUS_PERIOD_BIKE_POWER;
        case ANTPLUS_DEVTYPE_BIKE_SPDCAD:  return ANTPLUS_PERIOD_BIKE_SPDCAD;
        case ANTPLUS_DEVTYPE_BIKE_SPEED:   return 8118;
        case ANTPLUS_DEVTYPE_BIKE_CADENCE: return 8102;
        default:                           return ANTPLUS_PERIOD_HRM;
    }
}

static bool antTypeMatchesCat(uint8_t devType, int cat) {
    uint8_t t = devType & 0x7F;
    if (cat == 1) return t == ANTPLUS_DEVTYPE_HRM;
    if (cat == 2) return t == ANTPLUS_DEVTYPE_BIKE_SPEED || t == ANTPLUS_DEVTYPE_BIKE_SPDCAD;
    if (cat == 3) return t == ANTPLUS_DEVTYPE_BIKE_CADENCE || t == ANTPLUS_DEVTYPE_BIKE_SPDCAD || t == ANTPLUS_DEVTYPE_BIKE_POWER;
    if (cat == 4) return t == ANTPLUS_DEVTYPE_BIKE_POWER;
    return false;
}

static void recordDiscoveredAnt(uint16_t devNum, uint8_t rawDevType, uint8_t transType, int8_t rssi) {
    uint8_t devType = rawDevType & 0x7F;
    if (devNum == 0) return;
    if (devType != ANTPLUS_DEVTYPE_HRM && devType != ANTPLUS_DEVTYPE_BIKE_POWER &&
        devType != ANTPLUS_DEVTYPE_BIKE_SPDCAD && devType != ANTPLUS_DEVTYPE_BIKE_SPEED &&
        devType != ANTPLUS_DEVTYPE_BIKE_CADENCE) {
        return;
    }
    ensureAntMutex();
    if (!s_antMutex) return;
    uint32_t now = millis();
    xSemaphoreTake(s_antMutex, portMAX_DELAY);
    int slot = -1;
    int oldest = 0;
    uint32_t oldestMs = UINT32_MAX;
    for (int i = 0; i < s_antFoundCount; i++) {
        if (s_antFound[i].devNum == devNum && s_antFound[i].devType == devType) {
            slot = i;
            break;
        }
        if (s_antFound[i].lastSeenMs < oldestMs) {
            oldestMs = s_antFound[i].lastSeenMs;
            oldest = i;
        }
    }
    if (slot < 0) {
        slot = (s_antFoundCount < MAX_ANT_FOUND) ? s_antFoundCount++ : oldest;
    }
    s_antFound[slot] = { devNum, devType, transType, rssi, now };
    xSemaphoreGive(s_antMutex);
}

static void openBoundChannel(int idx) {
    if (!antReady || idx < 0 || idx >= 4) return;
    ant_node_close(&s_antNode, (uint8_t)idx);
    if (!s_antBind[idx].enabled || s_antBind[idx].devNum == 0) return;
    ant_node_channel_cfg_t chCfg = {};
    chCfg.type = ANT_CHANNEL_TYPE_SLAVE_RX;
    chCfg.device_num = s_antBind[idx].devNum;
    chCfg.device_type = s_antBind[idx].devType;
    chCfg.trans_type = s_antBind[idx].transType;
    chCfg.period = periodForAntDevType(s_antBind[idx].devType);
    chCfg.flags = ANT_NODE_CH_NO_REMEMBER;
    ant_node_open(&s_antNode, (uint8_t)idx, &chCfg);
}

static void openDiscoveryChannel() {
    if (!antReady || s_discoveryCat < 1 || s_discoveryCat > 4) return;
    ant_node_close(&s_antNode, ANT_SCAN_CH);
    s_antNode.phy.tap_on = true;
    ant_node_channel_cfg_t sc = {};
    sc.type = ANT_CHANNEL_TYPE_SLAVE_RX;
    sc.device_num = 0;
    sc.device_type = (s_discoveryCat == 1) ? ANTPLUS_DEVTYPE_HRM :
                     (s_discoveryCat == 4) ? ANTPLUS_DEVTYPE_BIKE_POWER : 0;
    sc.trans_type = 0;
    sc.period = (s_discoveryCat == 4) ? ANTPLUS_PERIOD_BIKE_POWER :
                (s_discoveryCat == 2 || s_discoveryCat == 3) ? ANTPLUS_PERIOD_BIKE_SPDCAD : ANTPLUS_PERIOD_HRM;
    sc.flags = ANT_NODE_CH_IGNORE_KNOWN | ANT_NODE_CH_NO_REMEMBER;
    ant_node_open(&s_antNode, ANT_SCAN_CH, &sc);
    s_scanReopenNeeded = false;
    s_scanLastReopenMs = millis();
}

static void saveAntBindings() {
    Preferences p;
    if (!p.begin("ant-bind", false)) return;
    for (int i = 0; i < 4; i++) {
        String k = String(i);
        p.putBool((k + "e").c_str(), s_antBind[i].enabled);
        p.putUShort((k + "n").c_str(), s_antBind[i].devNum);
        p.putUChar((k + "t").c_str(), s_antBind[i].devType);
        p.putUChar((k + "r").c_str(), s_antBind[i].transType);
    }
    p.end();
}

void antSensorsLoadBindings() {
    if (s_antBindingsLoaded) return;
    ensureAntMutex();
    Preferences p;
    if (p.begin("ant-bind", true)) {
        for (int i = 0; i < 4; i++) {
            String k = String(i);
            s_antBind[i].enabled   = p.getBool((k + "e").c_str(), false);
            s_antBind[i].devNum    = p.getUShort((k + "n").c_str(), 0);
            s_antBind[i].devType   = p.getUChar((k + "t").c_str(), 0);
            s_antBind[i].transType = p.getUChar((k + "r").c_str(), 0);
            if (s_antBind[i].devNum == 0) s_antBind[i].enabled = false;
        }
        p.end();
    }
    s_antBindingsLoaded = true;
}

static void on_ant_paired(ant_node_t *node, uint8_t channel, const ant_node_device_t *dev, bool remembered, void *user) {
    (void)node; (void)remembered; (void)user;
    if (channel == ANT_SCAN_CH && dev) {
        recordDiscoveredAnt(dev->device_num, dev->device_type, dev->trans_type, 0);
        s_scanReopenNeeded = true;
    }
}

static void on_ant_data(ant_node_t *node, const ant_node_rx_t *rx, const uint8_t page[8], void *user) {
    (void)node;
    (void)user;
    if (!rx || !page) return;
    if (rx->channel == ANT_SCAN_CH) {
        recordDiscoveredAnt(rx->device_num, rx->device_type, rx->trans_type, rx->rssi);
        return; // Discovery frames must not alter bound live sensor metrics.
    }
    uint32_t now = millis();

    if (rx->channel == ANT_CAT_HRM && s_antBind[ANT_CAT_HRM].enabled && rx->device_type == ANTPLUS_DEVTYPE_HRM) {
        antHrmDevId = rx->device_num;
        antHrmRssi = rx->rssi;
        antHrmPagesRx++;
        antplus_hrm_data_t hr;
        if (antplus_hrm_decode(page, &hr)) {
            if (hr.page_number == 2 && hr.manufacturer_id > 0) {
                antHrmMfgId = hr.manufacturer_id;
            } else if (hr.page_number == 3) {
                antHrmHwVer = hr.hw_version;
                antHrmSwVer = hr.sw_version;
                antHrmModel = hr.model_number;
            } else if (hr.page_number == 7) {
                if (page[1] <= 100) antHrmBatPct = (int8_t)page[1];
                uint8_t st = (page[3] >> 4) & 0x07;
                if (st >= 1 && st <= 5) antHrmBatStatus = st;
                uint8_t cv = page[3] & 0x0F;
                if (cv != 0x0F) antHrmBatV = (float)cv + (float)page[2] / 256.0f;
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
    } else if (rx->channel == ANT_CAT_SPD && s_antBind[ANT_CAT_SPD].enabled) {
        if (rx->device_type == ANTPLUS_DEVTYPE_BIKE_SPDCAD) {
            antSpdDevId = rx->device_num;
            antSpdRssi = rx->rssi;
            antSpdPagesRx++;
            antplus_spdcad_data_t sc;
            if (antplus_spdcad_decode(page, &sc)) {
                updateAntSpeed(sc.speed_event_time, sc.cumulative_speed, now);
            }
        } else if (rx->device_type == ANTPLUS_DEVTYPE_BIKE_SPEED) {
            antSpdDevId = rx->device_num;
            antSpdRssi = rx->rssi;
            antSpdPagesRx++;
            if ((page[0] & 0x7Fu) == 4u) {
                uint8_t st = (page[3] >> 4) & 0x07;
                if (st >= 1 && st <= 5) antSpdBatStatus = st;
                uint8_t cv = page[3] & 0x0F;
                if (cv != 0x0F) antSpdBatV = (float)cv + (float)page[2] / 256.0f;
            }
            uint16_t spdTime = (uint16_t)page[4] | ((uint16_t)page[5] << 8);
            uint16_t spdRev  = (uint16_t)page[6] | ((uint16_t)page[7] << 8);
            updateAntSpeed(spdTime, spdRev, now);
        }
    } else if (rx->channel == ANT_CAT_CAD && s_antBind[ANT_CAT_CAD].enabled) {
        if (rx->device_type == ANTPLUS_DEVTYPE_BIKE_SPDCAD) {
            antCadDevId = rx->device_num;
            antCadRssi = rx->rssi;
            antCadPagesRx++;
            antplus_spdcad_data_t sc;
            if (antplus_spdcad_decode(page, &sc)) {
                updateAntCadence(sc.cadence_event_time, sc.cumulative_cadence, now);
            }
        } else if (rx->device_type == ANTPLUS_DEVTYPE_BIKE_CADENCE) {
            antCadDevId = rx->device_num;
            antCadRssi = rx->rssi;
            antCadPagesRx++;
            if ((page[0] & 0x7Fu) == 4u) {
                uint8_t st = (page[3] >> 4) & 0x07;
                if (st >= 1 && st <= 5) antCadBatStatus = st;
                uint8_t cv = page[3] & 0x0F;
                if (cv != 0x0F) antCadBatV = (float)cv + (float)page[2] / 256.0f;
            }
            uint16_t cadTime = (uint16_t)page[4] | ((uint16_t)page[5] << 8);
            uint16_t cadRev  = (uint16_t)page[6] | ((uint16_t)page[7] << 8);
            updateAntCadence(cadTime, cadRev, now);
        } else if (rx->device_type == ANTPLUS_DEVTYPE_BIKE_POWER) {
            antCadPagesRx++;
            antplus_power_data_t pwr;
            if (antplus_power_decode(page, &pwr) && pwr.instantaneous_cadence != 0xFF) {
                antCadDevId = rx->device_num;
                antCadRssi = rx->rssi;
                antCad = (int)pwr.instantaneous_cadence;
                antCadMs = now;
                s_lastCadNewRevMs = now;
            }
        }
    } else if (rx->channel == ANT_CAT_PWR && s_antBind[ANT_CAT_PWR].enabled && rx->device_type == ANTPLUS_DEVTYPE_BIKE_POWER) {
        antPowerDevId = rx->device_num;
        antPowerRssi = rx->rssi;
        antPowerPagesRx++;
        if (page[0] == 0x52u) {
            uint8_t st = (page[7] >> 4) & 0x07;
            if (st >= 1 && st <= 5) antPowerBatStatus = st;
            uint8_t cv = page[7] & 0x0F;
            if (cv != 0x0F) antPowerBatV = (float)cv + (float)page[6] / 256.0f;
        }
        antplus_power_data_t pwr;
        if (antplus_power_decode(page, &pwr)) {
            antPower = (int)pwr.instantaneous_power;
            antPowerMs = now;
        }
    }
}

void antSensorsBegin() {
    if (antReady || !antEnabled) return;
    antSensorsLoadBindings();
    ant_node_config_t cfg = {};
    cfg.on_data = on_ant_data;
    cfg.on_paired = on_ant_paired;
    cfg.store = &ant_node_store_ram;
    cfg.coexist = true; // Radio coexistence with BLE host/phone connection
    cfg.task_core = 0;  // Pin ANT TDMA protocol engine to Core 0

    ant_espphy_status_t status = ant_node_start(&s_antNode, &cfg);
    if (status == ANT_ESPPHY_OK) {
        antReady = true;
        for (int i = 0; i < 4; i++) {
            if (s_antBind[i].enabled && s_antBind[i].devNum > 0) {
                openBoundChannel(i);
            }
        }
        if (s_discoveryCat >= 1 && s_discoveryCat <= 4) {
            openDiscoveryChannel();
        }
        Serial.println("ANT+: Node started on Core 0 (per-category bound channels + discovery tap)");
    } else {
        Serial.printf("ANT+: Node start deferred/failed with code %d\n", (int)status);
    }
}

void antSensorsStop() {
    if (!antReady) return;
    antReady = false;
    s_antNode.phy.tap_on = false;
    ant_node_stop(&s_antNode);
    s_cadInit = false;
    s_spdInit = false;
    s_hrmBeatInit = false;
}

void antSensorsUpdate() {
    if (antReady && s_discoveryCat >= 1 && s_discoveryCat <= 4) {
        s_antNode.phy.tap_on = true;
        ant_espphy_rx_t raw;
        bool matched = false;
        while (ant_espphy_tap_poll(&s_antNode.phy, &raw, &matched)) {
            if (raw.len != (ANT_SB_LINK_ADDR_LEN + ANT_SB_LINK_PAYLOAD_LEN + ANT_SB_CRC_LEN)) continue;
            uint16_t devNum = 0;
            uint8_t rawType = 0, transType = 0, ctrl = 0;
            uint8_t data[ANT_SB_LINK_DATA_LEN] = {};
            ant_sb_link_identity_from_address(raw.body, ANT_SB_LINK_ADDR_LEN, &devNum, &rawType, &transType);
            if (!devNum) continue;
            ant_sb_link_t link;
            if (!ant_sb_link_from_identity(&link, ANTPLUS_RF_FREQ, ANT_SB_LINK_ADDR_LEN, devNum, rawType, transType)) continue;
            if (!ant_sb_link_recv(&link, raw.body, raw.len, &ctrl, data)) continue; // Reject CRC errors
            if (ctrl & ANT_SB_CTRL_REVERSE) continue;
            recordDiscoveredAnt(devNum, rawType, transType, raw.rssi);
        }
        uint32_t nowMs = millis();
        if (s_scanReopenNeeded || (nowMs - s_scanLastReopenMs >= 2500UL)) {
            openDiscoveryChannel();
        }
    }

    // Timeout stale readings after 7.5 seconds (survives transient BLE coexist pauses cleanly)
    uint32_t now = millis();
    if (!antEnabled || !s_antBind[ANT_CAT_HRM].enabled || (antHRMs && (now - antHRMs > 7500))) {
        antHR = 0; antHRMs = 0; antHrmRssi = 0; s_hrmBeatInit = false;
    }
    if (!antEnabled || !s_antBind[ANT_CAT_SPD].enabled || (antSpeedMs && (now - antSpeedMs > 7500))) {
        antSpeed = 0.0f; antSpeedMs = 0; antSpdRssi = 0; s_spdInit = false;
    }
    if (!antEnabled || !s_antBind[ANT_CAT_CAD].enabled || (antCadMs && (now - antCadMs > 7500))) {
        antCad = 0; antCadMs = 0; antCadRssi = 0; s_cadInit = false;
    }
    if (!antEnabled || !s_antBind[ANT_CAT_PWR].enabled || (antPowerMs && (now - antPowerMs > 7500))) {
        antPower = 0; antPowerMs = 0; antPowerRssi = 0;
    }
}

void antSetDiscoveryFilter(int cat) {
    if (cat < 0 || cat > 4) cat = 0;
    if (s_discoveryCat == cat) {
        if (antReady && cat > 0 && !s_antNode.phy.tap_on) openDiscoveryChannel();
        return;
    }
    s_discoveryCat = cat;
    if (antReady) {
        if (cat == 0) {
            s_antNode.phy.tap_on = false;
            ant_node_close(&s_antNode, ANT_SCAN_CH);
        } else {
            openDiscoveryChannel();
        }
    }
}

void antClearDiscovery() {
    ensureAntMutex();
    if (!s_antMutex) return;
    xSemaphoreTake(s_antMutex, portMAX_DELAY);
    s_antFoundCount = 0;
    xSemaphoreGive(s_antMutex);
}

void antBindSensor(int cat, uint16_t devNum, uint8_t devType, uint8_t transType) {
    if (cat < 1 || cat > 4 || devNum == 0) return;
    antSensorsLoadBindings();
    int idx = cat - 1;
    s_antBind[idx].enabled = true;
    s_antBind[idx].devNum = devNum;
    s_antBind[idx].devType = devType & 0x7F;
    s_antBind[idx].transType = transType;
    saveAntBindings();
    if (idx == ANT_CAT_HRM) { antHR = 0; antHRMs = 0; antHrmDevId = devNum; antHrmRssi = 0; antHrmPagesRx = 0; antHrmBatPct = -1; antHrmBatStatus = 0; antHrmBatV = 0.0f; antHrmHwVer = 0; antHrmSwVer = 0; antHrmModel = 0; s_hrmBeatInit = false; }
    else if (idx == ANT_CAT_SPD) { antSpeed = 0.0f; antSpeedMs = 0; antSpdDevId = devNum; antSpdRssi = 0; antSpdPagesRx = 0; antSpdBatPct = -1; antSpdBatStatus = 0; antSpdBatV = 0.0f; s_spdInit = false; }
    else if (idx == ANT_CAT_CAD) { antCad = 0; antCadMs = 0; antCadDevId = devNum; antCadRssi = 0; antCadPagesRx = 0; antCadBatPct = -1; antCadBatStatus = 0; antCadBatV = 0.0f; s_cadInit = false; }
    else if (idx == ANT_CAT_PWR) { antPower = 0; antPowerMs = 0; antPowerDevId = devNum; antPowerRssi = 0; antPowerPagesRx = 0; antPowerBatPct = -1; antPowerBatStatus = 0; antPowerBatV = 0.0f; }
    if (antReady) openBoundChannel(idx);
}

void antUnbindSensor(int cat) {
    if (cat < 1 || cat > 4) return;
    antSensorsLoadBindings();
    int idx = cat - 1;
    s_antBind[idx] = {};
    saveAntBindings();
    if (antReady) ant_node_close(&s_antNode, (uint8_t)idx);
    if (idx == ANT_CAT_HRM) { antHR = 0; antHRMs = 0; antHrmDevId = 0; antHrmRssi = 0; antHrmMfgId = 0; antHrmPagesRx = 0; antHrmBatPct = -1; antHrmBatStatus = 0; antHrmBatV = 0.0f; antHrmHwVer = 0; antHrmSwVer = 0; antHrmModel = 0; s_hrmBeatInit = false; }
    else if (idx == ANT_CAT_SPD) { antSpeed = 0.0f; antSpeedMs = 0; antSpdDevId = 0; antSpdRssi = 0; antSpdPagesRx = 0; antSpdBatPct = -1; antSpdBatStatus = 0; antSpdBatV = 0.0f; s_spdInit = false; }
    else if (idx == ANT_CAT_CAD) { antCad = 0; antCadMs = 0; antCadDevId = 0; antCadRssi = 0; antCadPagesRx = 0; antCadBatPct = -1; antCadBatStatus = 0; antCadBatV = 0.0f; s_cadInit = false; }
    else if (idx == ANT_CAT_PWR) { antPower = 0; antPowerMs = 0; antPowerDevId = 0; antPowerRssi = 0; antPowerPagesRx = 0; antPowerBatPct = -1; antPowerBatStatus = 0; antPowerBatV = 0.0f; }
}

bool antGetBoundTarget(int cat, AntBoundTarget* out) {
    if (cat < 1 || cat > 4 || !out) return false;
    antSensorsLoadBindings();
    *out = s_antBind[cat - 1];
    return out->enabled && out->devNum > 0;
}

int antGetDiscovered(int cat, AntDiscoveredPeer* out, int maxOut) {
    if (cat < 1 || cat > 4 || maxOut <= 0) return 0;
    ensureAntMutex();
    if (!s_antMutex) return 0;
    uint32_t now = millis();
    int count = 0;
    xSemaphoreTake(s_antMutex, portMAX_DELAY);
    for (int i = 0; i < s_antFoundCount && count < maxOut; i++) {
        if ((now - s_antFound[i].lastSeenMs) > 25000UL) continue;
        if (!antTypeMatchesCat(s_antFound[i].devType, cat)) continue;
        if (out) out[count] = s_antFound[i];
        count++;
    }
    xSemaphoreGive(s_antMutex);
    return count;
}

int antConnectedCount() {
    if (!antEnabled || !antReady) return 0;
    uint32_t now = millis();
    int n = 0;
    if (s_antBind[ANT_CAT_HRM].enabled && antHRMs && (now - antHRMs < 5000) && antHR > 0) n++;
    if (s_antBind[ANT_CAT_SPD].enabled && antSpeedMs && (now - antSpeedMs < 5000)) n++;
    if (s_antBind[ANT_CAT_CAD].enabled && antCadMs && (now - antCadMs < 5000)) n++;
    if (s_antBind[ANT_CAT_PWR].enabled && antPowerMs && (now - antPowerMs < 5000)) n++;
    return n;
}

void antSearchHrm() {
    if (!antReady) return;
    antSetDiscoveryFilter(1);
    Serial.println("ANT+: HRM discovery filter active");
}

void antSearchAll() {
    if (!antReady) return;
    for (int i = 0; i < 4; i++) {
        if (s_antBind[i].enabled) openBoundChannel(i);
    }
    Serial.println("ANT+: Refreshed bound channels");
}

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

String antGetDebugSummary() {
    const ant_espphy_t* p = &s_antNode.phy;
    char buf[256];
    snprintf(buf, sizeof(buf),
             "ready=%d en=%d disc=%d mode=%d rxOn=%d tap=%d csOff=0x%x minevt=%u winLen=%lu winHooks=%lu llEnd=%lu llMin=%lu aborts=%lu rxIsr=%lu rxHook=%lu empty=%lu frames=%lu match=%lu offDrop=%lu tapH=%lu tapT=%lu pages=%lu",
             (int)antReady, (int)antEnabled, (int)s_discoveryCat, (int)p->mode, (int)p->rx_on, (int)p->tap_on,
             (unsigned)p->cs_off, (unsigned)p->win_minevt, (unsigned long)p->win_len_us,
             (unsigned long)p->win_hook_calls, (unsigned long)p->win_ll_ended, (unsigned long)p->win_ll_min_us,
             (unsigned long)p->aborts, (unsigned long)p->scan_rx_isr_calls, (unsigned long)p->rx_hook_calls,
             (unsigned long)p->rx_hook_empty, (unsigned long)p->rx_frames, (unsigned long)p->rx_matched,
             (unsigned long)p->rx_off_dropped, (unsigned long)p->tap_head, (unsigned long)p->tap_tail,
             (unsigned long)s_antNode.pages);
    return String(buf);
}
