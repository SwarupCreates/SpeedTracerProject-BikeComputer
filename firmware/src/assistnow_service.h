#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <SD_MMC.h>
#include <esp_heap_caps.h>
#include <math.h>
#include "rtc_clock.h"
#include "geprc.h"

extern bool sdOk;
extern GeprcGps geprcGps;
extern HardwareSerial gpsSerial;
extern uint32_t uiRevision;

// u-blox AssistNow Predictive Orbits service (user-configured via on-device GPS Assist app).
// No hardcoded tokens/chipcodes: new devices use standalone GPS until configured by the user.
// Downloads exclusively on Core 1 while idle so Core 0 ANT+ TDMA is unaffected,
// caches to SD_MMC (/assistnow.ubx), and injects in paced 256-byte bursts.
class AssistNowService {
public:
  static constexpr const char* CACHE_PATH = "/assistnow.ubx";
  static constexpr const char* TEMP_PATH  = "/assistnow.tmp";
  static constexpr uint32_t REFRESH_INTERVAL_SEC = 48UL * 3600UL;
  static constexpr uint32_t MAX_VALID_AGE_SEC    = 14UL * 86400UL;
  static constexpr uint32_t BACKOFF_429_SEC      = 24UL * 3600UL;
  static constexpr uint32_t BACKOFF_ERR_SEC      = 6UL * 3600UL;
  static constexpr size_t   MAX_ORBIT_BYTES      = 163840UL;
  static constexpr uint16_t MONTHLY_QUOTA_LIMIT  = 300;

  enum InjectState {
    INJ_IDLE,
    INJ_STREAMING,
    INJ_DONE
  };

  static AssistNowService& instance() {
    static AssistNowService inst;
    return inst;
  }

  void begin() {
    Preferences p;
    if (p.begin("assistnow", true)) {
      m_ztpToken          = p.getString("ztpToken", "");
      m_chipcode          = p.getString("chipcode", "");
      m_orbitDays         = p.getUChar("orbitDays", 7);
      if (m_orbitDays != 1 && m_orbitDays != 3 && m_orbitDays != 7 && m_orbitDays != 14) m_orbitDays = 7;
      m_autoSync          = p.getBool("autoSync", true);
      m_lastFetchEpoch    = p.getULong("fetchEp", 0);
      m_backoffUntilEpoch = p.getULong("backoffEp", 0);
      m_lastHttpCode      = p.getLong("lastHttp", 0);
      m_lastBytes         = p.getULong("lastBytes", 0);
      m_dlMonthKey        = p.getULong("dlMonth", 0);
      m_dlCountMonth      = p.getUShort("dlCount", 0);
      if (!p.isKey("dlCount") && m_lastFetchEpoch >= 1704067200UL && sdOk && SD_MMC.exists(CACHE_PATH)) {
        m_dlCountMonth = 1;
        struct tm fu = {}; time_t ft = (time_t)m_lastFetchEpoch; gmtime_r(&ft, &fu);
        m_dlMonthKey = (uint32_t)((fu.tm_year + 1900) * 12 + fu.tm_mon);
      }
      m_hasLastFix        = p.getBool("hasFix", false);
      m_lastLat           = p.getFloat("fixLat", 0.0f);
      m_lastLon           = p.getFloat("fixLon", 0.0f);
      m_lastAltM          = p.getFloat("fixAlt", 0.0f);
      p.end();
    }
    Serial.printf("AssistNow: init cfg=%d cc=%d days=%u auto=%d fetchEp=%lu bytes=%lu lastHttp=%ld\n",
                  (int)(m_ztpToken.length() > 0), (int)(m_chipcode.length() > 0),
                  (unsigned)m_orbitDays, (int)m_autoSync,
                  (unsigned long)m_lastFetchEpoch, (unsigned long)m_lastBytes, (long)m_lastHttpCode);
  }

