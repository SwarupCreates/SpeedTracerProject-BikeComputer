#pragma once
#include <Arduino.h>
#include <SD_MMC.h>
#include <esp_system.h>
#include <rom/rtc.h>
#include <esp_heap_caps.h>
#include <esp_freertos_hooks.h>
#include <esp_timer.h>
#include <time.h>

extern bool sdOk;
extern int batteryPercent;
extern float batteryVoltage;
extern bool batteryCharging;
extern bool batteryConnected;

enum SysLogKind : uint8_t {
  LOG_BOOT = 0,
  LOG_ACT_START,
  LOG_ACT_CLOSE,
  LOG_SHUTDOWN,
  LOG_ALERT,
  LOG_SENSOR
};

struct SysLogEntry {
  uint32_t epoch;
  uint32_t uptimeSec;
  uint8_t kind;
  char msg[64];
};

struct BatHistPoint {
  uint32_t epoch;
  uint32_t uptimeSec;
  uint8_t pct;
  uint16_t mv;
  uint8_t chg;
};

namespace SysCpuHooks {
  static volatile uint32_t s_tickUs[2] = {0, 0};
  static volatile uint32_t s_lastIdleUs[2] = {0, 0};
  static volatile bool s_gotIdle[2] = {false, false};
  static volatile uint32_t s_busyAccumUs[2] = {0, 0};
  static volatile uint32_t s_tickAccumUs[2] = {0, 0};
  static constexpr uint32_t kTickUs = (uint32_t)portTICK_PERIOD_MS * 1000UL;

  static void IRAM_ATTR tickCore(int c) {
    uint32_t nowUs = (uint32_t)esp_timer_get_time();
    if (s_gotIdle[c]) {
      s_busyAccumUs[c] += s_lastIdleUs[c];
    } else {
      s_busyAccumUs[c] += kTickUs;
    }
    s_tickAccumUs[c] += kTickUs;
    s_tickUs[c] = nowUs;
    s_gotIdle[c] = false;
  }

  static void IRAM_ATTR tickC0() { tickCore(0); }
  static void IRAM_ATTR tickC1() { tickCore(1); }

  static bool idleCore(int c) {
    if (!s_gotIdle[c]) {
      uint32_t t0 = s_tickUs[c];
      uint32_t dt = (uint32_t)esp_timer_get_time() - t0;
      if (dt > kTickUs) dt = kTickUs;
      s_lastIdleUs[c] = dt;
      s_gotIdle[c] = true;
    }
    return true; // Allow WFI sleep for normal power saving
  }

  static bool idleC0() { return idleCore(0); }
  static bool idleC1() { return idleCore(1); }
}

class SystemLogs {
public:
  static constexpr int MAX_LOG_ENTRIES = 64;
  static constexpr int MAX_BAT_PTS = 96;
  static constexpr uint8_t CPU_HIGH_PCT = 80;
  static constexpr uint8_t RAM_HIGH_PCT = 82;
  static constexpr uint8_t PSRAM_HIGH_PCT = 85;
  static constexpr const char* LOG_FILE = "/system_logs.txt";
  static constexpr const char* BAT_FILE = "/bat_hist.csv";

  static SystemLogs& instance() {
    static SystemLogs inst;
    return inst;
  }

  static const char* resetReasonLabel(esp_reset_reason_t r) {
    switch (r) {
      case ESP_RST_POWERON:   return "POWERON";
      case ESP_RST_EXT:       return "EXT_RST";
      case ESP_RST_SW:        return "SW_RESET";
      case ESP_RST_PANIC:     return "PANIC";
      case ESP_RST_INT_WDT:   return "INT_WDT";
      case ESP_RST_TASK_WDT:  return "TASK_WDT";
      case ESP_RST_WDT:       return "WDT";
      case ESP_RST_DEEPSLEEP: return "DEEPSLEEP";
      case ESP_RST_BROWNOUT:  return "BROWNOUT";
      case ESP_RST_SDIO:      return "SDIO";
      default: {
        // ESP-IDF 4.4 leaves USB/glitch reset codes as ESP_RST_UNKNOWN; query S3 ROM directly.
        RESET_REASON rr = rtc_get_reset_reason(0);
        switch (rr) {
          case USB_UART_CHIP_RESET: return "USB_UART";
          case USB_JTAG_CHIP_RESET: return "USB_JTAG";
          case SUPER_WDT_RESET:     return "SUPER_WDT";
          case GLITCH_RTC_RESET:    return "RTC_GLITCH";
          case EFUSE_RESET:         return "EFUSE";
          case POWER_GLITCH_RESET:  return "PWR_GLITCH";
          default:                  return "UNKNOWN";
        }
      }
    }
  }

