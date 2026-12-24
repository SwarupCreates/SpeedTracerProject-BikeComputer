#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <SD_MMC.h>
#include <esp_heap_caps.h>
#include <time.h>

extern bool sdOk;
extern uint32_t uiRevision;

// Direct Strava API v3 uploader with automatic OAuth2 refresh_token renewal.
// Runs HTTPS calls on Core 1 so Core 0 BLE/ANT+ TDMA stacks stay undisturbed and
// Core 1 main loop retains exclusive SD_MMC ownership.
class StravaSyncService {
public:
  enum UploadState : uint8_t {
    UP_IDLE = 0,
    UP_UPLOADING,
    UP_SUCCEEDED,
    UP_FAILED
  };

  static StravaSyncService& instance() {
    static StravaSyncService inst;
    return inst;
  }

  void begin() {
    Preferences p;
    if (p.begin("strava", true)) {
      m_clientId     = p.getString("clientId", "");
      m_clientSecret = p.getString("clientSec", "");
      m_refreshToken = p.getString("refreshTok", "");
      m_accessToken  = p.getString("accessTok", "");
      m_expiresAt    = p.getULong("expiresAt", 0);
      m_autoSync     = p.getBool("autoSync", false);
      p.end();
    }
    m_clientId.trim();
    m_clientSecret.trim();
    m_refreshToken.trim();
    m_accessToken.trim();
  }

  bool hasAuthConfig() const {
    return (m_clientId.length() > 0 && m_clientSecret.length() > 0 && m_refreshToken.length() > 0);
  }
  String getClientId() const { return m_clientId; }
  String getClientSecret() const { return m_clientSecret; }
  String getRefreshToken() const { return m_refreshToken; }
  bool getAutoSync() const { return m_autoSync; }
  UploadState getUploadState() const { return m_uploadState; }
  uint8_t getProgress() const { return m_progress; }
  const char* getStatusMsg() const { return m_statusMsg; }
  bool isUploading() const { return m_uploading; }

  static String formatPreview(const String& val, const char* emptyLbl = "Tap to set") {
    if (val.length() == 0) return String(emptyLbl);
    if (val.length() <= 10) return val;
    return val.substring(0, 4) + ".." + val.substring(val.length() - 4);
  }

  String getCredential(uint8_t idx) const {
    if (idx == 0) return m_clientId;
    if (idx == 1) return m_clientSecret;
    return m_refreshToken;
  }

  void setCredential(uint8_t idx, const String& rawVal) {
    String clean = rawVal;
    clean.trim();
    bool changed = false;
    if (idx == 0 && clean != m_clientId) { m_clientId = clean; changed = true; }
    else if (idx == 1 && clean != m_clientSecret) { m_clientSecret = clean; changed = true; }
    else if (idx == 2 && clean != m_refreshToken) { m_refreshToken = clean; changed = true; }
    if (!changed) return;

    // Credentials changed: clear old access token so next sync fetches a fresh token
    m_accessToken = "";
    m_expiresAt = 0;
    saveCredentials();
    uiRevision++;
  }

  void setAutoSync(bool en) {
    m_autoSync = en;
    Preferences p;
    if (p.begin("strava", false)) {
      p.putBool("autoSync", en);
      p.end();
    }
    uiRevision++;
  }

  void resetUploadState() {
    if (!m_uploading) {
      m_uploadState = UP_IDLE;
      m_progress = 0;
      m_statusMsg[0] = '\0';
    }
  }

  bool isAccessTokenStale() const {
    if (m_accessToken.length() == 0) return true;
    time_t nowSec = time(nullptr);
    if (nowSec >= 1704067200) {
      if (m_expiresAt == 0 || (uint32_t)nowSec + 120UL >= m_expiresAt) return true;
    }
    return false;
  }