  bool isConfigured() const { return (m_ztpToken.length() > 8) || (m_chipcode.length() > 8); }
  bool isProvisioned() const { return m_chipcode.length() > 8; }
  bool hasCache() const { return sdOk && SD_MMC.exists(CACHE_PATH); }
  bool isDownloading() const { return m_dlRunning; }
  bool isInjecting() const { return m_injState == INJ_STREAMING; }

  String getZtpToken() const { return m_ztpToken; }
  String getChipcode() const { return m_chipcode; }
  uint8_t getOrbitDays() const { return m_orbitDays; }
  bool getAutoSync() const { return m_autoSync; }
  int32_t getLastHttpCode() const { return m_lastHttpCode; }
  uint32_t getLastBytes() const { return m_lastBytes; }
  uint32_t getLastFetchEpoch() const { return m_lastFetchEpoch; }
  uint32_t getBackoffUntilEpoch() const { return m_backoffUntilEpoch; }
  uint16_t getMonthlyDownloads() const { return m_dlCountMonth; }
  const char* getUiStatusMsg() const { return m_uiStatusMsg; }

  void setZtpToken(const String& tok) {
    String clean = tok;
    clean.trim();
    if (clean != m_ztpToken) {
      m_ztpToken = clean;
      if (clean.length() > 8) {
        // Token changed: clear previously provisioned chipcode and reset monthly counter for the new profile
        m_chipcode = "";
        m_backoffUntilEpoch = 0;
        m_lastHttpCode = 0;
        m_dlCountMonth = 0;
      }
      saveConfig();
      saveMeta();
      snprintf(m_uiStatusMsg, sizeof(m_uiStatusMsg), clean.length() > 8 ? "Token saved" : "Not configured");
      uiRevision++;
    }
  }

  void setChipcode(const String& cc) {
    String clean = cc;
    clean.trim();
    if (clean != m_chipcode) {
      m_chipcode = clean;
      m_backoffUntilEpoch = 0;
      m_lastHttpCode = 0;
      saveConfig();
      snprintf(m_uiStatusMsg, sizeof(m_uiStatusMsg), clean.length() > 8 ? "Chipcode saved" : "Not configured");
      uiRevision++;
    }
  }

  void cycleOrbitDays() {
    if (m_orbitDays == 1) m_orbitDays = 3;
    else if (m_orbitDays == 3) m_orbitDays = 7;
    else if (m_orbitDays == 7) m_orbitDays = 14;
    else m_orbitDays = 1;
    saveConfig();
    uiRevision++;
  }

  void setOrbitDays(uint8_t days) {
    if (days != 1 && days != 3 && days != 7 && days != 14) days = 7;
    m_orbitDays = days;
    saveConfig();
    uiRevision++;
  }

  void setAutoSync(bool en) {
    m_autoSync = en;
    saveConfig();
    uiRevision++;
  }

  void setMonthlyDownloads(uint16_t count) {
    m_dlCountMonth = count;
    uint32_t now = (uint32_t)time(nullptr);
    if (RtcClock::instance().liveUtcTrusted && now >= 1704067200UL) {
      struct tm cu = {}; time_t ct = (time_t)now; gmtime_r(&ct, &cu);
      m_dlMonthKey = (uint32_t)((cu.tm_year + 1900) * 12 + cu.tm_mon);
    }
    saveMeta();
    uiRevision++;
  }

  void clearCredentials() {
    m_ztpToken = "";
    m_chipcode = "";
    m_lastFetchEpoch = 0;
    m_backoffUntilEpoch = 0;
    m_lastHttpCode = 0;
    m_lastBytes = 0;
    m_bootInjectDone = false;
    m_forceFetch = false;
    if (sdOk) {
      if (SD_MMC.exists(CACHE_PATH)) SD_MMC.remove(CACHE_PATH);
      if (SD_MMC.exists(TEMP_PATH)) SD_MMC.remove(TEMP_PATH);
    }
    saveConfig();
    saveMeta();
    snprintf(m_uiStatusMsg, sizeof(m_uiStatusMsg), "Cleared");
    uiRevision++;
  }