  struct CrashBreadcrumb {
    uint32_t magic;
    uint8_t homePage;
    uint8_t screen;
    uint8_t rideStarted;
    uint8_t wifiMode;
    uint8_t wifiConn;
    uint8_t antReady;
    uint8_t tlsTag;
    uint8_t reserved;
    uint16_t freeKb;
    uint16_t maxIntKb;
    uint32_t uptimeSec;
  };
  static constexpr uint32_t CRASH_CTX_MAGIC = 0xC4A54C71u;

  static CrashBreadcrumb& crashCtx() {
    RTC_NOINIT_ATTR static CrashBreadcrumb s_ctx;
    return s_ctx;
  }

  static void recordCrashCtx(uint8_t homePage, uint8_t screen, bool rideStarted,
                             uint8_t wifiMode, bool wifiConn, bool antReady,
                             uint8_t tlsTag) {
    CrashBreadcrumb& c = crashCtx();
    c.magic = CRASH_CTX_MAGIC;
    c.homePage = homePage;
    c.screen = screen;
    c.rideStarted = rideStarted ? 1 : 0;
    c.wifiMode = wifiMode;
    c.wifiConn = wifiConn ? 1 : 0;
    c.antReady = antReady ? 1 : 0;
    c.tlsTag = tlsTag;
    c.reserved = 0;
    c.freeKb = (uint16_t)min(65535UL, (unsigned long)(ESP.getFreeHeap() / 1024U));
    c.maxIntKb = (uint16_t)min(65535UL, (unsigned long)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024U));
    c.uptimeSec = millis() / 1000UL;
  }

  static const char* sportName(uint8_t sportMode) {
    if (sportMode == 2) return "Walk";
    if (sportMode == 1) return "Run";
    return "Ride";
  }

  void begin() {
    if (!m_hooksRegistered) {
      esp_register_freertos_tick_hook_for_cpu(SysCpuHooks::tickC0, 0);
      esp_register_freertos_tick_hook_for_cpu(SysCpuHooks::tickC1, 1);
      esp_register_freertos_idle_hook_for_cpu(SysCpuHooks::idleC0, 0);
      esp_register_freertos_idle_hook_for_cpu(SysCpuHooks::idleC1, 1);
      m_hooksRegistered = true;
    }
    loadLogsFromSd();
    loadBatHistoryFromSd();
    sampleResources();
  }

  void logBoot(esp_reset_reason_t reason, const String& extraTrace = "") {
    char buf[64];
    // Report the missing close at detection time. The actual stop time is unknown.
    for (int i = 0; i < m_logCount; ++i) {
      const auto& e = getLogNewest(i);
      if (e.kind == LOG_BOOT || e.kind == LOG_ACT_CLOSE) break;
      if (e.kind == LOG_ACT_START) {
        const char* sport = strchr(e.msg, '(');
        snprintf(buf, sizeof(buf), "Missing close %s", sport ? sport : "");
        appendEvent(LOG_ALERT, buf);
        break;
      }
    }
    snprintf(buf, sizeof(buf), "Boot: %s", resetReasonLabel(reason));
    appendEvent(LOG_BOOT, buf);
    bool isCrash = (reason == ESP_RST_PANIC || reason == ESP_RST_INT_WDT ||
                    reason == ESP_RST_TASK_WDT || reason == ESP_RST_WDT ||
                    reason == ESP_RST_BROWNOUT);
    CrashBreadcrumb& c = crashCtx();
    if (isCrash && c.magic == CRASH_CTX_MAGIC) {
      static const char* tlsNames[] = {"none", "wx", "strava", "assist", "nav"};
      const char* tn = (c.tlsTag < 5) ? tlsNames[c.tlsTag] : "?";
      snprintf(buf, sizeof(buf), "Ctx pg=%u sc=%u rd=%u wf=%u/%u ant=%u tls=%s %u/%uK %lus",
               (unsigned)c.homePage, (unsigned)c.screen, (unsigned)c.rideStarted,
               (unsigned)c.wifiMode, (unsigned)c.wifiConn, (unsigned)c.antReady,
               tn, (unsigned)c.maxIntKb, (unsigned)c.freeKb, (unsigned long)c.uptimeSec);
      appendEvent(LOG_ALERT, buf);
    }
    memset(&c, 0, sizeof(c));
    c.magic = CRASH_CTX_MAGIC;
    if (extraTrace.length() > 0) {
      appendEvent(LOG_ALERT, extraTrace.c_str());
    }
  }

  void logActivityStart(uint8_t sportMode) {
    char buf[64];
    snprintf(buf, sizeof(buf), "Activity started (%s)", sportName(sportMode));
    appendEvent(LOG_ACT_START, buf);
  }

  void logActivityClose(uint8_t sportMode, bool saved, float distKm, bool failed = false) {
    char buf[64];
    if (failed) {
      snprintf(buf, sizeof(buf), "Closed (%s) - not saved", sportName(sportMode));
    } else if (saved) {
      snprintf(buf, sizeof(buf), "Saved (%s %.2fkm)", sportName(sportMode), distKm);
    } else {
      snprintf(buf, sizeof(buf), "Activity discarded (%s)", sportName(sportMode));
    }
    appendEvent(LOG_ACT_CLOSE, buf);
  }

  // Record each source once per category per boot, avoiding writes on radio flaps.
  void logSensorAcquisition(uint8_t ant, uint8_t ble) {
    static uint8_t seen = 0;
    static const char* names[] = {"HR", "Speed", "Cadence", "Power"};
    uint8_t sources = ant | ((ble & ~ant) << 4);
    for (int i=0;i<8;i++) {
      uint8_t bit = 1U << i;
      if (!(sources & bit) || (seen & bit)) continue;
      seen |= bit;
      char msg[48];
      snprintf(msg,sizeof(msg),"%s %s at %lu ms from boot", i<4?"ANT+":"BLE",names[i%4],(unsigned long)millis());
      appendEvent(LOG_SENSOR,msg);
    }
  }

  void logWarning(const char* message) { appendEvent(LOG_ALERT, message); }

  void logShutdown(bool isRestart = false) {
    appendEvent(LOG_SHUTDOWN, isRestart ? "Restart signal received" : "Shutdown signal received");
  }

  void update() {
    uint32_t nowMs = millis();

    // Update CPU / RAM telemetry every 1000 ms
    if (nowMs - m_lastSampleMs >= 1000UL) {
      m_lastSampleMs = nowMs;
      sampleResources();

      // Sustained high CPU threshold check (>= 2 consecutive 1s samples >= 80%)
      uint8_t maxCpu = max(m_cpu0Pct, m_cpu1Pct);
      if (maxCpu >= CPU_HIGH_PCT) {
        if (m_highCpuStreak < 10) m_highCpuStreak++;
        if (m_highCpuStreak == 2 && (m_lastCpuAlertMs == 0 || nowMs - m_lastCpuAlertMs >= 60000UL)) {
          m_lastCpuAlertMs = nowMs;
          char buf[64];
          snprintf(buf, sizeof(buf), "High CPU: C0 %u%% C1 %u%%", (unsigned)m_cpu0Pct, (unsigned)m_cpu1Pct);
          appendEvent(LOG_ALERT, buf);
        }
      } else {
        m_highCpuStreak = 0;
      }

      // High RAM / PSRAM threshold check
      bool ramHigh = m_heapUsedPct >= RAM_HIGH_PCT || m_freeHeapKb < 56;
      if (ramHigh && !m_ramHigh &&
          (m_lastRamAlertMs == 0 || nowMs - m_lastRamAlertMs >= 60000UL)) {
        m_lastRamAlertMs = nowMs;
        char buf[64];
        snprintf(buf, sizeof(buf), "High RAM: %u%% (%uKB free)", (unsigned)m_heapUsedPct, (unsigned)m_freeHeapKb);
        appendEvent(LOG_ALERT, buf);
      }
      m_ramHigh = ramHigh;
      if (!m_psramHigh && m_psramUsedPct >= PSRAM_HIGH_PCT &&
          (m_lastPsramAlertMs == 0 || nowMs - m_lastPsramAlertMs >= 60000UL)) {
        m_lastPsramAlertMs = nowMs;
        char buf[64];
        snprintf(buf, sizeof(buf), "High PSRAM: %u%%", (unsigned)m_psramUsedPct);
        appendEvent(LOG_ALERT, buf);
      }
      m_psramHigh = m_psramUsedPct >= PSRAM_HIGH_PCT;
    }

    // Battery history sampling (since last full charge)
    if (batteryConnected && (nowMs - m_lastBatPollMs >= 5000UL)) {
      m_lastBatPollMs = nowMs;
      updateBatteryHistory(nowMs);
    }
  }

  void clearLogs() {
    m_logCount = 0;
    m_logHead = 0;
    if (sdOk && SD_MMC.exists(LOG_FILE)) {
      SD_MMC.remove(LOG_FILE);
    }
  }

  // Telemetry Getters
  uint8_t getCpu0Pct() const { return m_cpu0Pct; }
  uint8_t getCpu1Pct() const { return m_cpu1Pct; }
  uint8_t getHeapUsedPct() const { return m_heapUsedPct; }
  uint8_t getPsramUsedPct() const { return m_psramUsedPct; }
  uint16_t getFreeHeapKb() const { return m_freeHeapKb; }
  uint16_t getTotalHeapKb() const { return m_totalHeapKb; }
  uint16_t getFreePsramKb() const { return m_freePsramKb; }
  uint16_t getTotalPsramKb() const { return m_totalPsramKb; }
  bool isCpuHigh() const { return max(m_cpu0Pct, m_cpu1Pct) >= CPU_HIGH_PCT; }
  bool isRamHigh() const { return m_heapUsedPct >= RAM_HIGH_PCT || m_psramUsedPct >= PSRAM_HIGH_PCT; }

  int getLogCount() const { return m_logCount; }
  const SysLogEntry& getLogNewest(int idxFromNewest) const {
    int idx = (m_logHead - 1 - idxFromNewest + MAX_LOG_ENTRIES * 2) % MAX_LOG_ENTRIES;
    return m_logs[idx];
  }

  int getBatCount() const { return m_batCount; }
  const BatHistPoint& getBatPoint(int idxOldestFirst) const {
    int start = (m_batCount < MAX_BAT_PTS) ? 0 : m_batHead;
    int idx = (start + idxOldestFirst) % MAX_BAT_PTS;
    return m_batPts[idx];
  }
  uint32_t getBatCycleStartEpoch() const { return m_batCycleStartEpoch; }