  // Must be called on Core 1 (reads .fit bytes into PSRAM on Core 1 before async upload task runs)
  bool startUpload(const String& fitPath, const char* sportHint = nullptr, const char* titleHint = nullptr) {
    if (m_uploading) return false;
    m_progress = 0;
    if (!hasAuthConfig()) {
      m_uploadState = UP_FAILED;
      snprintf(m_statusMsg, sizeof(m_statusMsg), "Set Strava Auth in Settings");
      uiRevision++;
      return false;
    }
    if (WiFi.status() != WL_CONNECTED) {
      m_uploadState = UP_FAILED;
      snprintf(m_statusMsg, sizeof(m_statusMsg), "Connect Wi-Fi first");
      uiRevision++;
      return false;
    }
    if (!sdOk || fitPath.length() == 0 || !SD_MMC.exists(fitPath)) {
      m_uploadState = UP_FAILED;
      snprintf(m_statusMsg, sizeof(m_statusMsg), "FIT file missing");
      uiRevision++;
      return false;
    }

    File f = SD_MMC.open(fitPath, FILE_READ);
    if (!f) {
      m_uploadState = UP_FAILED;
      snprintf(m_statusMsg, sizeof(m_statusMsg), "Cannot open FIT");
      uiRevision++;
      return false;
    }
    size_t fSize = f.size();
    if (fSize == 0 || fSize > 1024UL * 1024UL) {
      f.close();
      m_uploadState = UP_FAILED;
      snprintf(m_statusMsg, sizeof(m_statusMsg), fSize == 0 ? "Empty FIT file" : "FIT too large");
      uiRevision++;
      return false;
    }

    // Read the entire .fit into PSRAM on Core 1 main loop so the upload task
    // never accesses SD_MMC concurrently with loop() / SystemLogs.
    uint8_t* buf = (uint8_t*)heap_caps_malloc(fSize, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!buf) {
      f.close();
      m_uploadState = UP_FAILED;
      snprintf(m_statusMsg, sizeof(m_statusMsg), "Upload buffer unavailable");
      uiRevision++;
      return false;
    }
    size_t totalRead = 0;
    while (totalRead < fSize) {
      int n = f.read(buf + totalRead, min((size_t)4096, fSize - totalRead));
      if (n <= 0) break;
      totalRead += (size_t)n;
    }
    f.close();
    if (totalRead != fSize) {
      heap_caps_free(buf);
      m_uploadState = UP_FAILED;
      snprintf(m_statusMsg, sizeof(m_statusMsg), "FIT read failed");
      uiRevision++;
      return false;
    }
    m_sourcePath = fitPath;

    int slash = fitPath.lastIndexOf('/');
    String baseName = (slash >= 0) ? fitPath.substring(slash + 1) : fitPath;
    String lowBase = baseName;
    lowBase.toLowerCase();

    String resolvedSport = (sportHint && sportHint[0]) ? String(sportHint) : "";
    String resolvedTitle = (titleHint && titleHint[0]) ? String(titleHint) : "";

    String sumPath = fitPath;
    if (lowBase.endsWith(".fit")) sumPath = fitPath.substring(0, fitPath.length() - 4) + ".summary.json";
    if (SD_MMC.exists(sumPath)) {
      File sf = SD_MMC.open(sumPath, FILE_READ);
      if (sf) {
        JsonDocument sdoc;
        if (!deserializeJson(sdoc, sf)) {
          if (resolvedSport.length() == 0 && sdoc["sport"].is<const char*>()) {
            resolvedSport = String(sdoc["sport"].as<const char*>());
          }
          if (resolvedTitle.length() == 0 && sdoc["title"].is<const char*>()) {
            resolvedTitle = String(sdoc["title"].as<const char*>());
          }
        }
        sf.close();
      }
    }

    resolvedSport.toLowerCase();
    if (resolvedSport == "walk" || lowBase.startsWith("walk")) resolvedSport = "Walk";
    else if (resolvedSport == "run" || lowBase.startsWith("run")) resolvedSport = "Run";
    else resolvedSport = "Ride";
    if (resolvedTitle.length() == 0) {
      resolvedTitle = baseName;
      resolvedTitle.replace(".fit", "");
      resolvedTitle.replace("_", " ");
    }

    if (m_uploadBuf) {
      heap_caps_free(m_uploadBuf);
      m_uploadBuf = nullptr;
    }
    m_uploadBuf = buf;
    m_uploadLen = fSize;
    strncpy(m_taskClientId, m_clientId.c_str(), sizeof(m_taskClientId) - 1);
    m_taskClientId[sizeof(m_taskClientId) - 1] = '\0';
    strncpy(m_taskClientSecret, m_clientSecret.c_str(), sizeof(m_taskClientSecret) - 1);
    m_taskClientSecret[sizeof(m_taskClientSecret) - 1] = '\0';
    strncpy(m_taskRefreshTok, m_refreshToken.c_str(), sizeof(m_taskRefreshTok) - 1);
    m_taskRefreshTok[sizeof(m_taskRefreshTok) - 1] = '\0';
    strncpy(m_taskAccessTok, m_accessToken.c_str(), sizeof(m_taskAccessTok) - 1);
    m_taskAccessTok[sizeof(m_taskAccessTok) - 1] = '\0';
    m_taskExpiresAt = m_expiresAt;
    m_taskStale = isAccessTokenStale();
    m_taskTokenDirty = false;

    strncpy(m_taskFileName, baseName.c_str(), sizeof(m_taskFileName) - 1);
    m_taskFileName[sizeof(m_taskFileName) - 1] = '\0';
    strncpy(m_taskSport, resolvedSport.c_str(), sizeof(m_taskSport) - 1);
    m_taskSport[sizeof(m_taskSport) - 1] = '\0';
    strncpy(m_taskTitle, resolvedTitle.c_str(), sizeof(m_taskTitle) - 1);
    m_taskTitle[sizeof(m_taskTitle) - 1] = '\0';

    m_uploading = true;
    m_uploadState = UP_UPLOADING;
    m_progress = 6;
    snprintf(m_statusMsg, sizeof(m_statusMsg), m_taskStale ? "Checking Strava auth..." : "Connecting to Strava...");
    uiRevision++;

    Serial.printf("[STRAVA] startUpload file=%s size=%u sport=%s stale=%d heap=%u maxAlloc=%u\n",
                  baseName.c_str(), (unsigned)fSize, resolvedSport.c_str(), (int)m_taskStale,
                  (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());

    BaseType_t res = xTaskCreatePinnedToCore(
      uploadTaskEntry,
      "stravaUpload",
      10240,
      this,
      1,
      nullptr,
      1
    );
    if (res != pdPASS) {
      heap_caps_free(m_uploadBuf);
      m_uploadBuf = nullptr;
      m_uploadLen = 0;
      m_uploading = false;
      m_uploadState = UP_FAILED;
      snprintf(m_statusMsg, sizeof(m_statusMsg), "Task spawn failed");
      uiRevision++;
      return false;
    }
    return true;
  }

  void printDebugStatus(Print& out) const {
    out.printf("STRAVA_STATUS: cfg=%d cid='%s' secSet=%d refSet=%d tokSet=%d auto=%d state=%d prog=%u msg='%s' heap=%u maxInt=%u dns0=%s\n",
               (int)hasAuthConfig(), m_clientId.c_str(),
               (int)(m_clientSecret.length() > 0), (int)(m_refreshToken.length() > 0),
               (int)(m_accessToken.length() > 0), (int)m_autoSync,
               (int)m_uploadState, (unsigned)m_progress, m_statusMsg,
               (unsigned)ESP.getFreeHeap(),
               (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
               WiFi.dnsIP(0).toString().c_str());
  }

private:
  StravaSyncService() = default;

  String m_clientId = "";
  String m_clientSecret = "";
  String m_refreshToken = "";
  String m_accessToken = "";
  uint32_t m_expiresAt = 0;
  bool m_autoSync = false;

  volatile UploadState m_uploadState = UP_IDLE;
  volatile uint8_t m_progress = 0;
  volatile bool m_uploading = false;

  char m_statusMsg[64] = {0};
  char m_taskClientId[48] = {0};
  char m_taskClientSecret[72] = {0};
  char m_taskRefreshTok[96] = {0};
  char m_taskAccessTok[96] = {0};
  uint32_t m_taskExpiresAt = 0;
  bool m_taskStale = true;
  bool m_taskTokenDirty = false;
  char m_taskFileName[64] = {0};
  char m_taskSport[16] = {0};
  char m_taskTitle[64] = {0};
  String m_sourcePath;
  uint8_t* m_uploadBuf = nullptr;
  size_t m_uploadLen = 0;

  void saveCredentials() {
    Preferences p;
    if (p.begin("strava", false)) {
      p.putString("clientId", m_clientId);
      p.putString("clientSec", m_clientSecret);
      p.putString("refreshTok", m_refreshToken);
      p.putString("accessTok", m_accessToken);
      p.putULong("expiresAt", m_expiresAt);
      p.end();
    }
  }

  static void uploadTaskEntry(void* param) {
    StravaSyncService* self = (StravaSyncService*)param;
    // Pause esp32-ant hooks cleanly during TLS handshake + NVS token writes to prevent INT_WDT.
    stravaAntPause = true;
    uint32_t waitMs = millis();
    while (antRadioActive && (millis() - waitMs < 1500UL)) {
      vTaskDelay(pdMS_TO_TICKS(10));
    }
    {
      TlsSessionGuard tls(15000UL, 30720UL, 2);
      if (!tls.locked()) {
        self->setFail("TLS busy or low RAM");
      } else {
        self->runUpload();
      }
    }
    if (self->m_taskTokenDirty) {
      self->m_accessToken = String(self->m_taskAccessTok);
      self->m_refreshToken = String(self->m_taskRefreshTok);
      self->m_expiresAt = self->m_taskExpiresAt;
      self->saveCredentials();
    }
    stravaAntPause = false;
    if (self->m_uploadBuf) {
      heap_caps_free(self->m_uploadBuf);
      self->m_uploadBuf = nullptr;
    }
    self->m_uploadLen = 0;
    self->m_uploading = false;
    uiRevision++;
    vTaskDelete(nullptr);
  }

  static String urlEnc(const char* s) {
    static const char* hex = "0123456789ABCDEF";
    String out;
    if (!s) return out;
    for (size_t i = 0; s[i]; i++) {
      unsigned char c = (unsigned char)s[i];
      if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
        out += (char)c;
      } else {
        out += '%'; out += hex[c >> 4]; out += hex[c & 15];
      }
    }
    return out;
  }

  static String decodeChunkedBody(const String& raw) {
    String out;
    size_t pos = 0;
    while (pos < raw.length()) {
      int nl = raw.indexOf("\r\n", pos);
      if (nl < 0) break;
      String lenHex = raw.substring(pos, nl);
      int semi = lenHex.indexOf(';');
      if (semi >= 0) lenHex = lenHex.substring(0, semi);
      lenHex.trim();
      long chunkLen = strtol(lenHex.c_str(), nullptr, 16);
      if (chunkLen <= 0) break;
      pos = (size_t)nl + 2;
      size_t take = min((size_t)chunkLen, raw.length() - pos);
      out += raw.substring(pos, pos + take);
      pos += take + 2;
    }
    return out;
  }

  void setFail(const char* msg) {
    m_uploadState = UP_FAILED;
    String clean = msg ? String(msg) : String("Upload failed");
    Serial.printf("[STRAVA] FAIL raw: %s\n", clean.c_str());
    if (clean.indexOf("duplicate of") >= 0) {
      clean = "Already on Strava (duplicate)";
    } else {
      // Strip any inline HTML tags such as <a href=...>
      String stripped;
      bool inTag = false;
      for (size_t i = 0; i < clean.length(); i++) {
        char c = clean[i];
        if (c == '<') inTag = true;
        else if (c == '>') inTag = false;
        else if (!inTag) stripped += c;
      }
      clean = stripped;
      clean.trim();
      if (clean.length() == 0) clean = "Upload failed";
    }
    strncpy(m_statusMsg, clean.c_str(), sizeof(m_statusMsg) - 1);
    m_statusMsg[sizeof(m_statusMsg) - 1] = '\0';
  }

  bool refreshAccessToken(char* errOut, size_t errCap) {
    Serial.printf("[STRAVA] refreshAccessToken start heap=%u maxAlloc=%u\n",
                  (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
    VerifiedClient client;
    client.setTimeout(15);
    HTTPClient http;
    if (!http.begin(client, "https://www.strava.com/oauth/token")) {
      snprintf(errOut, errCap, "Auth connect failed");
      Serial.println("[STRAVA] Auth http.begin failed");
      return false;
    }
    http.setTimeout(15000);
    http.addHeader("Content-Type", "application/x-www-form-urlencoded");
    String body = "client_id=" + urlEnc(m_taskClientId) +
                  "&client_secret=" + urlEnc(m_taskClientSecret) +
                  "&refresh_token=" + urlEnc(m_taskRefreshTok) +
                  "&grant_type=refresh_token";
    int code = http.POST(body);
    String resp = (code > 0) ? http.getString() : "";
    http.end();
    Serial.printf("[STRAVA] oauth/token code=%d body=%s\n", code, resp.c_str());

    if (code != HTTP_CODE_OK) {
      JsonDocument edoc;
      if (!deserializeJson(edoc, resp) && edoc["message"].is<const char*>()) {
        snprintf(errOut, errCap, "%s", edoc["message"].as<const char*>());
      } else {
        snprintf(errOut, errCap, (code == 400 || code == 401) ? "Invalid Strava Auth" : "Auth err (%d)", code);
      }
      return false;
    }

    JsonDocument doc;
    if (deserializeJson(doc, resp) || !doc["access_token"].is<const char*>()) {
      snprintf(errOut, errCap, "Bad OAuth response");
      return false;
    }
    const char* newAccess = doc["access_token"] | "";
    const char* newRefresh = doc["refresh_token"] | "";
    uint32_t expAt = doc["expires_at"] | (uint32_t)0;
    if (strlen(newAccess) == 0) {
      snprintf(errOut, errCap, "Empty access token");
      return false;
    }
    strncpy(m_taskAccessTok, newAccess, sizeof(m_taskAccessTok) - 1);
    m_taskAccessTok[sizeof(m_taskAccessTok) - 1] = '\0';
    if (strlen(newRefresh) > 0) {
      strncpy(m_taskRefreshTok, newRefresh, sizeof(m_taskRefreshTok) - 1);
      m_taskRefreshTok[sizeof(m_taskRefreshTok) - 1] = '\0';
    }
    m_taskExpiresAt = expAt;
    m_taskTokenDirty = true;
    return true;
  }

  int postFitMultipart(String& outBody) {
    outBody = "";
    Serial.printf("[STRAVA] postFitMultipart start len=%u heap=%u maxAlloc=%u\n",
                  (unsigned)m_uploadLen, (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
    VerifiedClient client;
    client.setTimeout(20);
    if (!client.connect("www.strava.com", 443)) {
      char tlsErr[96] = {0};
      client.lastError(tlsErr, sizeof(tlsErr));
      Serial.printf("[STRAVA] TLS connect failed heap=%u maxAlloc=%u err=%s\n",
                    (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap(), tlsErr);
      return -1;
    }

    const char* boundary = "----SpeedTracerFitBoundary7d4a";
    String preamble;
    preamble.reserve(512);
    preamble += "--"; preamble += boundary; preamble += "\r\n";
    preamble += "Content-Disposition: form-data; name=\"data_type\"\r\n\r\nfit\r\n";
    preamble += "--"; preamble += boundary; preamble += "\r\n";
    preamble += "Content-Disposition: form-data; name=\"sport_type\"\r\n\r\n";
    preamble += m_taskSport; preamble += "\r\n";
    preamble += "--"; preamble += boundary; preamble += "\r\n";
    preamble += "Content-Disposition: form-data; name=\"name\"\r\n\r\n";
    preamble += m_taskTitle; preamble += "\r\n";
    preamble += "--"; preamble += boundary; preamble += "\r\n";
    preamble += "Content-Disposition: form-data; name=\"file\"; filename=\"";
    preamble += m_taskFileName;
    preamble += "\"\r\nContent-Type: application/octet-stream\r\n\r\n";

    String epilogue = "\r\n--";
    epilogue += boundary;
    epilogue += "--\r\n";

    size_t contentLen = preamble.length() + m_uploadLen + epilogue.length();

    String reqHdr;
    reqHdr.reserve(320);
    reqHdr += "POST /api/v3/uploads HTTP/1.1\r\n";
    reqHdr += "Host: www.strava.com\r\n";
    reqHdr += "User-Agent: SpeedTracer-ESP32/1.0\r\n";
    reqHdr += "Authorization: Bearer "; reqHdr += m_taskAccessTok; reqHdr += "\r\n";
    reqHdr += "Content-Type: multipart/form-data; boundary="; reqHdr += boundary; reqHdr += "\r\n";
    reqHdr += "Content-Length: "; reqHdr += String((unsigned long)contentLen); reqHdr += "\r\n";
    reqHdr += "Connection: close\r\n\r\n";

    m_progress = 20;
    snprintf(m_statusMsg, sizeof(m_statusMsg), "Sending FIT...");

    if (client.write((const uint8_t*)reqHdr.c_str(), reqHdr.length()) != reqHdr.length() ||
        client.write((const uint8_t*)preamble.c_str(), preamble.length()) != preamble.length()) {
      client.stop();
      return -2;
    }

    size_t sent = 0;
    if (!m_uploadBuf || m_uploadLen == 0) { client.stop(); return -3; }
    while (sent < m_uploadLen) {
      size_t chunk = min((size_t)2048, m_uploadLen - sent);
      for (size_t pos = 0; pos < chunk;) {
        size_t written = client.write(m_uploadBuf + sent + pos, chunk - pos);
        if (!written) { client.stop(); return -3; }
        pos += written;
      }
      sent += chunk;
      m_progress = (uint8_t)(20 + (sent * 55) / m_uploadLen);
      vTaskDelay(pdMS_TO_TICKS(2));
    }

    if (client.write((const uint8_t*)epilogue.c_str(), epilogue.length()) != epilogue.length()) {
      client.stop();
      return -4;
    }

    m_progress = 78;
    snprintf(m_statusMsg, sizeof(m_statusMsg), "Waiting Strava...");

    uint32_t waitStart = millis();
    while (client.connected() && !client.available() && (millis() - waitStart < 15000UL)) {
      vTaskDelay(pdMS_TO_TICKS(20));
    }
    if (!client.available()) {
      client.stop();
      return -5;
    }

    String statusLine = client.readStringUntil('\n');
    statusLine.trim();
    int httpCode = 0;
    int sp1 = statusLine.indexOf(' ');
    if (sp1 > 0) httpCode = statusLine.substring(sp1 + 1).toInt();

    bool isChunked = false;
    while (client.available() || client.connected()) {
      String hLine = client.readStringUntil('\n');
      hLine.trim();
      if (hLine.length() == 0) break;
      String hLow = hLine;
      hLow.toLowerCase();
      if (hLow.startsWith("transfer-encoding:") && hLow.indexOf("chunked") >= 0) {
        isChunked = true;
      }
    }

    String rawBody;
    uint32_t bodyStart = millis();
    while ((client.connected() || client.available()) && (millis() - bodyStart < 6000UL)) {
      while (client.available()) {
        char ch = (char)client.read();
        if (rawBody.length() < 2048) rawBody += ch;
        bodyStart = millis();
      }
      if (!client.connected()) break;
      vTaskDelay(pdMS_TO_TICKS(10));
    }
    client.stop();

    outBody = isChunked ? decodeChunkedBody(rawBody) : rawBody;
    if (outBody.length() == 0 && rawBody.length() > 0) outBody = rawBody;
    Serial.printf("[STRAVA] uploads resp http=%d body=%s\n", httpCode, outBody.c_str());
    return httpCode;
  }

  bool pollUploadStatus(uint64_t upId) {
    for (int attempt = 0; attempt < 4; attempt++) {
      m_progress = (uint8_t)(82 + attempt * 4);
      vTaskDelay(pdMS_TO_TICKS(1400));
      VerifiedClient pClient;
      pClient.setTimeout(8);
      HTTPClient pHttp;
      char pUrl[96];
      snprintf(pUrl, sizeof(pUrl), "https://www.strava.com/api/v3/uploads/%llu", (unsigned long long)upId);
      if (pHttp.begin(pClient, pUrl)) {
        pHttp.setTimeout(8000);
        pHttp.addHeader("Authorization", String("Bearer ") + m_taskAccessTok);
        int pc = pHttp.GET();
        if (pc == HTTP_CODE_OK) {
          String pb = pHttp.getString();
          Serial.printf("[STRAVA] poll %d body=%s\n", attempt, pb.c_str());
          JsonDocument pdoc;
          if (!deserializeJson(pdoc, pb)) {
            const char* pe = pdoc["error"] | "";
            if (pe[0] != '\0') {
              pHttp.end();
              setFail(pe);
              return true;
            }
            uint64_t pa = pdoc["activity_id"] | (uint64_t)0;
            if (pa > 0) {
              pHttp.end();
              m_progress = 100;
              m_uploadState = UP_SUCCEEDED;
              snprintf(m_statusMsg, sizeof(m_statusMsg), "Activity live on Strava");
              return true;
            }
          }
        }
        pHttp.end();
      }
    }
    return false;
  }

  void runUpload() {
    char errBuf[64] = {0};

    // 1. Pre-flight staleness check on last generated access token
    if (m_taskStale) {
      m_progress = 10;
      snprintf(m_statusMsg, sizeof(m_statusMsg), "Refreshing Strava key...");
      if (!refreshAccessToken(errBuf, sizeof(errBuf))) {
        setFail(errBuf);
        return;
      }
    }

    // 2. First upload attempt
    String body;
    int httpCode = postFitMultipart(body);

    // 3. If first upload failed due to unauthorized/expired token (401/403), renew token in background and retry once
    if (httpCode == 401 || httpCode == 403) {
      m_progress = 12;
      snprintf(m_statusMsg, sizeof(m_statusMsg), "Key stale, refreshing...");
      if (!refreshAccessToken(errBuf, sizeof(errBuf))) {
        setFail(errBuf);
        return;
      }
      m_progress = 16;
      snprintf(m_statusMsg, sizeof(m_statusMsg), "Retrying upload...");
      httpCode = postFitMultipart(body);
    }

    if (httpCode == -1) { setFail("Strava TLS connect failed"); return; }
    if (httpCode == -2 || httpCode == -3 || httpCode == -4) { setFail("Upload write failed"); return; }
    if (httpCode == -5) { setFail("Strava response timeout"); return; }
    if (httpCode == 401 || httpCode == 403) { setFail("Strava Auth unauthorized"); return; }
    if (httpCode == 429) { setFail("Strava Rate Limit (429)"); return; }

    if (httpCode < 200 || httpCode >= 300) {
      JsonDocument edoc;
      if (!deserializeJson(edoc, body)) {
        const char* msg = edoc["message"] | "";
        const char* errField = edoc["errors"][0]["field"] | "";
        const char* errCode  = edoc["errors"][0]["code"]  | "";
        if (errField[0] && errCode[0]) {
          char detail[60];
          snprintf(detail, sizeof(detail), "%s: %s (%d)", errField, errCode, httpCode);
          setFail(detail);
          return;
        }
        if (msg[0]) {
          setFail(msg);
          return;
        }
      }
      char msgBuf[40];
      snprintf(msgBuf, sizeof(msgBuf), "HTTP Error %d", httpCode);
      setFail(msgBuf);
      return;
    }

    JsonDocument doc;
    if (!deserializeJson(doc, body)) {
      const char* errStr = doc["error"] | "";
      if (errStr[0] != '\0') {
        setFail(errStr);
        return;
      }
      uint64_t actId = doc["activity_id"] | (uint64_t)0;
      uint64_t upId  = doc["id"] | (uint64_t)0;
      if (actId > 0) {
        m_progress = 100;
        m_uploadState = UP_SUCCEEDED;
        snprintf(m_statusMsg, sizeof(m_statusMsg), "Activity live on Strava");
        return;
      }
      if (upId > 0 && pollUploadStatus(upId)) return;
    }

    m_progress = 100;
    m_uploadState = UP_SUCCEEDED;
    snprintf(m_statusMsg, sizeof(m_statusMsg), "Queued on Strava!");
  }
};