  // Persists approximate home/last fix (>5 km drift threshold) for POS_LLH aiding.
  void recordFixLocation(double lat, double lon, float altM) {
    if (!isfinite(lat) || !isfinite(lon) || (lat == 0.0 && lon == 0.0)) return;
    if (m_hasLastFix) {
      double dLat = fabs(lat - (double)m_lastLat);
      double dLon = fabs(lon - (double)m_lastLon);
      if (dLat < 0.045 && dLon < 0.045) return; // <~5 km: skip flash write
    }
    m_hasLastFix = true;
    m_lastLat = (float)lat;
    m_lastLon = (float)lon;
    m_lastAltM = isfinite(altM) ? altM : 0.0f;
    Preferences p;
    if (p.begin("assistnow", false)) {
      p.putBool("hasFix", true);
      p.putFloat("fixLat", m_lastLat);
      p.putFloat("fixLon", m_lastLon);
      p.putFloat("fixAlt", m_lastAltM);
      p.end();
    }
  }

  void requestDownload(bool force = false) {
    if (!isConfigured()) {
      snprintf(m_uiStatusMsg, sizeof(m_uiStatusMsg), "Enter Token first");
      uiRevision++;
      return;
    }
    if (force) {
      m_forceFetch = true;
      m_backoffUntilEpoch = 0;
      snprintf(m_uiStatusMsg, sizeof(m_uiStatusMsg), isProvisioned() ? "Sync queued..." : "ZTP queued...");
      uiRevision++;
    }
  }

  void requestInject() {
    m_injectRequested = true;
  }