private:
  SystemLogs() = default;

  bool m_hooksRegistered = false;
  uint32_t m_lastSampleMs = 0;
  uint32_t m_lastBatPollMs = 0;
  uint32_t m_lastBatWriteMs = 0;
  uint32_t m_lastCpuAlertMs = 0;
  uint32_t m_lastRamAlertMs = 0, m_lastPsramAlertMs = 0;
  uint8_t m_highCpuStreak = 0;
  bool m_ramHigh = false, m_psramHigh = false;

  uint8_t m_cpu0Pct = 0, m_cpu1Pct = 0;
  uint8_t m_heapUsedPct = 0, m_psramUsedPct = 0;
  uint16_t m_freeHeapKb = 0, m_totalHeapKb = 0;
  uint16_t m_freePsramKb = 0, m_totalPsramKb = 0;

  SysLogEntry m_logs[MAX_LOG_ENTRIES] = {};
  int m_logHead = 0;
  int m_logCount = 0;

  BatHistPoint m_batPts[MAX_BAT_PTS] = {};
  int m_batHead = 0;
  int m_batCount = 0;
  uint32_t m_batCycleStartEpoch = 0;
  bool m_wasChargingFull = false;
  int m_lastBatPct = -1;
  int m_lastBatChg = -1;

  uint32_t currentEpoch() const {
    time_t t = time(nullptr);
    return (t >= 1704067200LL) ? (uint32_t)t : 0U;
  }

  void sampleResources() {
    // Only the tick hooks write the counters. Unsigned deltas handle wraparound.
    static uint32_t prevBusy[2] = {}, prevTicks[2] = {};
    for (int c = 0; c < 2; ++c) {
      uint32_t ticks = SysCpuHooks::s_tickAccumUs[c];
      uint32_t busy = SysCpuHooks::s_busyAccumUs[c];
      uint32_t dt = ticks - prevTicks[c];
      uint32_t db = busy - prevBusy[c];
      prevTicks[c] = ticks;
      prevBusy[c] = busy;
      uint8_t pct = dt ? min(100ULL, db * 100ULL / dt) : 0;
      if (c == 0) m_cpu0Pct = pct;
      else m_cpu1Pct = pct;
    }

    uint32_t totH = heap_caps_get_total_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    uint32_t freH = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (totH > 0) {
      m_totalHeapKb = (uint16_t)(totH / 1024U);
      m_freeHeapKb  = (uint16_t)(freH / 1024U);
      m_heapUsedPct = (uint8_t)constrain((int)(((totH - freH) * 100ULL) / totH), 0, 100);
    }

    uint32_t totP = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
    uint32_t freP = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    if (totP > 0) {
      m_totalPsramKb = (uint16_t)(totP / 1024U);
      m_freePsramKb  = (uint16_t)(freP / 1024U);
      m_psramUsedPct = (uint8_t)constrain((int)(((totP - freP) * 100ULL) / totP), 0, 100);
    }
  }

  void pushLogInRam(uint32_t ep, uint32_t upSec, uint8_t kind, const char* msg) {
    SysLogEntry& e = m_logs[m_logHead];
    e.epoch = ep;
    e.uptimeSec = upSec;
    e.kind = kind;
    snprintf(e.msg, sizeof(e.msg), "%s", msg ? msg : "");
    m_logHead = (m_logHead + 1) % MAX_LOG_ENTRIES;
    if (m_logCount < MAX_LOG_ENTRIES) m_logCount++;
  }

  void appendEvent(uint8_t kind, const char* msg) {
    uint32_t ep = currentEpoch();
    uint32_t up = (uint32_t)(millis() / 1000UL);
    pushLogInRam(ep, up, kind, msg);
    if (!sdOk) return;

    if (SD_MMC.exists(LOG_FILE)) {
      File chk = SD_MMC.open(LOG_FILE, FILE_READ);
      if (chk) {
        size_t sz = chk.size();
        chk.close();
        if (sz > 65536U) trimLogFile();
      }
    }

    File f = SD_MMC.open(LOG_FILE, FILE_APPEND);
    if (!f) f = SD_MMC.open(LOG_FILE, FILE_WRITE);
    if (f) {
      f.printf("%lu|%lu|%u|%s\n", (unsigned long)ep, (unsigned long)up, (unsigned)kind, msg ? msg : "");
      f.close();
    }
  }

  void trimLogFile() {
    File f = SD_MMC.open(LOG_FILE, FILE_READ);
    if (!f) return;
    size_t sz = f.size();
    size_t skip = (sz > 32768U) ? (sz - 32768U) : 0;
    if (skip > 0) {
      f.seek(skip);
      f.readStringUntil('\n');
    }
    String keep = f.readString();
    f.close();
    File out = SD_MMC.open(LOG_FILE, FILE_WRITE);
    if (out) {
      out.print(keep);
      out.close();
    }
  }

  void loadLogsFromSd() {
    if (!sdOk || !SD_MMC.exists(LOG_FILE)) return;
    File f = SD_MMC.open(LOG_FILE, FILE_READ);
    if (!f) return;
    size_t sz = f.size();
    if (sz > 8192U) {
      f.seek(sz - 8192U);
      f.readStringUntil('\n');
    }
    m_logCount = 0;
    m_logHead = 0;
    while (f.available()) {
      String line = f.readStringUntil('\n');
      line.trim();
      if (!line.length()) continue;
      int p1 = line.indexOf('|');
      int p2 = (p1 > 0) ? line.indexOf('|', p1 + 1) : -1;
      int p3 = (p2 > 0) ? line.indexOf('|', p2 + 1) : -1;
      if (p1 < 0 || p2 < 0 || p3 < 0) continue;
      uint32_t ep = (uint32_t)strtoul(line.substring(0, p1).c_str(), nullptr, 10);
      uint32_t up = (uint32_t)strtoul(line.substring(p1 + 1, p2).c_str(), nullptr, 10);
      uint8_t k = (uint8_t)line.substring(p2 + 1, p3).toInt();
      String m = line.substring(p3 + 1);
      pushLogInRam(ep, up, k, m.c_str());
    }
    f.close();
  }

  void pushBatInRam(uint32_t ep, uint32_t up, uint8_t pct, uint16_t mv, uint8_t chg) {
    // Keep both ends of the charge cycle. Thin the closest interior samples
    // first so several hours of activity still fit the fixed-size graph.
    if (m_batCount == MAX_BAT_PTS) {
      int victim = 1;
      uint32_t shortest = UINT32_MAX;
      for (int i = 1; i < m_batCount - 1; ++i) {
        const auto& l = m_batPts[i - 1];
        const auto& r = m_batPts[i + 1];
        uint32_t span = (l.epoch && r.epoch) ? r.epoch - l.epoch : r.uptimeSec - l.uptimeSec;
        if (span < shortest) { shortest = span; victim = i; }
      }
      memmove(m_batPts + victim, m_batPts + victim + 1,
              (m_batCount - victim - 1) * sizeof(BatHistPoint));
      m_batHead = --m_batCount;
    }
    BatHistPoint& p = m_batPts[m_batHead];
    p.epoch = ep;
    p.uptimeSec = up;
    p.pct = pct;
    p.mv = mv;
    p.chg = chg;
    m_batHead = (m_batHead + 1) % MAX_BAT_PTS;
    if (m_batCount < MAX_BAT_PTS) m_batCount++;
  }

  void updateBatteryHistory(uint32_t nowMs) {
    int pct = constrain(batteryPercent, 0, 100);
    int chg = batteryCharging ? 1 : 0;
    uint16_t mv = (uint16_t)constrain((int)lroundf(batteryVoltage * 1000.0f), 0, 6000);
    uint32_t ep = currentEpoch();
    uint32_t up = (uint32_t)(nowMs / 1000UL);

    bool reachedFull = chg && pct >= 98 && !m_wasChargingFull;
    if (reachedFull) {
      m_wasChargingFull = true;
    }
    // Anchor a fresh "since last full charge" cycle once unplugged after hitting >= 98%
    if (m_wasChargingFull && !chg) {
      m_wasChargingFull = false;
      m_batCount = 0;
      m_batHead = 0;
      m_batCycleStartEpoch = ep;
      m_lastBatPct = -1;
      if (sdOk) rewriteBatHistoryToSd();
    }

    bool firstPt = (m_batCount == 0);
    bool pctChanged = (m_lastBatPct < 0) || (abs(pct - m_lastBatPct) >= 2);
    bool chgChanged = (m_lastBatChg >= 0 && chg != m_lastBatChg);
    bool periodicDue = (m_lastBatWriteMs == 0) || (nowMs - m_lastBatWriteMs >= 120000UL);

    if (firstPt || reachedFull || pctChanged || chgChanged || periodicDue) {
      m_lastBatWriteMs = nowMs;
      m_lastBatPct = pct;
      m_lastBatChg = chg;
      pushBatInRam(ep, up, (uint8_t)pct, mv, (uint8_t)chg);
      if (sdOk) {
        File chk = SD_MMC.open(BAT_FILE, FILE_READ);
        size_t sz = 0;
        if (chk) { sz = chk.size(); chk.close(); }
        if (sz > 32768U) {
          rewriteBatHistoryToSd();
        } else {
          File fa = SD_MMC.open(BAT_FILE, FILE_APPEND);
          if (!fa) fa = SD_MMC.open(BAT_FILE, FILE_WRITE);
          if (fa) {
            if (sz == 0 && m_batCycleStartEpoch > 0) {
              fa.printf("#FULL:%lu\n", (unsigned long)m_batCycleStartEpoch);
            }
            fa.printf("%lu,%lu,%d,%u,%d\n", (unsigned long)ep, (unsigned long)up, pct, (unsigned)mv, chg);
            fa.close();
          }
        }
      }
    }
  }

  void rewriteBatHistoryToSd() {
    if (!sdOk) return;
    File fw = SD_MMC.open(BAT_FILE, FILE_WRITE);
    if (!fw) return;
    if (m_batCycleStartEpoch > 0) {
      fw.printf("#FULL:%lu\n", (unsigned long)m_batCycleStartEpoch);
    }
    for (int i = 0; i < m_batCount; i++) {
      const BatHistPoint& p = getBatPoint(i);
      fw.printf("%lu,%lu,%u,%u,%u\n", (unsigned long)p.epoch, (unsigned long)p.uptimeSec,
                (unsigned)p.pct, (unsigned)p.mv, (unsigned)p.chg);
    }
    fw.close();
  }

  void loadBatHistoryFromSd() {
    if (!sdOk || !SD_MMC.exists(BAT_FILE)) return;
    File f = SD_MMC.open(BAT_FILE, FILE_READ);
    if (!f) return;
    // Replay the bounded history through the same graph compaction as live samples.
    m_batCount = 0;
    m_batHead = 0;
    while (f.available()) {
      String line = f.readStringUntil('\n');
      line.trim();
      if (!line.length()) continue;
      if (line.startsWith("#FULL:")) {
        m_batCycleStartEpoch = (uint32_t)strtoul(line.substring(6).c_str(), nullptr, 10);
        continue;
      }
      int c1 = line.indexOf(',');
      int c2 = (c1 > 0) ? line.indexOf(',', c1 + 1) : -1;
      int c3 = (c2 > 0) ? line.indexOf(',', c2 + 1) : -1;
      int c4 = (c3 > 0) ? line.indexOf(',', c3 + 1) : -1;
      if (c1 < 0 || c2 < 0 || c3 < 0 || c4 < 0) continue;
      uint32_t ep = (uint32_t)strtoul(line.substring(0, c1).c_str(), nullptr, 10);
      uint32_t up = (uint32_t)strtoul(line.substring(c1 + 1, c2).c_str(), nullptr, 10);
      uint8_t pct = (uint8_t)constrain(line.substring(c2 + 1, c3).toInt(), 0, 100);
      uint16_t mv = (uint16_t)line.substring(c3 + 1, c4).toInt();
      uint8_t chg = (uint8_t)(line.substring(c4 + 1).toInt() ? 1 : 0);
      pushBatInRam(ep, up, pct, mv, chg);
      m_lastBatPct = pct;
      m_lastBatChg = chg;
      if (!chg || pct >= 98) m_wasChargingFull = chg;
    }
    f.close();
  }
};