  void update(bool wifiConnected, bool networkBusy, bool activeOrWaitingGps) {
    uint32_t now = (uint32_t)time(nullptr);
    bool timeOk = RtcClock::instance().liveUtcTrusted && (now >= 1704067200UL);

    // Roll monthly download counter forward cleanly when UTC enters a new calendar month
    if (timeOk) {
      struct tm cu = {}; time_t ct = (time_t)now; gmtime_r(&ct, &cu);
      uint32_t curMonthKey = (uint32_t)((cu.tm_year + 1900) * 12 + cu.tm_mon);
      if (m_dlMonthKey != 0 && curMonthKey != m_dlMonthKey) {
        m_dlCountMonth = 0;
        m_dlMonthKey = curMonthKey;
        saveMeta();
      } else if (m_dlMonthKey == 0) {
        m_dlMonthKey = curMonthKey;
      }
    }

    // 1. Commit any completed Core 1 download/ZTP to NVS & SD_MMC (Core 1 owns SD_MMC exclusively)
    if (m_dlResultReady) {
      m_dlResultReady = false;
      m_lastHttpCode = m_stagedHttpCode;
      if (m_lastHttpCode == HTTP_CODE_OK && (!m_taskNeedZtp || m_stagedSuccess)) {
        // Count completed orbit download against Thingstream's 300/month evaluation quota
        if (m_dlCountMonth < 65535) m_dlCountMonth++;
        saveMeta();
      }

      if (m_stagedZtpOk && strlen(m_stagedChipcode) > 8) {
        m_chipcode = String(m_stagedChipcode);
        saveConfig();
        Serial.printf("AssistNow: ZTP provisioned chipcode (%s)\n", m_chipcode.c_str());
      }

      if (m_stagedSuccess && m_stagedBuf && m_stagedLen >= 8192 && sdOk) {
        if (SD_MMC.exists(TEMP_PATH)) SD_MMC.remove(TEMP_PATH);
        File f = SD_MMC.open(TEMP_PATH, FILE_WRITE);
        size_t written = 0;
        if (f) {
          written = f.write(m_stagedBuf, m_stagedLen);
          f.close();
        }
        if (written == m_stagedLen) {
          if (SD_MMC.exists(CACHE_PATH)) SD_MMC.remove(CACHE_PATH);
          if (SD_MMC.rename(TEMP_PATH, CACHE_PATH)) {
            m_lastFetchEpoch = timeOk ? now : m_lastFetchEpoch;
            m_lastBytes = (uint32_t)m_stagedLen;
            m_backoffUntilEpoch = 0;
            saveMeta();
            m_injectRequested = true; // Apply newly downloaded orbits
            snprintf(m_uiStatusMsg, sizeof(m_uiStatusMsg), "Synced (%u KB)", (unsigned)(m_lastBytes / 1024));
            Serial.printf("AssistNow: Saved %lu bytes to %s\n", (unsigned long)m_lastBytes, CACHE_PATH);
          }
        }
      } else {
        uint32_t waitSec = (m_lastHttpCode == 429) ? BACKOFF_429_SEC : BACKOFF_ERR_SEC;
        if (timeOk) {
          m_backoffUntilEpoch = now + waitSec;
        }
        saveMeta();
        if (m_lastHttpCode == 429) snprintf(m_uiStatusMsg, sizeof(m_uiStatusMsg), "Quota limit (429)");
        else if (m_lastHttpCode == 401 || m_lastHttpCode == 403) snprintf(m_uiStatusMsg, sizeof(m_uiStatusMsg), "Invalid token");
        else if (m_lastHttpCode == -2) snprintf(m_uiStatusMsg, sizeof(m_uiStatusMsg), "GPS probe timeout");
        else snprintf(m_uiStatusMsg, sizeof(m_uiStatusMsg), "Sync err (%ld)", (long)m_lastHttpCode);
        Serial.printf("AssistNow: Fetch/ZTP failed (HTTP %ld), backoff %luh\n",
                      (long)m_lastHttpCode, (unsigned long)(waitSec / 3600UL));
      }
      if (m_stagedBuf) {
        heap_caps_free(m_stagedBuf);
        m_stagedBuf = nullptr;
      }
      m_stagedLen = 0;
      m_forceFetch = false;
      uiRevision++;
    }

    // 2. Start Core 1 background provision/download ONLY when configured, idle, Wi-Fi connected, and stale
    bool sdHasCache = sdOk && SD_MMC.exists(CACHE_PATH);
    bool needZtp = (m_chipcode.length() <= 8 && m_ztpToken.length() > 8);
    bool cacheExpired = needZtp || !sdHasCache || (m_lastFetchEpoch == 0) ||
                        (timeOk && now > m_lastFetchEpoch && (now - m_lastFetchEpoch) >= REFRESH_INTERVAL_SEC);
    bool pastBackoff = !timeOk || (now >= m_backoffUntilEpoch);
    bool allowAuto = m_forceFetch || (m_autoSync && cacheExpired && pastBackoff);

    if (isConfigured() && !m_dlRunning && !m_dlResultReady && m_injState != INJ_STREAMING &&
        sdOk && wifiConnected && !networkBusy && !activeOrWaitingGps && timeOk && allowAuto) {
      startDownloadTask(needZtp);
    }

    // 3. Auto-trigger boot injection once valid UTC time + SD cache + UART settled
    if (!m_bootInjectDone && m_injState == INJ_IDLE && isConfigured() && sdHasCache && timeOk && millis() >= 2500UL) {
      bool cacheWithinHorizon = (m_lastFetchEpoch == 0) || (now <= m_lastFetchEpoch + MAX_VALID_AGE_SEC);
      if (cacheWithinHorizon) {
        m_injectRequested = true;
      } else {
        m_bootInjectDone = true;
        Serial.println("AssistNow: Cached orbits expired, awaiting Wi-Fi refresh");
      }
    }

    // 4. Advance non-blocking UART injector
    if (m_injectRequested && m_injState == INJ_IDLE && !m_dlRunning && sdHasCache && timeOk) {
      m_injectRequested = false;
      m_bootInjectDone = true;
      beginInjection();
    } else if (m_injState == INJ_STREAMING) {
      stepInjection();
    }
  }

  void printStatus(Print& out) {
    uint32_t now = (uint32_t)time(nullptr);
    bool exists = sdOk && SD_MMC.exists(CACHE_PATH);
    uint32_t fileSize = 0;
    if (exists) {
      File f = SD_MMC.open(CACHE_PATH, FILE_READ);
      if (f) { fileSize = (uint32_t)f.size(); f.close(); }
    }
    out.printf("ASSIST_CONFIGURED:%d ZTP_LEN:%u CHIPCODE_SET:%d DAYS:%u AUTO:%d\n",
               (int)isConfigured(), (unsigned)m_ztpToken.length(), (int)isProvisioned(),
               (unsigned)m_orbitDays, (int)m_autoSync);
    out.printf("ASSIST_CACHE:%d SIZE:%lu DL_MONTH:%u/%u\n",
               (int)exists, (unsigned long)fileSize,
               (unsigned)m_dlCountMonth, (unsigned)MONTHLY_QUOTA_LIMIT);
    out.printf("ASSIST_FETCH_EPOCH:%lu AGE_H:%ld\n",
               (unsigned long)m_lastFetchEpoch,
               (m_lastFetchEpoch > 0 && now > m_lastFetchEpoch) ? (long)((now - m_lastFetchEpoch) / 3600UL) : -1L);
    out.printf("ASSIST_LAST_HTTP:%ld BACKOFF_EPOCH:%lu\n",
               (long)m_lastHttpCode, (unsigned long)m_backoffUntilEpoch);
    out.printf("ASSIST_DL_RUNNING:%d INJ_STATE:%d INJ_FRAMES:%lu\n",
               (int)m_dlRunning, (int)m_injState, (unsigned long)m_injFramesSent);
    out.printf("ASSIST_MGA_ACK_OK:%lu FAIL:%lu LAST_INFO:%u\n",
               (unsigned long)geprcGps.mgaAckOkCount,
               (unsigned long)geprcGps.mgaAckFailCount,
               (unsigned)geprcGps.lastMgaAckInfoCode);
    out.printf("ASSIST_LAST_FIX:%d %.5f,%.5f\n",
               (int)m_hasLastFix, m_lastLat, m_lastLon);
  }

private:
  AssistNowService() = default;

  String   m_ztpToken = "";
  String   m_chipcode = "";
  uint8_t  m_orbitDays = 7;
  bool     m_autoSync = true;
  uint32_t m_lastFetchEpoch = 0;
  uint32_t m_backoffUntilEpoch = 0;
  int32_t  m_lastHttpCode = 0;
  uint32_t m_lastBytes = 0;
  uint32_t m_dlMonthKey = 0;
  uint16_t m_dlCountMonth = 0;
  bool     m_hasLastFix = false;
  float    m_lastLat = 0.0f;
  float    m_lastLon = 0.0f;
  float    m_lastAltM = 0.0f;

  char     m_uiStatusMsg[32] = "";
  char     m_taskToken[72] = {0};
  char     m_taskChipcode[72] = {0};
  char     m_ztpUniqHex[96] = {0};
  char     m_ztpMonHex[512] = {0};
  uint8_t  m_taskDays = 7;
  bool     m_taskNeedZtp = false;

  volatile bool m_dlRunning = false;
  volatile bool m_dlResultReady = false;
  volatile bool m_stagedSuccess = false;
  volatile bool m_stagedZtpOk = false;
  volatile int32_t m_stagedHttpCode = 0;
  char     m_stagedChipcode[72] = {0};
  uint8_t* m_stagedBuf = nullptr;
  size_t   m_stagedLen = 0;
  bool     m_forceFetch = false;

  InjectState m_injState = INJ_IDLE;
  bool     m_bootInjectDone = false;
  bool     m_injectRequested = false;
  uint8_t* m_injBuf = nullptr;
  size_t   m_injLen = 0;
  size_t   m_injOffset = 0;
  uint32_t m_lastChunkMs = 0;
  uint32_t m_injFramesSent = 0;

  void saveConfig() {
    Preferences p;
    if (p.begin("assistnow", false)) {
      p.putString("ztpToken", m_ztpToken);
      p.putString("chipcode", m_chipcode);
      p.putUChar("orbitDays", m_orbitDays);
      p.putBool("autoSync", m_autoSync);
      p.end();
    }
  }

  void saveMeta() {
    Preferences p;
    if (p.begin("assistnow", false)) {
      p.putULong("fetchEp", m_lastFetchEpoch);
      p.putULong("backoffEp", m_backoffUntilEpoch);
      p.putLong("lastHttp", m_lastHttpCode);
      p.putULong("lastBytes", m_lastBytes);
      p.putULong("dlMonth", m_dlMonthKey);
      p.putUShort("dlCount", m_dlCountMonth);
      p.end();
    }
  }

  static bool verifyUbxStream(const uint8_t* buf, size_t len) {
    if (!buf || len < 8192) return false;
    size_t i = 0;
    uint32_t frames = 0;
    while (i + 8 <= len) {
      if (buf[i] != 0xB5 || buf[i + 1] != 0x62) return false;
      uint16_t pLen = (uint16_t)buf[i + 4] | ((uint16_t)buf[i + 5] << 8);
      if (pLen > 1024 || i + 8 + pLen > len) return false;
      uint8_t ckA = 0, ckB = 0;
      for (size_t k = 2; k < 6 + (size_t)pLen; k++) {
        ckA += buf[i + k];
        ckB += ckA;
      }
      if (ckA != buf[i + 6 + pLen] || ckB != buf[i + 7 + pLen]) return false;
      frames++;
      i += 8 + pLen;
    }
    return (i == len && frames > 20);
  }

  static void encodeHex(const uint8_t* src, uint16_t len, char* dst, size_t dstCap) {
    size_t w = 0;
    for (uint16_t i = 0; i < len && (w + 2) < dstCap; i++) {
      snprintf(dst + w, 3, "%02X", src[i]);
      w += 2;
    }
    dst[w] = '\0';
  }

  void startDownloadTask(bool needZtp) {
    m_forceFetch = false;
    m_taskNeedZtp = needZtp;
    strncpy(m_taskToken, m_ztpToken.c_str(), sizeof(m_taskToken) - 1);
    m_taskToken[sizeof(m_taskToken) - 1] = '\0';
    strncpy(m_taskChipcode, m_chipcode.c_str(), sizeof(m_taskChipcode) - 1);
    m_taskChipcode[sizeof(m_taskChipcode) - 1] = '\0';
    m_taskDays = m_orbitDays;
    m_stagedZtpOk = false;
    m_stagedChipcode[0] = '\0';
    m_ztpUniqHex[0] = '\0';
    m_ztpMonHex[0] = '\0';

    if (needZtp) {
      // Poll GPS UART on Core 1 before spawning network task (Core 1 owns gpsSerial)
      uint8_t frame[256];
      uint16_t fLen = 0;
      geprcGps.assistInjectActive = true;
      bool gotUniq = geprcGps.pollUbxFrame(gpsSerial, 0x27, 0x03, frame, sizeof(frame), fLen, 900);
      if (gotUniq && fLen >= 17) encodeHex(frame, fLen, m_ztpUniqHex, sizeof(m_ztpUniqHex));
      bool gotMon = geprcGps.pollUbxFrame(gpsSerial, 0x0A, 0x04, frame, sizeof(frame), fLen, 900);
      if (gotMon && fLen >= 48) encodeHex(frame, fLen, m_ztpMonHex, sizeof(m_ztpMonHex));
      geprcGps.assistInjectActive = false;

      if (strlen(m_ztpUniqHex) < 16 || strlen(m_ztpMonHex) < 64) {
        m_stagedSuccess = false;
        m_stagedHttpCode = -2;
        m_dlResultReady = true;
        return;
      }
      snprintf(m_uiStatusMsg, sizeof(m_uiStatusMsg), "Provisioning...");
    } else {
      snprintf(m_uiStatusMsg, sizeof(m_uiStatusMsg), "Syncing %ud...", (unsigned)m_taskDays);
    }

    m_dlRunning = true;
    uiRevision++;
    BaseType_t res = xTaskCreatePinnedToCore(
      downloadTaskEntry,
      "assistNowDL",
      10240,
      this,
      1,    // Low priority
      nullptr,
      1     // Pinned to Core 1 so Core 0 ANT+ TDMA engine is untouched
    );
    if (res != pdPASS) {
      m_dlRunning = false;
    }
  }

  static void downloadTaskEntry(void* param) {
    AssistNowService* self = (AssistNowService*)param;
    self->runDownload();
    self->m_dlRunning = false;
    vTaskDelete(nullptr);
  }

  void runDownload() {
    TlsSessionGuard tls(5000UL, 32768UL, 3);
    if (!tls.locked()) {
      Serial.println("AssistNow: TLS busy or low internal RAM, deferring download");
      m_stagedSuccess = false;
      m_stagedHttpCode = -3;
      m_dlResultReady = true;
      return;
    }
    VerifiedClient client;
    client.setTimeout(15);

    char activeChipcode[72] = {0};
    strncpy(activeChipcode, m_taskChipcode, sizeof(activeChipcode) - 1);

    // Step 1: Perform Thingstream ZTP provisioning if chipcode is not yet stored
    if (m_taskNeedZtp || strlen(activeChipcode) <= 8) {
      HTTPClient ztpHttp;
      int ztpCode = -1;
      if (ztpHttp.begin(client, "https://api.thingstream.io/ztp/assistnow/credentials")) {
        ztpHttp.addHeader("Content-Type", "application/json");
        ztpHttp.setTimeout(15000);
        JsonDocument req;
        req["token"] = m_taskToken;
        JsonObject msgs = req["messages"].to<JsonObject>();
        msgs["UBX-SEC-UNIQID"] = m_ztpUniqHex;
        msgs["UBX-MON-VER"]    = m_ztpMonHex;
        String payload;
        serializeJson(req, payload);
        ztpCode = ztpHttp.POST(payload);
        if (ztpCode == HTTP_CODE_OK) {
          String respStr = ztpHttp.getString();
          JsonDocument resDoc;
          if (!deserializeJson(resDoc, respStr) && resDoc["chipcode"].is<const char*>()) {
            const char* cc = resDoc["chipcode"].as<const char*>();
            if (cc && strlen(cc) > 8) {
              strncpy(activeChipcode, cc, sizeof(activeChipcode) - 1);
              strncpy(m_stagedChipcode, cc, sizeof(m_stagedChipcode) - 1);
              m_stagedZtpOk = true;
            }
          }
        }
        ztpHttp.end();
      }
      if (!m_stagedZtpOk || strlen(activeChipcode) <= 8) {
        m_stagedSuccess = false;
        m_stagedHttpCode = ztpCode;
        m_dlResultReady = true;
        return;
      }
    }

    // Step 2: Download uporb_<days>,ualm into PSRAM
    uint8_t* buf = (uint8_t*)heap_caps_malloc(MAX_ORBIT_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!buf) buf = (uint8_t*)malloc(MAX_ORBIT_BYTES);
    if (!buf) {
      m_stagedSuccess = false;
      m_stagedHttpCode = -1;
      m_dlResultReady = true;
      return;
    }

    HTTPClient http;
    char url[256];
    snprintf(url, sizeof(url),
             "https://assistnow.services.u-blox.com/GetAssistNowData.ashx?chipcode=%s&gnss=gps,glo,gal,bds&data=uporb_%u,ualm",
             activeChipcode, (unsigned)m_taskDays);

    bool ok = false;
    int code = -1;
    size_t totalRead = 0;

    if (http.begin(client, url)) {
      http.setTimeout(15000);
      code = http.GET();
      if (code == HTTP_CODE_OK) {
        WiFiClient* stream = http.getStreamPtr();
        int contentLen = http.getSize();
        uint32_t lastByteMs = millis();
        while (http.connected() && (contentLen < 0 || totalRead < (size_t)contentLen)) {
          size_t avail = stream ? stream->available() : 0;
          if (avail > 0) {
            size_t space = MAX_ORBIT_BYTES - totalRead;
            if (space == 0) { totalRead = 0; break; }
            size_t toRead = (avail > 1024) ? 1024 : avail;
            if (toRead > space) toRead = space;
            int n = stream->readBytes(buf + totalRead, toRead);
            if (n > 0) {
              totalRead += (size_t)n;
              lastByteMs = millis();
            }
          } else {
            if (millis() - lastByteMs > 8000) break;
            vTaskDelay(pdMS_TO_TICKS(5));
          }
          if (contentLen > 0 && totalRead >= (size_t)contentLen) break;
        }
        ok = verifyUbxStream(buf, totalRead);
      }
      http.end();
    }

    if (ok) {
      m_stagedBuf = buf;
      m_stagedLen = totalRead;
      m_stagedSuccess = true;
    } else {
      heap_caps_free(buf);
      m_stagedBuf = nullptr;
      m_stagedLen = 0;
      m_stagedSuccess = false;
    }
    m_stagedHttpCode = code;
    m_dlResultReady = true;
  }

  void beginInjection() {
    File f = SD_MMC.open(CACHE_PATH, FILE_READ);
    if (!f) { m_injState = INJ_IDLE; return; }
    size_t sz = f.size();
    if (sz < 64 || sz > MAX_ORBIT_BYTES) {
      f.close();
      m_injState = INJ_IDLE;
      return;
    }
    uint8_t* buf = (uint8_t*)heap_caps_malloc(sz, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!buf) buf = (uint8_t*)malloc(sz);
    if (!buf) {
      f.close();
      m_injState = INJ_IDLE;
      return;
    }
    size_t got = f.read(buf, sz);
    f.close();
    if (got != sz) {
      heap_caps_free(buf);
      m_injState = INJ_IDLE;
      return;
    }

    m_injBuf = buf;
    m_injLen = sz;
    m_injOffset = 0;
    m_injFramesSent = 0;
    m_lastChunkMs = millis();
    geprcGps.assistInjectActive = true;
    geprcGps.mgaAckOkCount = 0;
    geprcGps.mgaAckFailCount = 0;

    geprcGps.enableMgaAck(gpsSerial);
    geprcGps.sendMgaIniTimeUtc(gpsSerial, time(nullptr), 10);
    if (m_hasLastFix) {
      geprcGps.sendMgaIniPosLlh(gpsSerial, m_lastLat, m_lastLon, m_lastAltM, 1000000UL);
    }

    m_injState = INJ_STREAMING;
    Serial.printf("AssistNow: Starting paced UART injection (%lu bytes)\n", (unsigned long)m_injLen);
  }

  void stepInjection() {
    uint32_t nowMs = millis();
    if (nowMs - m_lastChunkMs < 15UL) return;
    m_lastChunkMs = nowMs;

    size_t burstBytes = 0;
    while (m_injOffset + 8 <= m_injLen && burstBytes < 256) {
      if (m_injBuf[m_injOffset] != 0xB5 || m_injBuf[m_injOffset + 1] != 0x62) {
        m_injOffset++;
        continue;
      }
      uint8_t cls = m_injBuf[m_injOffset + 2];
      uint8_t id  = m_injBuf[m_injOffset + 3];
      uint16_t pLen = (uint16_t)m_injBuf[m_injOffset + 4] | ((uint16_t)m_injBuf[m_injOffset + 5] << 8);
      size_t frameLen = 8 + (size_t)pLen;
      if (m_injOffset + frameLen > m_injLen) {
        m_injOffset = m_injLen;
        break;
      }
      if (!(cls == 0x13 && id == 0x40)) {
        gpsSerial.write(m_injBuf + m_injOffset, frameLen);
        burstBytes += frameLen;
        m_injFramesSent++;
      }
      m_injOffset += frameLen;
    }

    if (m_injOffset + 8 > m_injLen) {
      heap_caps_free(m_injBuf);
      m_injBuf = nullptr;
      m_injLen = 0;
      m_injOffset = 0;
      geprcGps.assistInjectActive = false;
      m_injState = INJ_IDLE;
      uiRevision++;
      Serial.printf("AssistNow: UART injection complete (%lu frames)\n", (unsigned long)m_injFramesSent);
    }
  }
};
