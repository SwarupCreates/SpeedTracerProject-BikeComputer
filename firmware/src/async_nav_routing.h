#include "route_match.h"
#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <SD_MMC.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <math.h>

#ifndef BUZZER_PIN
#define BUZZER_PIN -1
#endif

// Forward declarations from firmware.cpp
struct RoutePoint;
struct NavState;
struct RideData;
class CycleDisplay;

extern RoutePoint* route;
extern int routeLen;
extern NavState nav;
extern RideData ride;
extern bool sdOk;
extern uint32_t uiRevision;
extern bool darkTheme;
extern uint16_t uiFg();
extern uint16_t uiBg();
extern void label(int x, int y, const String &text, int size, uint16_t color);
extern void centeredLabel(int x, int y, int w, const String &text, int size, uint16_t color);
extern int textWidth(const String &text, int size);
static void snapActiveRoute();
static float haversineKm(float la1, float lo1, float la2, float lo2);
static int bearingTo(float la1, float lo1, float la2, float lo2);

#define MAX_TURNS 32
#define MAX_SCANNED_WIFI 12
#define MAX_SAVED_WIFI 16

struct SavedWifiCredential {
  char ssid[33];
  char pass[65];
};

struct ScannedWifiInfo {
  char ssid[33];
  int8_t rssi;
  bool isSecure;
};

enum HandshakeState : uint8_t {
  HANDSHAKE_IDLE = 0,
  HANDSHAKE_RUNNING,
  HANDSHAKE_SUCCESS,
  HANDSHAKE_FAILED
};

enum NetConnState : uint8_t {
  NET_DISCONNECTED = 0,
  NET_SCANNING,
  NET_CONNECTING,
  NET_CONNECTED,
  NET_FETCHING_ROUTE,
  NET_ROUTE_SUCCESS,
  NET_FAILED
};

enum WorkerCommand : uint8_t {
  CMD_WORKER_NONE = 0,
  CMD_WORKER_CONNECT_WIFI,
  CMD_WORKER_DISCONNECT_WIFI,
  CMD_WORKER_SCAN_WIFI,
  CMD_WORKER_FETCH_ROUTE,
  CMD_WORKER_TEST_INTERNET,
  CMD_WORKER_AUTO_CONNECT_FOR_ROUTE
};

enum TurnManeuverType : uint8_t {
  MANEUVER_DEPART = 0,
  MANEUVER_STRAIGHT,
  MANEUVER_SLIGHT_RIGHT,
  MANEUVER_RIGHT,
  MANEUVER_SHARP_RIGHT,
  MANEUVER_SLIGHT_LEFT,
  MANEUVER_LEFT,
  MANEUVER_SHARP_LEFT,
  MANEUVER_UTURN,
  MANEUVER_ROUNDABOUT,
  MANEUVER_ARRIVE,
  MANEUVER_UNKNOWN
};

struct TurnInstruction {
  float lat;
  float lon;
  float distanceMeters;
  TurnManeuverType type;
  char streetName[36];
  char instruction[48];
};

struct TbtNavigationState {
  TurnInstruction turns[MAX_TURNS];
  uint8_t turnCount = 0;
  uint8_t currentTurnIndex = 0;
  float distToNextTurnM = 0.0f;
  bool navigating = false;
  bool turnAlertActive = false;
  uint32_t alertStartMs = 0;
  bool arrivedAlert = false;
  uint32_t lastCheckMs = 0;
};

class AsyncNavRouting {
public:
  static AsyncNavRouting& instance() {
    static AsyncNavRouting s_instance;
    return s_instance;
  }

  void begin() {
    if (m_taskHandle != nullptr) return;

    loadCredentials();

    // Spawn low-priority network worker task pinned to Core 0
    // ANT+ and Wi-Fi system tasks run at higher priorities on Core 0,
    // and Core 1 remains 100% dedicated to 60 FPS graphic rendering.
    BaseType_t res = xTaskCreatePinnedToCore(
        taskEntry,
        "net-nav-worker",
        16384,
        this,
        1, // Priority 1 (above idle, below radio stacks)
        &m_taskHandle,
        0  // Core 0
    );

    if (res == pdPASS) {
      Serial.println("AsyncNavRouting: Background network task initialized on Core 0");
    } else {
      Serial.println("AsyncNavRouting: Error initializing task on Core 0");
    }
  }

  // ── Wi-Fi Hotspot & SD-Card Credential Management (/wifi.json) ────────────

  void loadCredentials() {
    bool loadedFromSd = false;
    if (sdOk && SD_MMC.exists("/wifi.json")) {
      File f = SD_MMC.open("/wifi.json", "r");
      if (f) {
        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, f);
        f.close();
        if (!err && doc.is<JsonObject>()) {
          m_savedCredsCount = 0;
          for (JsonPair kv : doc.as<JsonObject>()) {
            if (m_savedCredsCount >= MAX_SAVED_WIFI) break;
            const char* s = kv.key().c_str();
            const char* p = kv.value().as<const char*>();
            if (s && strlen(s) > 0) {
              strncpy(m_savedCreds[m_savedCredsCount].ssid, s, sizeof(m_savedCreds[0].ssid) - 1);
              m_savedCreds[m_savedCredsCount].ssid[sizeof(m_savedCreds[0].ssid) - 1] = '\0';
              strncpy(m_savedCreds[m_savedCredsCount].pass, p ? p : "", sizeof(m_savedCreds[0].pass) - 1);
              m_savedCreds[m_savedCredsCount].pass[sizeof(m_savedCreds[0].pass) - 1] = '\0';
              m_savedCredsCount++;
            }
          }
          if (m_savedCredsCount > 0) {
            strncpy(m_hotspotSsid, m_savedCreds[0].ssid, sizeof(m_hotspotSsid) - 1);
            m_hotspotSsid[sizeof(m_hotspotSsid) - 1] = '\0';
            strncpy(m_hotspotPass, m_savedCreds[0].pass, sizeof(m_hotspotPass) - 1);
            m_hotspotPass[sizeof(m_hotspotPass) - 1] = '\0';
            loadedFromSd = true;
            Serial.printf("AsyncNavRouting: Loaded %d networks from /wifi.json on SD card\n", m_savedCredsCount);
          }
        }
      }
    }

    if (!loadedFromSd) {
      Preferences p;
      if (p.begin("hotspot", true)) {
        String s = p.getString("ssid", "iPhone");
        String pass = p.getString("pass", "");
        strncpy(m_hotspotSsid, s.c_str(), sizeof(m_hotspotSsid) - 1);
        m_hotspotSsid[sizeof(m_hotspotSsid) - 1] = '\0';
        strncpy(m_hotspotPass, pass.c_str(), sizeof(m_hotspotPass) - 1);
        m_hotspotPass[sizeof(m_hotspotPass) - 1] = '\0';
        p.end();

        if (m_hotspotSsid[0] != '\0') {
          m_savedCredsCount = 0;
          strncpy(m_savedCreds[0].ssid, m_hotspotSsid, sizeof(m_savedCreds[0].ssid) - 1);
          m_savedCreds[0].ssid[sizeof(m_savedCreds[0].ssid) - 1] = '\0';
          strncpy(m_savedCreds[0].pass, m_hotspotPass, sizeof(m_savedCreds[0].pass) - 1);
          m_savedCreds[0].pass[sizeof(m_savedCreds[0].pass) - 1] = '\0';
          m_savedCredsCount = 1;
        }
      }

      if (sdOk && m_savedCredsCount > 0) {
        saveCredentialsToSd();
      }
    }
  }

  void saveCredentialsToSd() {
    if (!sdOk) return;
    JsonDocument doc;
    if (SD_MMC.exists("/wifi.json")) {
      File rf = SD_MMC.open("/wifi.json", "r");
      if (rf) {
        deserializeJson(doc, rf);
        rf.close();
      }
    }
    for (int i = 0; i < m_savedCredsCount; i++) {
      doc[m_savedCreds[i].ssid] = m_savedCreds[i].pass;
    }
    File wf = SD_MMC.open("/wifi.json", "w");
    if (wf) {
      serializeJsonPretty(doc, wf);
      wf.close();
      Serial.println("AsyncNavRouting: Persisted Wi-Fi credentials to /wifi.json on SD");
    }
  }

  String getSavedPassword(const char* ssid) {
    if (!ssid || strlen(ssid) == 0) return "";
    for (int i = 0; i < m_savedCredsCount; i++) {
      if (strcmp(m_savedCreds[i].ssid, ssid) == 0) {
        return String(m_savedCreds[i].pass);
      }
    }
    if (sdOk && SD_MMC.exists("/wifi.json")) {
      File f = SD_MMC.open("/wifi.json", "r");
      if (f) {
        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, f);
        f.close();
        if (!err && doc.is<JsonObject>() && doc[ssid].is<const char*>()) {
          const char* p = doc[ssid].as<const char*>();
          setHotspotCredentials(ssid, p);
          return String(p);
        }
      }
    }
    if (strcmp(m_hotspotSsid, ssid) == 0 && strlen(m_hotspotPass) > 0) {
      return String(m_hotspotPass);
    }
    return "";
  }

  void setHotspotCredentials(const char* ssid, const char* pass) {
    if (!ssid || strlen(ssid) == 0) return;
    strncpy(m_hotspotSsid, ssid, sizeof(m_hotspotSsid) - 1);
    m_hotspotSsid[sizeof(m_hotspotSsid) - 1] = '\0';
    if (pass) {
      strncpy(m_hotspotPass, pass, sizeof(m_hotspotPass) - 1);
      m_hotspotPass[sizeof(m_hotspotPass) - 1] = '\0';
    } else {
      m_hotspotPass[0] = '\0';
    }

    bool found = false;
    for (int i = 0; i < m_savedCredsCount; i++) {
      if (strcmp(m_savedCreds[i].ssid, ssid) == 0) {
        strncpy(m_savedCreds[i].pass, m_hotspotPass, sizeof(m_savedCreds[i].pass) - 1);
        m_savedCreds[i].pass[sizeof(m_savedCreds[i].pass) - 1] = '\0';
        found = true;
        break;
      }
    }
    if (!found && m_savedCredsCount < MAX_SAVED_WIFI) {
      strncpy(m_savedCreds[m_savedCredsCount].ssid, ssid, sizeof(m_savedCreds[0].ssid) - 1);
      m_savedCreds[m_savedCredsCount].ssid[sizeof(m_savedCreds[0].ssid) - 1] = '\0';
      strncpy(m_savedCreds[m_savedCredsCount].pass, m_hotspotPass, sizeof(m_savedCreds[0].pass) - 1);
      m_savedCreds[m_savedCredsCount].pass[sizeof(m_savedCreds[0].pass) - 1] = '\0';
      m_savedCredsCount++;
    }

    Preferences p;
    if (p.begin("hotspot", false)) {
      p.putString("ssid", m_hotspotSsid);
      p.putString("pass", m_hotspotPass);
      p.end();
    }

    saveCredentialsToSd();
    Serial.printf("AsyncNavRouting: Saved credentials for SSID '%s' (SD & NVS)\n", m_hotspotSsid);
  }

  void setTargetCredentials(const char* ssid, const char* pass) {
    if (!ssid || strlen(ssid) == 0) return;
    strncpy(m_hotspotSsid, ssid, sizeof(m_hotspotSsid) - 1);
    m_hotspotSsid[sizeof(m_hotspotSsid) - 1] = '\0';
    if (pass) {
      strncpy(m_hotspotPass, pass, sizeof(m_hotspotPass) - 1);
      m_hotspotPass[sizeof(m_hotspotPass) - 1] = '\0';
    } else {
      m_hotspotPass[0] = '\0';
    }
  }

  const char* getHotspotSsid() const { return m_hotspotSsid; }

  void pauseAutoConnect(uint32_t durationMs = 30000) {
    m_manualDisconnectUntilMs = millis() + durationMs;
  }

  void requestConnectHotspot() {
    m_manualOff = false;
    m_keepOnline = true;
    m_wantQuietRadio = false;
    m_manualDisconnectUntilMs = 0;
    m_workerCmd = CMD_WORKER_CONNECT_WIFI;
  }

  void requestDisconnectHotspot() {
    m_keepOnline = false;
    m_manualOff = true;
    m_workerCmd = CMD_WORKER_DISCONNECT_WIFI;
  }

  void requestScanWifi() {
    if (m_netState == NET_CONNECTING || m_netState == NET_SCANNING) return;
    pauseAutoConnect(15000);
    m_wantQuietRadio = false;
    m_netState = NET_SCANNING;
    snprintf(m_statusMsg, sizeof(m_statusMsg), "Scanning...");
    m_workerCmd = CMD_WORKER_SCAN_WIFI;
    uiRevision++;
  }

  void setWorkoutQuietRadio(bool quiet) {
    // Explicit Connect stays alive while idle, but yields during ride/ANT+ scan so Wi-Fi and esp32-ant never collide.
    m_wantQuietRadio = quiet && (!m_keepOnline || rideStarted || antUiWantsScan());
  }

  void requestTestInternet() {
    m_handshakeState = HANDSHAKE_RUNNING;
    snprintf(m_handshakeMsg, sizeof(m_handshakeMsg), "Testing...");
    m_workerCmd = CMD_WORKER_TEST_INTERNET;
  }

  HandshakeState getHandshakeState() const { return m_handshakeState; }
  const char* getHandshakeMessage() const { return m_handshakeMsg; }
  int getInternetLatency() const { return m_internetLatencyMs; }
  void resetHandshake() {
    m_handshakeState = HANDSHAKE_IDLE;
    m_handshakeMsg[0] = '\0';
  }

  int getScannedCount() const { return m_scannedCount; }
  const ScannedWifiInfo& getScannedNetwork(int idx) const { return m_scannedNetworks[idx]; }

  void forgetCredentials(const char* ssid = nullptr) {
    const char* targetSsid = (ssid && strlen(ssid) > 0) ? ssid : m_hotspotSsid;
    if (!targetSsid || strlen(targetSsid) == 0) return;

    for (int i = 0; i < m_savedCredsCount; i++) {
      if (strcmp(m_savedCreds[i].ssid, targetSsid) == 0) {
        for (int j = i; j < m_savedCredsCount - 1; j++) {
          m_savedCreds[j] = m_savedCreds[j + 1];
        }
        m_savedCredsCount--;
        break;
      }
    }

    if (sdOk && SD_MMC.exists("/wifi.json")) {
      JsonDocument doc;
      File rf = SD_MMC.open("/wifi.json", "r");
      if (rf) {
        deserializeJson(doc, rf);
        rf.close();
      }
      if (doc.is<JsonObject>()) {
        doc.remove(targetSsid);
        File wf = SD_MMC.open("/wifi.json", "w");
        if (wf) {
          serializeJsonPretty(doc, wf);
          wf.close();
          Serial.printf("AsyncNavRouting: Removed '%s' from /wifi.json on SD card\n", targetSsid);
        }
      }
    }

    if (strcmp(m_hotspotSsid, targetSsid) == 0) {
      m_hotspotSsid[0] = '\0';
      m_hotspotPass[0] = '\0';
      Preferences p;
      if (p.begin("hotspot", false)) {
        p.remove("ssid");
        p.remove("pass");
        p.end();
      }
      requestDisconnectHotspot();
      m_netState = NET_DISCONNECTED;
      snprintf(m_statusMsg, sizeof(m_statusMsg), "Disconnected");
    }
  }

  bool isConnected() const {
    return (WiFi.status() == WL_CONNECTED);
  }

  bool isBootAutoConnectPending() const {
    return !m_manualOff && m_savedCredsCount > 0 && WiFi.status() != WL_CONNECTED &&
           (m_lastAutoScanMs == 0 || m_bootRetriesLeft > 0 ||
            m_netState == NET_CONNECTING || m_netState == NET_SCANNING);
  }

  NetConnState getNetworkState() const { return m_netState; }

  const char* getStatusMessage() const { return m_statusMsg; }
  const char* getRouteStatusMessage() const { return m_routeStatusMsg; }
  uint32_t getErrorExpiryMs() const { return m_routeErrorExpiryMs; }
  bool hasNoConnectableNetwork() const { return m_noConnectableNetFound; }
  void clearNoConnectableNetwork() { m_noConnectableNetFound = false; }
  void clearError() {
    if(m_isFetchingRoute)return;
    rerouting=false;
    m_routeErrorExpiryMs = 0;
    m_noConnectableNetFound = false;
    if (m_netState == NET_FAILED) {
      m_netState = (WiFi.status() == WL_CONNECTED) ? NET_CONNECTED : NET_DISCONNECTED;
    }
  }

  // Keep DHCP active when switching between LANs. Only change DNS on lookup failure.
  void ensurePublicDns() {
    auto sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (!sta || WiFi.status() != WL_CONNECTED) return;
    esp_netif_dns_info_t dns{};
    dns.ip.type = ESP_IPADDR_TYPE_V4;
    dns.ip.u_addr.ip4.addr = uint32_t(IPAddress(8,8,8,8));
    esp_netif_set_dns_info(sta, ESP_NETIF_DNS_MAIN, &dns);
  }

  // ── Route Discovery (Asynchronous over Wi-Fi Hotspot) ─────────────────────

  void requestRoute(float destLat, float destLon) {
    if(m_isFetchingRoute)return;
    rerouting=false;
    m_routeErrorExpiryMs = 0;
    m_noConnectableNetFound = false;
    if (ride.gpsFixed && isfinite(ride.lat) && ride.lat != 0.0f) {
      m_originLat = ride.lat;
      m_originLon = ride.lon;
    } else if (isfinite(ride.lat) && ride.lat != 0.0f) {
      m_originLat = ride.lat;
      m_originLon = ride.lon;
    } else {
      m_netState = NET_FAILED;
      m_routeErrorExpiryMs = millis() + 4000;
      snprintf(m_routeStatusMsg, sizeof(m_routeStatusMsg), "No GPS Fix");
      uiRevision++;
      return;
    }

    m_destLat = destLat;
    m_destLon = destLon;

    // Ensure origin and destination are distinct points (offset slightly if under 10 meters so OSRM routes)
    float distKm = haversineKm(m_originLat, m_originLon, m_destLat, m_destLon);
    if (distKm < 0.01f) {
      m_destLat += 0.0005f;
      m_destLon += 0.0005f;
    }

    m_isFetchingRoute = true;
    m_netState = NET_FETCHING_ROUTE;

    if (WiFi.status() == WL_CONNECTED) {
      snprintf(m_routeStatusMsg, sizeof(m_routeStatusMsg), "1/3: Connecting...");
      m_workerCmd = CMD_WORKER_FETCH_ROUTE;
    } else {
      m_wantQuietRadio = false;
      m_manualOff = false;
      m_manualDisconnectUntilMs = 0;
      m_pendingRouteFetch = true;
      m_routeNetSearchStartMs = millis();
      snprintf(m_routeStatusMsg, sizeof(m_routeStatusMsg), "Searching Wi-Fi...");
      m_workerCmd = CMD_WORKER_AUTO_CONNECT_FOR_ROUTE;
    }
    uiRevision++;
  }

  bool isFetchingRoute() const { return m_isFetchingRoute; }
  float getRoadDistanceM() const { return m_roadDistanceM; }
  float getRoadDistanceKm() const { return m_roadDistanceM / 1000.0f; }

  // ── On-Device GPX Turn-by-Turn Route Analyzer (Zero Network Required) ─────
  void generateTbtFromRoute(const RoutePoint* pts, int len) {
    if (!pts || len < 2) return;

    onlineRoute=false;
    m_tbtState.navigating=false;
    // Reset TBT navigation state
    m_tbtState.turnCount = 0;
    m_tbtState.currentTurnIndex = 0;
    m_tbtState.turnAlertActive = false;
    m_tbtState.arrivedAlert = false;
    m_tbtState.lastCheckMs = 0;

    // 1. Calculate cumulative distances & total road distance
    float totalRoadDistM = 0.0f;
    for (int i = 0; i < len - 1; i++) {
      totalRoadDistM += haversineKm(pts[i].lat, pts[i].lon, pts[i + 1].lat, pts[i + 1].lon) * 1000.0f;
    }
    m_roadDistanceM = totalRoadDistM;

    // Point 0: Depart Maneuver
    TurnInstruction& departTurn = m_tbtState.turns[m_tbtState.turnCount++];
    departTurn.lat = pts[0].lat;
    departTurn.lon = pts[0].lon;
    departTurn.type = MANEUVER_DEPART;
    departTurn.distanceMeters = 0.0f;
    strncpy(departTurn.streetName, "Route", sizeof(departTurn.streetName) - 1);
    departTurn.streetName[sizeof(departTurn.streetName) - 1] = '\0';
    strncpy(departTurn.instruction, "Depart on route", sizeof(departTurn.instruction) - 1);
    departTurn.instruction[sizeof(departTurn.instruction) - 1] = '\0';

    // 2. Scan trackpoints for directional turns
    float cumDist = 0.0f;
    float lastTurnDist = 0.0f;

    for (int i = 1; i < len - 1; i++) {
      float segDist = haversineKm(pts[i - 1].lat, pts[i - 1].lon, pts[i].lat, pts[i].lon) * 1000.0f;
      cumDist += segDist;

      if (m_tbtState.turnCount >= MAX_TURNS - 1) break; // Reserve 1 slot for ARRIVE

      // Only evaluate if at least 40m away from last turn checkpoint
      if ((cumDist - lastTurnDist) < 40.0f) continue;

      // Find lookback index ~25m behind
      int idxA = i - 1;
      float backDist = segDist;
      while (idxA > 0 && backDist < 25.0f) {
        idxA--;
        backDist += haversineKm(pts[idxA].lat, pts[idxA].lon, pts[idxA + 1].lat, pts[idxA + 1].lon) * 1000.0f;
      }

      // Find lookahead index ~25m ahead
      int idxB = i + 1;
      float fwdDist = haversineKm(pts[i].lat, pts[i].lon, pts[idxB].lat, pts[idxB].lon) * 1000.0f;
      while (idxB < len - 1 && fwdDist < 25.0f) {
        idxB++;
        fwdDist += haversineKm(pts[idxB - 1].lat, pts[idxB - 1].lon, pts[idxB].lat, pts[idxB].lon) * 1000.0f;
      }

      int bIn = bearingTo(pts[idxA].lat, pts[idxA].lon, pts[i].lat, pts[i].lon);
      int bOut = bearingTo(pts[i].lat, pts[i].lon, pts[idxB].lat, pts[idxB].lon);

      float delta = (float)(bOut - bIn);
      while (delta > 180.0f) delta -= 360.0f;
      while (delta < -180.0f) delta += 360.0f;

      if (fabsf(delta) >= 35.0f) {
        TurnInstruction& turn = m_tbtState.turns[m_tbtState.turnCount++];
        turn.lat = pts[i].lat;
        turn.lon = pts[i].lon;
        turn.distanceMeters = cumDist;
        strncpy(turn.streetName, "Route", sizeof(turn.streetName) - 1);
        turn.streetName[sizeof(turn.streetName) - 1] = '\0';

        if (delta > 160.0f || delta < -160.0f) {
          turn.type = MANEUVER_UTURN;
          snprintf(turn.instruction, sizeof(turn.instruction), "U-Turn");
        } else if (delta > 115.0f) {
          turn.type = MANEUVER_SHARP_RIGHT;
          snprintf(turn.instruction, sizeof(turn.instruction), "Sharp right");
        } else if (delta > 55.0f) {
          turn.type = MANEUVER_RIGHT;
          snprintf(turn.instruction, sizeof(turn.instruction), "Turn right");
        } else if (delta >= 35.0f) {
          turn.type = MANEUVER_SLIGHT_RIGHT;
          snprintf(turn.instruction, sizeof(turn.instruction), "Bear right");
        } else if (delta < -115.0f) {
          turn.type = MANEUVER_SHARP_LEFT;
          snprintf(turn.instruction, sizeof(turn.instruction), "Sharp left");
        } else if (delta < -55.0f) {
          turn.type = MANEUVER_LEFT;
          snprintf(turn.instruction, sizeof(turn.instruction), "Turn left");
        } else {
          turn.type = MANEUVER_SLIGHT_LEFT;
          snprintf(turn.instruction, sizeof(turn.instruction), "Bear left");
        }

        lastTurnDist = cumDist;
      }
    }

    // Point N-1: Arrive Maneuver
    TurnInstruction& arriveTurn = m_tbtState.turns[m_tbtState.turnCount++];
    arriveTurn.lat = pts[len - 1].lat;
    arriveTurn.lon = pts[len - 1].lon;
    arriveTurn.type = MANEUVER_ARRIVE;
    arriveTurn.distanceMeters = totalRoadDistM;
    strncpy(arriveTurn.streetName, "Destination", sizeof(arriveTurn.streetName) - 1);
    arriveTurn.streetName[sizeof(arriveTurn.streetName) - 1] = '\0';
    snprintf(arriveTurn.instruction, sizeof(arriveTurn.instruction), "Arrive at destination");

    // Default current turn index
    if (m_tbtState.turnCount > 1) {
      m_tbtState.currentTurnIndex = 1;
      m_tbtState.distToNextTurnM = haversineKm(pts[0].lat, pts[0].lon, m_tbtState.turns[1].lat, m_tbtState.turns[1].lon) * 1000.0f;
    } else {
      m_tbtState.currentTurnIndex = 0;
      m_tbtState.distToNextTurnM = totalRoadDistM;
    }

    // Update NavState
    nav.hasDestination = true;
    nav.destLat = pts[len - 1].lat;
    nav.destLon = pts[len - 1].lon;
    nav.routeIndex = 0;
    nav.remainDistKm = totalRoadDistM / 1000.0f;
    nav.bearingDeg = bearingTo(pts[0].lat, pts[0].lon, pts[1].lat, pts[1].lon);

    Serial.printf("AsyncNavRouting: Generated %d TBT turn maneuvers for GPX route (%.1fm total)\n",
                  m_tbtState.turnCount, totalRoadDistM);
  }

  void startNavigation() {
    if (m_tbtState.turnCount == 0 && routeLen > 1) {
      generateTbtFromRoute(route, routeLen);
    }
    nav.routeIndex = 0;
    if(routeLen<2 || routeLen>512)return;
    match.reset(route,routeLen);
    alerted=-1;
    float low=0;
    for(int j=0;j<m_tbtState.turnCount;j++){
      auto& turn=m_tbtState.turns[j];
      auto point=match.closest(route,turn.lat,turn.lon,low,1e9f);
      turnAt[j]=turn.type==MANEUVER_ARRIVE?match.cumulative[routeLen-1]:fmaxf(low,point.meters);
      low=turnAt[j];
    }
    m_tbtState.navigating = true;
    m_tbtState.turnAlertActive = false;
    m_tbtState.arrivedAlert = false;
    bool hasStartGps = (ride.gpsFixed && isfinite(ride.lat) && isfinite(ride.lon) && ride.lat != 0.0f);
    if (m_tbtState.turnCount > 1) {
      m_tbtState.currentTurnIndex = 1;
      if (hasStartGps || routeLen > 0) {
        float lat = hasStartGps ? (float)ride.lat : route[0].lat;
        float lon = hasStartGps ? (float)ride.lon : route[0].lon;
        m_tbtState.distToNextTurnM = haversineKm(lat, lon, m_tbtState.turns[1].lat, m_tbtState.turns[1].lon) * 1000.0f;
      } else {
        m_tbtState.distToNextTurnM = 0.0f;
      }
    } else if (m_tbtState.turnCount == 1) {
      m_tbtState.currentTurnIndex = 0;
      if (hasStartGps || routeLen > 0) {
        float lat = hasStartGps ? (float)ride.lat : route[0].lat;
        float lon = hasStartGps ? (float)ride.lon : route[0].lon;
        m_tbtState.distToNextTurnM = haversineKm(lat, lon, m_tbtState.turns[0].lat, m_tbtState.turns[0].lon) * 1000.0f;
      } else {
        m_tbtState.distToNextTurnM = 0.0f;
      }
    }
    uiRevision++;
  }

  void stopNavigation() {
    m_tbtState.navigating = false;
    uiRevision++;
  }

  // ── Static High-Speed Polyline Decoder Utility (Zero Heap Allocation) ─────

  /**
   * Decodes Google Polyline format (polyline5 with scale 1e5 or polyline6 with scale 1e6)
   * directly into a pre-allocated RoutePoint array without any dynamic memory allocations.
   * Performs automatic adaptive downsampling if total points exceed maxPts (512).
   */
  static int decodePolyline(const char* poly, int len, RoutePoint* outPts, int maxPts, bool isPolyline6 = false) {
    if (!poly || len <= 0 || !outPts || maxPts <= 0) return 0;

    // Fast O(N) pre-scan: count coordinate terminals where byte < 95 (bit 5 clear)
    int terminals = 0;
    for (int i = 0; i < len; i++) {
      if ((uint8_t)poly[i] < 95) terminals++;
    }
    int totalPts = terminals / 2;
    if (totalPts <= 0) return 0;

    // Adaptive stride to guarantee points fit strictly within maxPts (512)
    int stride = 1;
    if (totalPts > maxPts) {
      stride = (totalPts + maxPts - 2) / (maxPts - 1);
      if (stride < 1) stride = 1;
    }

    const double invFactor = isPolyline6 ? 1e-6 : 1e-5;
    int index = 0;
    int32_t lat = 0;
    int32_t lng = 0;
    int ptIdx = 0;
    int savedPts = 0;

    while (index < len) {
      // Decode Latitude
      int32_t shift = 0;
      int32_t result = 0;
      while (index < len) {
        int32_t b = (int32_t)((uint8_t)poly[index++]) - 63;
        result |= (b & 0x1f) << shift;
        shift += 5;
        if (b < 0x20) break;
      }
      int32_t dlat = ((result & 1) ? ~(result >> 1) : (result >> 1));
      lat += dlat;

      // Decode Longitude
      shift = 0;
      result = 0;
      while (index < len) {
        int32_t b = (int32_t)((uint8_t)poly[index++]) - 63;
        result |= (b & 0x1f) << shift;
        shift += 5;
        if (b < 0x20) break;
      }
      int32_t dlng = ((result & 1) ? ~(result >> 1) : (result >> 1));
      lng += dlng;

      // Save point according to stride; always preserve the final destination point
      bool isLast = (ptIdx == totalPts - 1);
      bool shouldSave = (ptIdx % stride == 0) || isLast;

      if (shouldSave) {
        if (savedPts < maxPts - 1) {
          outPts[savedPts].lat = (float)(lat * invFactor);
          outPts[savedPts].lon = (float)(lng * invFactor);
          savedPts++;
        } else if (isLast) {
          int targetIdx = (savedPts < maxPts) ? savedPts : (maxPts - 1);
          outPts[targetIdx].lat = (float)(lat * invFactor);
          outPts[targetIdx].lon = (float)(lng * invFactor);
          if (targetIdx == savedPts) savedPts++;
        }
      }
      ptIdx++;
    }

    return savedPts;
  }

  // ── Online Lead-In Route Fetcher (Point C to Point A) ─────────────────────
  static int fetchOnlineLeadIn(float userLat, float userLon, float destLat, float destLon, RoutePoint* outPts, int maxPts) {
    if (!outPts || maxPts < 2) return 0;
    int leadInLen = 0;

    if (WiFi.status() == WL_CONNECTED) {
      const char* leadHosts[2] = {
        "http://router.project-osrm.org/route/v1/bicycling/%.6f,%.6f;%.6f,%.6f?overview=full&geometries=polyline&steps=false",
        "http://routing.openstreetmap.de/routed-bike/route/v1/bicycling/%.6f,%.6f;%.6f,%.6f?overview=full&geometries=polyline&steps=false"
      };
      for (int ep = 0; ep < 2 && leadInLen < 2; ep++) {
        char url[256];
        snprintf(url, sizeof(url), leadHosts[ep], userLon, userLat, destLon, destLat);
        Serial.printf("AsyncNavRouting: Fetching online lead-in: %s\n", url);
        WiFiClient plainClient;
        HTTPClient http;
        http.setTimeout(4000);
        http.setReuse(false);
        if (!http.begin(plainClient, url)) {
          Serial.printf("AsyncNavRouting: Online lead-in begin failed (ep=%d)\n", ep);
          continue;
        }
        http.setUserAgent("ESP32-CycleComputer/1.0");
        http.addHeader("Accept", "application/json");
        int code = http.GET();
        if (code == HTTP_CODE_OK) {
          String payload = http.getString();
          int gPos = payload.indexOf("\"geometry\":\"");
          if (gPos >= 0) {
            int gEnd = payload.indexOf('\"', gPos + 12);
            if (gEnd > gPos + 12) {
              String poly = payload.substring(gPos + 12, gEnd);
              leadInLen = decodePolyline(poly.c_str(), poly.length(), outPts, maxPts);
              Serial.printf("AsyncNavRouting: Online lead-in decoded %d points\n", leadInLen);
            }
          }
        } else {
          Serial.printf("AsyncNavRouting: Online lead-in HTTP failed (%d) ep=%d\n", code, ep);
        }
        http.end();
      }
    }

    if (leadInLen < 2) {
      outPts[0] = { userLat, userLon };
      outPts[1] = { destLat, destLon };
      leadInLen = 2;
      Serial.println("AsyncNavRouting: Using direct line lead-in to route start");
    }
    return leadInLen;
  }

  // ── Core 1 Synchronization (Called in loop()) ─────────────────────────────

  void updateCore1Sync() {
    if (m_routeReady) {
      bool resume=rerouting;
      rerouting=false;
      if(resume && (!m_tbtState.navigating || !match.misses || m_stagedRouteLen<2 || m_stagedTurnCount<2)){
        m_routeReady=false;
        m_isFetchingRoute=false;
        m_netState=NET_CONNECTED;
        return;
      }
      // Transfer route safely on Core 1
      routeLen = m_stagedRouteLen;
      for (int i = 0; i < routeLen; i++) {
        route[i] = m_stagedRoute[i];
      }

      // Snap calculated nodes cleanly onto local MicroSD street grids
      snapActiveRoute();

      // Update NavState checkpoints
      if (routeLen > 0) {
        nav.hasDestination = true;
        nav.destLat = route[routeLen - 1].lat;
        nav.destLon = route[routeLen - 1].lon;
        nav.routeIndex = 0;
        nav.remainDistKm = (m_roadDistanceM > 0.0f) ? (m_roadDistanceM / 1000.0f) : haversineKm(ride.lat, ride.lon, nav.destLat, nav.destLon);
        nav.bearingDeg = bearingTo(ride.lat, ride.lon, route[0].lat, route[0].lon);
      }

      // Populate TBT state
      m_tbtState.turnCount = m_stagedTurnCount;
      m_tbtState.currentTurnIndex = 0;
      for (int i = 0; i < m_stagedTurnCount; i++) {
        m_tbtState.turns[i] = m_stagedTurns[i];
      }
      m_tbtState.navigating = false; // Wait for user to tap 'Start Route'
      m_tbtState.turnAlertActive = false;
      m_tbtState.arrivedAlert = false;
      if (m_tbtState.turnCount > 0) {
        m_tbtState.distToNextTurnM = haversineKm(ride.lat, ride.lon, m_tbtState.turns[0].lat, m_tbtState.turns[0].lon) * 1000.0f;
      }

      m_routeReady = false;
      m_isFetchingRoute = false;
      m_netState = NET_ROUTE_SUCCESS;
      onlineRoute=true;
      if(resume)startNavigation();

      // Force screen refresh to paint the route line
      uiRevision++;

      Serial.printf("AsyncNavRouting: Route injected (%d pts, %d turns, %.1fm). Map updated.\n",
                    routeLen, m_tbtState.turnCount, m_roadDistanceM);
    }
  }

  // Expire the HUD flash independently of GPS delivery.

  void expireTurnAlert() {
    uint32_t now=millis();
    // Timeout active turn alert after 2.5 seconds
    if (m_tbtState.turnAlertActive && (now - m_tbtState.alertStartMs > 2500)) {
      m_tbtState.turnAlertActive = false;
      uiRevision++;
    }

  }

  void updateTBT(double curLat,double curLon){
    uint32_t now=millis();
    if(!m_tbtState.navigating || m_tbtState.currentTurnIndex>=m_tbtState.turnCount)return;
    if(routeLen<2 || routeLen!=match.count || !isfinite(curLat) || !isfinite(curLon))return;
    float acc=geprcGps.lastPvt && now-geprcGps.lastPvt<2500 ? geprcGps.hAccM : 10.f;
    if(!isfinite(acc)||acc>22)return;
    float speed=fmaxf(0,ride.speedKmh/3.6f);
    if(!match.update(route,curLat,curLon,acc,speed,now)){
      if(match.diverted(now) && m_workerCmd==CMD_WORKER_NONE && onlineRoute && !m_isFetchingRoute && !m_manualOff &&
         (!rerouteMs || now-rerouteMs>=30000) && WiFi.status()==WL_CONNECTED &&
         haversineKm(curLat,curLon,nav.destLat,nav.destLon)>.015f){
        rerouteMs=now;
        requestRoute(nav.destLat,nav.destLon);
        rerouting=m_isFetchingRoute;
      }
      return;
    }
    const auto& pos=match.progress;
    nav.routeIndex=pos.segment;
    nav.remainDistKm=(match.cumulative[routeLen-1]-pos.meters)*.001f;
    nav.bearingDeg=bearingTo(curLat,curLon,route[pos.segment+1].lat,route[pos.segment+1].lon);
    auto& idx=m_tbtState.currentTurnIndex;
    int previous=idx;
    while(idx+1<m_tbtState.turnCount && pos.meters>=turnAt[idx]+2)++idx;
    float ahead=fmaxf(0,turnAt[idx]-pos.meters);
    m_tbtState.distToNextTurnM=ahead;
    if(previous!=idx) {m_tbtState.turnAlertActive=false; ++uiRevision;}
    if(ahead<=fminf(70,fmaxf(15,speed*5)) && alerted!=idx){
      alerted=idx;
      m_tbtState.turnAlertActive=true;
      m_tbtState.alertStartMs=now;
      tripBuzzer();
      ++uiRevision;
    }
    if(m_tbtState.turns[idx].type==MANEUVER_ARRIVE && ahead<=12 &&
       haversineKm(curLat,curLon,nav.destLat,nav.destLon)<=.020f){
      m_tbtState.navigating=false;
      m_tbtState.arrivedAlert=true;
      nav.hasDestination=false;
      ++uiRevision;
    }
  }

  float segmentFraction() const {return m_tbtState.navigating?match.progress.fraction:0;}
  bool offCourse() const {return match.diverted(millis());}

  bool isNavigating() const { return m_tbtState.navigating; }
  bool isTurnAlertActive() const { return m_tbtState.turnAlertActive; }
  float getDistanceToNextTurnM() const { return m_tbtState.distToNextTurnM; }
  uint8_t getTotalTurns() const { return m_tbtState.turnCount; }
  uint8_t getCurrentTurnIndex() const { return m_tbtState.currentTurnIndex; }
  const TurnInstruction* getCurrentTurn() const {
    if (m_tbtState.navigating && m_tbtState.currentTurnIndex < m_tbtState.turnCount) {
      return &m_tbtState.turns[m_tbtState.currentTurnIndex];
    }
    return nullptr;
  }

  // ── Canvas / HUD Rendering on CycleDisplay ────────────────────────────────

  void renderTbtHud(CycleDisplay& disp, int x, int y, int w, int h) {
    if (m_isFetchingRoute) {
      disp.fillRoundRect(x, y, w, h, h / 2, darkTheme ? 0x10C3 : 0xEF5D);
      disp.drawRoundRect(x, y, w, h, h / 2, 0x475F);
      disp.fillCircle(x + 14, y + h / 2, 4, 0x07E0);
      label(x + 24, y + (h - 8) / 2, "Routing via Hotspot...", 1, uiFg());
      return;
    }

    if (!m_tbtState.navigating || m_tbtState.turnCount == 0) return;
    if (m_tbtState.currentTurnIndex >= m_tbtState.turnCount) return;

    const TurnInstruction& curTurn = m_tbtState.turns[m_tbtState.currentTurnIndex];

    // Visual flash indicator during active turn execution (< 30m)
    bool flashState = m_tbtState.turnAlertActive && ((millis() / 200) % 2 == 0);
    uint16_t bg = flashState ? 0xFA40 : (darkTheme ? 0x10C3 : 0xFFFF);
    uint16_t border = flashState ? 0xFFFF : (darkTheme ? 0x3186 : 0x09A5);
    uint16_t fg = flashState ? 0x0000 : uiFg();
    uint16_t distFg = flashState ? 0x0000 : (darkTheme ? 0x475F : 0x0395);

    disp.fillRoundRect(x, y, w, h, h / 2, bg);
    disp.drawRoundRect(x, y, w, h, h / 2, border);

    // Draw maneuver arrow
    drawManeuverIcon(disp, x + 16, y + h / 2, curTurn.type, flashState ? 0x0000 : distFg);

    // Format distance string
    String distStr;
    float dM = m_tbtState.distToNextTurnM;
    if (dM < 7.0f) {
      distStr = "NOW";
    } else if (dM >= 1000.0f) {
      distStr = String(dM / 1000.0f, 1) + "km";
    } else {
      distStr = String((int)dM) + "m";
    }

    int distW = textWidth(distStr, 2);
    label(x + 30, y + (h - 14) / 2, distStr, 2, distFg);

    // Format street / maneuver text
    String strText = (strlen(curTurn.streetName) > 0) ? String(curTurn.streetName) : String(curTurn.instruction);
    if (strText.length() > 16) strText = strText.substring(0, 14) + "..";
    label(x + 34 + distW + 4, y + (h - 8) / 2, strText, 1, fg);
  }

  static void drawManeuverIcon(CycleDisplay& disp, int cx, int cy, TurnManeuverType type, uint16_t color);

  // ── Helper: Parse OSRM / Mapbox Maneuver String to Enum ────────────────────

  static TurnManeuverType parseManeuverType(const char* type, const char* modifier) {
    if (!type) return MANEUVER_STRAIGHT;
    if (strcmp(type, "arrive") == 0) return MANEUVER_ARRIVE;
    if (strcmp(type, "depart") == 0) return MANEUVER_DEPART;
    if (strcmp(type, "roundabout") == 0 || strcmp(type, "rotary") == 0) return MANEUVER_ROUNDABOUT;

    if (modifier) {
      if (strcmp(modifier, "sharp right") == 0) return MANEUVER_SHARP_RIGHT;
      if (strcmp(modifier, "right") == 0) return MANEUVER_RIGHT;
      if (strcmp(modifier, "slight right") == 0) return MANEUVER_SLIGHT_RIGHT;
      if (strcmp(modifier, "sharp left") == 0) return MANEUVER_SHARP_LEFT;
      if (strcmp(modifier, "left") == 0) return MANEUVER_LEFT;
      if (strcmp(modifier, "slight left") == 0) return MANEUVER_SLIGHT_LEFT;
      if (strcmp(modifier, "uturn") == 0) return MANEUVER_UTURN;
    }
    return MANEUVER_STRAIGHT;
  }

private:
  AsyncNavRouting()
      : m_taskHandle(nullptr),
        m_netState(NET_DISCONNECTED),
        m_workerCmd(CMD_WORKER_NONE),
        m_pendingRouteFetch(false),
        m_isFetchingRoute(false),
        m_routeReady(false),
        m_roadDistanceM(0.0f),
        m_originLat(0),
        m_originLon(0),
        m_destLat(0),
        m_destLon(0),
        m_stagedRouteLen(0),
        m_stagedTurnCount(0),
        m_handshakeState(HANDSHAKE_IDLE),
        m_internetLatencyMs(0),
        m_connectStartMs(0),
        m_routeNetSearchStartMs(0),
        m_scannedCount(0),
        m_routeErrorExpiryMs(0),
        m_noConnectableNetFound(false),
        m_savedCredsCount(0),
        m_lastAutoScanMs(0),
        m_bootRetriesLeft(2),
        m_manualDisconnectUntilMs(0),
        m_wantQuietRadio(false),
        m_radioQuietActive(false) {
    strcpy(m_hotspotSsid, "iPhone");
    m_hotspotPass[0] = '\0';
    strcpy(m_statusMsg, "Disconnected");
    strcpy(m_routeStatusMsg, "Idle");
    m_handshakeMsg[0] = '\0';
  }

  static void taskEntry(void* param) {
    AsyncNavRouting* self = (AsyncNavRouting*)param;
    while (true) {
      self->runWorkerStep();
      vTaskDelay(pdMS_TO_TICKS(50));
    }
  }

  void runWorkerStep() {
    if (softApActive() && !(WiFi.getMode() & WIFI_MODE_AP)) {
      restoreSoftApMode();
    } else if (!softApActive() && (WiFi.getMode() & WIFI_MODE_AP)) {
      if (pauseAntForWifi()) {
        WiFi.mode(WIFI_STA);
        wifiAntPause = false;
      }
    }
    // Process queued worker command
    WorkerCommand cmd = m_workerCmd.exchange(CMD_WORKER_NONE);
    if (cmd != CMD_WORKER_NONE) {
      if (m_radioQuietActive && cmd != CMD_WORKER_DISCONNECT_WIFI) {
        restoreSoftApMode();
      }
      switch (cmd) {
        case CMD_WORKER_CONNECT_WIFI:
          doConnectHotspot();
          break;
        case CMD_WORKER_DISCONNECT_WIFI:
          doDisconnectHotspot();
          break;
        case CMD_WORKER_SCAN_WIFI:
          doScanWifi();
          break;
        case CMD_WORKER_FETCH_ROUTE:
          doFetchRoute();
          break;
        case CMD_WORKER_TEST_INTERNET:
          doTestInternet();
          break;
        case CMD_WORKER_AUTO_CONNECT_FOR_ROUTE:
          doAutoConnectForRoute();
          break;
        default:
          break;
      }
    }

    // Core 0 serialized Wi-Fi power transitions (mutual exclusion with esp32-ant eliminates INT_WDT)
    bool forceWifiOff = m_wantQuietRadio && (rideStarted || antUiWantsScan() || freshAntMask());
    bool allowQuiet = m_wantQuietRadio && (!m_keepOnline || forceWifiOff) && !portalActive() &&
                      (forceWifiOff || WiFi.status() != WL_CONNECTED) &&
                      (m_netState != NET_CONNECTING) &&
                      (m_netState != NET_SCANNING) &&
                      (!m_isFetchingRoute);
    if (allowQuiet && (!m_radioQuietActive || WiFi.getMode() != WIFI_OFF)) {
      if (WiFi.getMode() == WIFI_OFF) {
        m_netState = NET_DISCONNECTED;
        m_radioQuietActive = true;
      } else if (pauseAntForWifi()) {
        if (WiFi.status() == WL_CONNECTED) WiFi.disconnect(false, false);
        WiFi.mode(WIFI_OFF);
        m_netState = NET_DISCONNECTED;
        wifiAntPause = false;
        m_radioQuietActive = true;
        Serial.println("AsyncNavRouting: Quiet radio mode ON (WiFi OFF for ANT+/GPS/ride)");
      }
    } else if ((!m_wantQuietRadio && !m_manualOff && m_radioQuietActive) || (softApActive() && m_radioQuietActive)) {
      restoreSoftApMode();
      Serial.println("AsyncNavRouting: Quiet radio mode OFF");
    }

    // Monitor connection progress
    if (m_netState == NET_CONNECTING) {
      if (WiFi.status() == WL_CONNECTED && WiFi.SSID() == m_hotspotSsid) {
        wifiAntPause = false;
        m_bootRetriesLeft = 0;
        m_netState = NET_CONNECTED;
        snprintf(m_statusMsg, sizeof(m_statusMsg), "Hotspot OK: %s", WiFi.localIP().toString().c_str());
        Serial.printf("AsyncNavRouting: Wi-Fi connected to '%s'! IP: %s DNS0: %s DNS1: %s\n",
                      m_hotspotSsid, WiFi.localIP().toString().c_str(),
                      WiFi.dnsIP(0).toString().c_str(), WiFi.dnsIP(1).toString().c_str());

        if (m_pendingRouteFetch) {
          m_pendingRouteFetch = false;
          vTaskDelay(pdMS_TO_TICKS(150)); // Allow DNS update to take effect
          doFetchRoute();
        }
      } else if (millis() - m_connectStartMs > 15000) {
        wifiAntPause = false;
        WiFi.disconnect(false, false);
        m_netState = NET_FAILED;
        snprintf(m_statusMsg, sizeof(m_statusMsg), "Connect timeout");
        m_lastAutoScanMs = millis();
        if (m_pendingRouteFetch) {
          m_pendingRouteFetch = false;
          m_isFetchingRoute = false;
          m_noConnectableNetFound = true;
          snprintf(m_routeStatusMsg, sizeof(m_routeStatusMsg), "Wi-Fi Timeout");
          uiRevision++;
        }
        Serial.println("AsyncNavRouting: Connection timed out");
      }
    }

    // Monitor connection drop
    if (m_netState == NET_CONNECTED && WiFi.status() != WL_CONNECTED) {
      m_netState = NET_DISCONNECTED;
      snprintf(m_statusMsg, sizeof(m_statusMsg), "Disconnected");
      m_lastAutoScanMs = millis();
      Serial.println("AsyncNavRouting: Wi-Fi connection lost");
      uiRevision++;
    }

    // Auto-connect only to saved secured networks (suppressed in quiet workout/GPS cold-start mode)
    uint32_t now = millis();
    bool bootWake = isBootAutoConnectPending() && !antAcquiring && !freshAntMask() && !rideStarted && !antUiWantsScan();
    bool canAutoConnect = !m_manualOff && (!m_wantQuietRadio) &&
                          (!m_radioQuietActive || bootWake) &&
                          (!antAcquiring) &&
                          (WiFi.getMode() != WIFI_OFF || bootWake) &&
                          (WiFi.status() != WL_CONNECTED) &&
                          (m_netState != NET_CONNECTING) &&
                          (m_netState != NET_SCANNING) &&
                          (!m_isFetchingRoute) &&
                          (now >= m_manualDisconnectUntilMs);

    if (canAutoConnect && m_savedCredsCount > 0) {
      bool isFirstScan = (m_lastAutoScanMs == 0 && now >= 4000);
      bool isBootRetry = (m_lastAutoScanMs > 0 && m_bootRetriesLeft > 0 && (now - m_lastAutoScanMs >= 4000UL));
      bool timeToScan = isFirstScan || isBootRetry ||
                        (m_lastAutoScanMs > 0 && (now - m_lastAutoScanMs >= (m_keepOnline ? 20000UL : 45000UL)));
      if (timeToScan) {
        if (isBootRetry) m_bootRetriesLeft--;
        m_lastAutoScanMs = now;
        Serial.printf("AsyncNavRouting: Auto-connect: scanning for saved networks (retriesLeft=%u)...\n",
                      (unsigned)m_bootRetriesLeft);
        doScanWifi(isBootRetry ? 200 : 120);
        if (m_netState == NET_FAILED || m_manualOff || m_workerCmd != CMD_WORKER_NONE ||
            WiFi.status() == WL_CONNECTED || m_wantQuietRadio) return;

        char candSsid[33] = {0};
        char candPass[65] = {0};
        if (findAutoConnectCandidate(candSsid, sizeof(candSsid), candPass, sizeof(candPass))) {
          Serial.printf("AsyncNavRouting: Auto-connect: target '%s' found, connecting...\n", candSsid);
          setTargetCredentials(candSsid, candPass);
          doConnectHotspot();
          uiRevision++;
        } else {
          Serial.println("AsyncNavRouting: Auto-connect: no saved networks in range");
        }
      }
    }
  }

  bool findAutoConnectCandidate(char* outSsid, size_t maxSsidLen, char* outPass, size_t maxPassLen) {
    if (m_scannedCount <= 0) return false;

    int bestSavedIdx = -1;
    int bestSavedRssi = -999;
    const char* bestSavedPass = "";



    for (int i = 0; i < m_scannedCount; i++) {
      const char* scSsid = m_scannedNetworks[i].ssid;
      if (!scSsid || !*scSsid) continue;

      // 1. Check if it's in our saved credentials list
      for (int k = 0; k < m_savedCredsCount; k++) {
        if (strcmp(scSsid, m_savedCreds[k].ssid) == 0) {
          if (m_scannedNetworks[i].rssi > bestSavedRssi) {
            bestSavedRssi = m_scannedNetworks[i].rssi;
            bestSavedIdx = i;
            bestSavedPass = m_savedCreds[k].pass;
          }
          break;
        }
      }

      // Fallback: active NVS hotspot SSID even if not yet mirrored into m_savedCreds
      if (bestSavedIdx < 0 && m_hotspotSsid[0] != '\0' && strcmp(scSsid, m_hotspotSsid) == 0) {
        bestSavedRssi = m_scannedNetworks[i].rssi;
        bestSavedIdx = i;
        bestSavedPass = m_hotspotPass;
      }
    }

    // Priority 1: Saved network in range
    if (bestSavedIdx >= 0) {
      strncpy(outSsid, m_scannedNetworks[bestSavedIdx].ssid, maxSsidLen - 1);
      outSsid[maxSsidLen - 1] = '\0';
      strncpy(outPass, bestSavedPass, maxPassLen - 1);
      outPass[maxPassLen - 1] = '\0';
      return true;
    }

    return false;
  }

  bool pauseAntForWifi() {
    // Always stop esp32-ant hooks before Wi-Fi PHY mode/scan/connect/disconnect transitions
    // so shared-radio arbiter switches cannot trigger INT_WDT (EOF SCHED WIN ABORT).
    // Brief pauses (<1.5s) are hidden by ANT+'s 7.5s freshness grace window.
    wifiAntPause = true;
    uint32_t start = millis();
    while (antRadioActive) {
      if (millis() - start >= 1500) {
        wifiAntPause = false;
        m_netState = NET_FAILED;
        snprintf(m_statusMsg, sizeof(m_statusMsg), "ANT+ busy, retry Wi-Fi");
        uiRevision++;
        return false;
      }
      vTaskDelay(pdMS_TO_TICKS(10));
    }
    return true;
  }

  void doConnectHotspot() {
    if (!pauseAntForWifi()) return;
    resetHandshake();
    m_netState = NET_CONNECTING;
    m_connectStartMs = millis();
    snprintf(m_statusMsg, sizeof(m_statusMsg), "Connecting to %s...", m_hotspotSsid);
    Serial.printf("AsyncNavRouting: Connecting to '%s' on Core 0...\n", m_hotspotSsid);

    // Keep the AP available only for an explicitly opened SoftAP portal screen.
    wifi_mode_t wantMode = softApActive() ? WIFI_AP_STA : WIFI_STA;
    if (WiFi.getMode() != wantMode) WiFi.mode(wantMode);
    WiFi.setAutoReconnect(false);
    if (WiFi.status() == WL_CONNECTED && WiFi.SSID() != m_hotspotSsid)
      WiFi.disconnect(false, false);
    WiFi.begin(m_hotspotSsid, (strlen(m_hotspotPass) > 0) ? m_hotspotPass : nullptr);
  }

  void doDisconnectHotspot() {
    m_bootRetriesLeft = 0;
    pauseAntForWifi();
    resetHandshake();
    WiFi.disconnect(false, true);
    wifi_mode_t wantMode = softApActive() ? WIFI_AP_STA : (m_manualOff ? WIFI_OFF : WIFI_STA);
    if (WiFi.getMode() != wantMode) WiFi.mode(wantMode);
    m_radioQuietActive = (wantMode == WIFI_OFF);
    m_netState = NET_DISCONNECTED;
    wifiAntPause = false;
    snprintf(m_statusMsg, sizeof(m_statusMsg), "Hotspot disconnected");
    Serial.println("AsyncNavRouting: Wi-Fi disconnected");
  }

  void doScanWifi(uint32_t maxMsPerChan = 120) {
    if (!pauseAntForWifi()) return;
    m_netState = NET_SCANNING;
    snprintf(m_statusMsg, sizeof(m_statusMsg), "Scanning...");
    uiRevision++;

    wifi_mode_t curMode = WiFi.getMode();
    if (!(curMode & WIFI_MODE_STA)) {
      if (curMode & WIFI_MODE_AP) {
        WiFi.mode(WIFI_AP_STA);
      } else {
        WiFi.mode(WIFI_STA);
      }
      vTaskDelay(pdMS_TO_TICKS(50));
    }
    m_radioQuietActive = false;

    int n = WiFi.scanNetworks(false, true, false, maxMsPerChan);
    // Never drop an authenticated connection just because a refresh failed.
    if (n >= 0) {
      m_scannedCount = 0;
      for (int i=0; i<n && m_scannedCount<MAX_SCANNED_WIFI; ++i) {
        String ssid = WiFi.SSID(i);
        if (!ssid.length()) continue;
        bool duplicate = false;
        for (int j=0; j<m_scannedCount; ++j) if (ssid == m_scannedNetworks[j].ssid) duplicate = true;
        if (duplicate) continue;
        auto& row = m_scannedNetworks[m_scannedCount];
        snprintf(row.ssid, sizeof(row.ssid), "%s", ssid.c_str());
        row.rssi = (int8_t)WiFi.RSSI(i);
        row.isSecure = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
        ++m_scannedCount;
      }
    }
    WiFi.scanDelete();
    m_lastAutoScanMs = millis();
    if (n < 0) {
      wifiAntPause = false;
      m_netState = WiFi.status()==WL_CONNECTED ? NET_CONNECTED : NET_FAILED;
      snprintf(m_statusMsg,sizeof(m_statusMsg),"Scan failed, retry");
      ++uiRevision;
      return;
    }
    m_netState = (WiFi.status() == WL_CONNECTED) ? NET_CONNECTED : NET_DISCONNECTED;
    snprintf(m_statusMsg, sizeof(m_statusMsg), "Scanned %d networks", m_scannedCount);
    Serial.printf("AsyncNavRouting: Found %d networks\n", m_scannedCount);
    uiRevision++;

    // Only the auto-connect caller selects and connects. Manual scans never save credentials.
    if (m_netState != NET_CONNECTING) wifiAntPause = false;
  }

  void doAutoConnectForRoute() {
    m_isFetchingRoute = true;
    m_pendingRouteFetch = true;
    m_noConnectableNetFound = false;
    uint32_t startMs = m_routeNetSearchStartMs ? m_routeNetSearchStartMs : millis();

    for (int attempt = 0; attempt < 2; attempt++) {
      if (WiFi.status() == WL_CONNECTED) {
        m_pendingRouteFetch = false;
        doFetchRoute();
        return;
      }
      if (!m_pendingRouteFetch || m_manualOff || m_workerCmd != CMD_WORKER_NONE) return;

      doScanWifi();
      if (!m_pendingRouteFetch || m_manualOff || m_workerCmd != CMD_WORKER_NONE) return;

      if (WiFi.status() == WL_CONNECTED) {
        m_pendingRouteFetch = false;
        doFetchRoute();
        return;
      }

      char candSsid[33] = {0};
      char candPass[65] = {0};
      if (findAutoConnectCandidate(candSsid, sizeof(candSsid), candPass, sizeof(candPass))) {
        Serial.printf("AsyncNavRouting: Route auto-connect matched '%s'\n", candSsid);
        setTargetCredentials(candSsid, candPass);
        m_netState = NET_FETCHING_ROUTE;
        snprintf(m_routeStatusMsg, sizeof(m_routeStatusMsg), "1/3: Connecting...");
        uiRevision++;
        doConnectHotspot();
        return;
      }

      if (attempt == 0 && (millis() - startMs) < 3200UL) {
        m_netState = NET_FETCHING_ROUTE;
        snprintf(m_routeStatusMsg, sizeof(m_routeStatusMsg), "Searching Wi-Fi...");
        uiRevision++;
        vTaskDelay(pdMS_TO_TICKS(600));
      } else {
        break;
      }
    }

    // Ensure at least ~3.2s total search window before surfacing the hotspot prompt
    uint32_t elapsed = millis() - startMs;
    if (elapsed < 3200UL) {
      m_netState = NET_FETCHING_ROUTE;
      snprintf(m_routeStatusMsg, sizeof(m_routeStatusMsg), "Searching Wi-Fi...");
      uiRevision++;
      uint32_t rem = 3200UL - elapsed;
      while (rem > 0 && m_pendingRouteFetch && !m_manualOff && m_workerCmd == CMD_WORKER_NONE) {
        uint32_t step = (rem > 100UL) ? 100UL : rem;
        vTaskDelay(pdMS_TO_TICKS(step));
        rem -= step;
        if (WiFi.status() == WL_CONNECTED) {
          m_pendingRouteFetch = false;
          doFetchRoute();
          return;
        }
      }
    }

    m_pendingRouteFetch = false;
    m_isFetchingRoute = false;
    m_netState = (WiFi.status() == WL_CONNECTED) ? NET_CONNECTED : NET_DISCONNECTED;
    snprintf(m_routeStatusMsg, sizeof(m_routeStatusMsg), "No Wi-Fi");
    m_noConnectableNetFound = (WiFi.status() != WL_CONNECTED);
    uiRevision++;
  }

  void doTestInternet() {
    if (WiFi.status() != WL_CONNECTED) {
      m_handshakeState = HANDSHAKE_FAILED;
      snprintf(m_handshakeMsg, sizeof(m_handshakeMsg), "No Wi-Fi Connection");
      return;
    }
    m_handshakeState = HANDSHAKE_RUNNING;
    snprintf(m_handshakeMsg, sizeof(m_handshakeMsg), "1/2: Resolving DNS...");
    Serial.println("AsyncNavRouting: Starting Internet Handshake Test...");

    IPAddress resolvedIP;
    uint32_t t0 = millis();
    int dnsRes = WiFi.hostByName("connectivitycheck.gstatic.com", resolvedIP);
    if (!dnsRes) {
      dnsRes = WiFi.hostByName("google.com", resolvedIP);
    }
    uint32_t dnsMs = millis() - t0;
    if (!dnsRes) {
      m_handshakeState = HANDSHAKE_FAILED;
      snprintf(m_handshakeMsg, sizeof(m_handshakeMsg), "DNS Failed (No Route)");
      Serial.println("AsyncNavRouting: Handshake failed at DNS resolution");
      return;
    }

    snprintf(m_handshakeMsg, sizeof(m_handshakeMsg), "2/2: Cloud Handshake...");
    HTTPClient http;
    http.setTimeout(3500);
    http.begin("http://connectivitycheck.gstatic.com/generate_204");
    uint32_t tHttp = millis();
    int httpCode = http.GET();
    uint32_t latency = millis() - tHttp;
    http.end();

    if (httpCode == 204 || httpCode == 200) {
      m_handshakeState = HANDSHAKE_SUCCESS;
      m_internetLatencyMs = (int)latency;
      snprintf(m_handshakeMsg, sizeof(m_handshakeMsg), "Online! Ping: %ums", latency);
      Serial.printf("AsyncNavRouting: Handshake SUCCESS! Latency: %ums, DNS: %ums\n", latency, dnsMs);
    } else {
      m_handshakeState = HANDSHAKE_FAILED;
      snprintf(m_handshakeMsg, sizeof(m_handshakeMsg), "Cloud Failed (HTTP %d)", httpCode);
      Serial.printf("AsyncNavRouting: Handshake HTTP probe returned %d\n", httpCode);
    }
  }

  void doFetchRoute() {
    if (WiFi.status() != WL_CONNECTED) {
      m_pendingRouteFetch = true;
      doConnectHotspot();
      return;
    }

    m_netState = NET_FETCHING_ROUTE;
    m_isFetchingRoute = true;
    m_routeErrorExpiryMs = 0;
    snprintf(m_routeStatusMsg, sizeof(m_routeStatusMsg), "2/3: Fetching Route...");
    uiRevision++;
    Serial.printf("AsyncNavRouting: HTTP GET route: (%.5f, %.5f) -> (%.5f, %.5f)\n",
                  m_originLat, m_originLon, m_destLat, m_destLon);

    struct RouteEndpoint {
      const char* host;
      const char* fmt;
    };
    // Public OSRM servers dropped TLS 1.2 (fatal alert -30592 on ESP-IDF 4.4 mbedTLS 2.x),
    // so query OSRM directly over HTTP with primary + cycling-profile fallback.
    static const RouteEndpoint endpoints[2] = {
      { "router.project-osrm.org", "http://router.project-osrm.org/route/v1/bicycling/%.6f,%.6f;%.6f,%.6f?overview=full&geometries=polyline&steps=true" },
      { "routing.openstreetmap.de", "http://routing.openstreetmap.de/routed-bike/route/v1/bicycling/%.6f,%.6f;%.6f,%.6f?overview=full&geometries=polyline&steps=true" }
    };

    int httpCode = -1;
    String payload;
    for (int ep = 0; ep < 2; ep++) {
      IPAddress resolvedIP;
      if (!WiFi.hostByName(endpoints[ep].host, resolvedIP)) {
        Serial.printf("AsyncNavRouting: DNS pre-check failed for %s, configuring fallback DNS 8.8.8.8\n", endpoints[ep].host);
        ensurePublicDns();
        WiFi.hostByName(endpoints[ep].host, resolvedIP);
      }

      char url[256];
      snprintf(url, sizeof(url), endpoints[ep].fmt, m_originLon, m_originLat, m_destLon, m_destLat);
      Serial.printf("AsyncNavRouting: Requesting URL (ep=%d): %s\n", ep, url);

      WiFiClient plainClient;
      HTTPClient http;
      http.setTimeout(15000); // 15 seconds
      http.setReuse(false);
      if (!http.begin(plainClient, url)) {
        httpCode = -1;
        Serial.printf("AsyncNavRouting: HTTP begin failed (ep=%d)\n", ep);
        continue;
      }
      http.setUserAgent("ESP32-CycleComputer/1.0");
      http.addHeader("Accept", "application/json");
      httpCode = http.GET();
      Serial.printf("AsyncNavRouting: HTTP GET result code (ep=%d): %d\n", ep, httpCode);

      if (httpCode == HTTP_CODE_OK) {
        snprintf(m_routeStatusMsg, sizeof(m_routeStatusMsg), "3/3: Laying Route & TBT...");
        uiRevision++;
        payload = http.getString();
        http.end();
        break;
      }
      Serial.printf("AsyncNavRouting: ep=%d failed (%d: %s)\n", ep, httpCode, HTTPClient::errorToString(httpCode).c_str());
      http.end();
    }

    if (httpCode == HTTP_CODE_OK) {
      int payloadLen = payload.length();
      Serial.printf("AsyncNavRouting: Received payload %d bytes\n", payloadLen);

      if (payloadLen > 20) {
        String polyStr = "";
        float parsedDist = 0.0f;

        // 1. Direct high-speed string search for the full route polyline & distance (immune to JSON filter issues)
        int wPos = payload.indexOf("\"weight_name\":");
        if (wPos >= 0) {
          int gPos = payload.indexOf("\"geometry\":\"", wPos);
          if (gPos >= 0) {
            int gEnd = payload.indexOf('\"', gPos + 12);
            if (gEnd > gPos + 12) {
              polyStr = payload.substring(gPos + 12, gEnd);
            }
          }
          int dPos = payload.indexOf("\"distance\":", wPos);
          if (dPos >= 0) {
            int dEnd = payload.indexOf(',', dPos + 11);
            if (dEnd < 0) dEnd = payload.indexOf('}', dPos + 11);
            if (dEnd > dPos + 11) {
              parsedDist = payload.substring(dPos + 11, dEnd).toFloat();
            }
          }
        }
        if (polyStr.length() == 0) {
          // Check if geometry is placed right after "routes":[{"geometry":"..."
          int rPos = payload.indexOf("\"routes\":[");
          if (rPos >= 0) {
            int gPos = payload.indexOf("\"geometry\":\"", rPos);
            int legsPos = payload.indexOf("\"legs\":", rPos);
            if (gPos >= 0 && (legsPos < 0 || gPos < legsPos)) {
              int gEnd = payload.indexOf('\"', gPos + 12);
              if (gEnd > gPos + 12) {
                polyStr = payload.substring(gPos + 12, gEnd);
              }
            }
          }
        }
        if (polyStr.length() == 0) {
          int gPos = payload.lastIndexOf("\"geometry\":\"");
          if (gPos >= 0) {
            int gEnd = payload.indexOf('\"', gPos + 12);
            if (gEnd > gPos + 12) {
              polyStr = payload.substring(gPos + 12, gEnd);
            }
          }
        }

        // Unescape JSON-escaped backslashes in polyline (e.g. \\ -> \)
        if (polyStr.indexOf('\\') >= 0) {
          polyStr.replace("\\\\", "\\");
        }

        // 2. Parse JSON for turn maneuver steps
        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, payload.c_str());
        if (err) {
          Serial.printf("AsyncNavRouting: JSON parse note: %s\n", err.c_str());
        }

        if (polyStr.length() == 0 && !err && doc["code"] == "Ok") {
          const char* poly = doc["routes"][0]["geometry"].as<const char*>();
          if (poly) polyStr = poly;
        }

        if (polyStr.length() > 0) {
          // High-speed static polyline decoding into staging array
          m_stagedRouteLen = decodePolyline(polyStr.c_str(), polyStr.length(), m_stagedRoute, 512, false);
          if (m_stagedRouteLen < 2) {
            m_netState=NET_FAILED;
            m_routeErrorExpiryMs=millis()+4000;
            snprintf(m_routeStatusMsg,sizeof(m_routeStatusMsg),"Invalid route");
            m_isFetchingRoute=false;
            return;
          }

          // Extract upcoming turn maneuvers
          m_stagedTurnCount = 0;
          if (!err && doc["code"] == "Ok") {
            JsonArray steps = doc["routes"][0]["legs"][0]["steps"].as<JsonArray>();
            for (JsonObject st : steps) {
              if (m_stagedTurnCount >= MAX_TURNS-1 && strcmp(st["maneuver"]["type"] | "", "arrive")) continue;
              if (m_stagedTurnCount >= MAX_TURNS) break;
              TurnInstruction& t = m_stagedTurns[m_stagedTurnCount];
              t.distanceMeters = st["distance"] | 0.0f;
              t.lon = st["maneuver"]["location"][0] | 0.0f;
              t.lat = st["maneuver"]["location"][1] | 0.0f;
              const char* typeStr = st["maneuver"]["type"] | "straight";
              const char* modStr = st["maneuver"]["modifier"] | "";
              const char* nameStr = st["name"] | "";
              t.type = parseManeuverType(typeStr, modStr);
              strncpy(t.streetName, nameStr, sizeof(t.streetName) - 1);
              t.streetName[sizeof(t.streetName) - 1] = '\0';
              formatInstruction(t, typeStr, modStr, nameStr);
              m_stagedTurnCount++;
            }
          }

          if (parsedDist > 0.0f) {
            m_roadDistanceM = parsedDist;
          } else if (!err && doc["code"] == "Ok") {
            m_roadDistanceM = (float)(doc["routes"][0]["distance"] | 0.0);
          }
          if (m_roadDistanceM <= 0.0f && m_stagedRouteLen > 1) {
            // Fallback: sum haversine distances of decoded points
            float sumDist = 0.0f;
            for (int k = 0; k < m_stagedRouteLen - 1; k++) {
              sumDist += haversineKm(m_stagedRoute[k].lat, m_stagedRoute[k].lon,
                                     m_stagedRoute[k+1].lat, m_stagedRoute[k+1].lon) * 1000.0f;
            }
            m_roadDistanceM = sumDist;
          }

          float distKm = m_roadDistanceM / 1000.0f;
          snprintf(m_routeStatusMsg, sizeof(m_routeStatusMsg), "Route OK: %.1f km", distKm);
          Serial.printf("AsyncNavRouting: Route ready! %d points, %d turns, %.2f km (%.1fm)\n",
                        m_stagedRouteLen, m_stagedTurnCount, distKm, m_roadDistanceM);

          // Instantly purge raw JSON structures from memory
          doc.clear();

          // Set atomic flag for Core 1 synchronization
          m_routeReady = true;
        } else {
          if (payload.indexOf("\"NoRoute\"") >= 0) {
            snprintf(m_routeStatusMsg, sizeof(m_routeStatusMsg), "No road route");
          } else if (payload.indexOf("\"Invalid") >= 0) {
            snprintf(m_routeStatusMsg, sizeof(m_routeStatusMsg), "Invalid Coords");
          } else {
            snprintf(m_routeStatusMsg, sizeof(m_routeStatusMsg), "Empty geometry");
          }
          m_netState = NET_FAILED;
          m_isFetchingRoute = false;
          m_routeErrorExpiryMs = millis() + 4000;
          uiRevision++;
          Serial.println("AsyncNavRouting: No route geometry in OSRM response");
        }
      } else {
        snprintf(m_routeStatusMsg, sizeof(m_routeStatusMsg), "Empty server data");
        m_netState = NET_FAILED;
        m_isFetchingRoute = false;
        m_routeErrorExpiryMs = millis() + 4000;
        uiRevision++;
        Serial.println("AsyncNavRouting: Empty body from OSRM");
      }
    } else {
      snprintf(m_routeStatusMsg, sizeof(m_routeStatusMsg), "HTTP error %d", httpCode);
      m_netState = NET_FAILED;
      m_isFetchingRoute = false;
      m_routeErrorExpiryMs = millis() + 4000;
      uiRevision++;
      Serial.printf("AsyncNavRouting: HTTP error %d: %s\n", httpCode, HTTPClient::errorToString(httpCode).c_str());
    }
  }

  static void formatInstruction(TurnInstruction& t, const char* type, const char* modifier, const char* street) {
    if (!type) type = "straight";
    if (!modifier) modifier = "";
    if (!street) street = "";
    bool hasStreet = (strlen(street) > 0);

    if (strcmp(type, "arrive") == 0) {
      snprintf(t.instruction, sizeof(t.instruction), "Arrive at destination");
    } else if (strcmp(type, "depart") == 0) {
      if (hasStreet) snprintf(t.instruction, sizeof(t.instruction), "Depart on %s", street);
      else snprintf(t.instruction, sizeof(t.instruction), "Depart on route");
    } else if (strcmp(type, "roundabout") == 0 || strcmp(type, "rotary") == 0) {
      if (hasStreet) snprintf(t.instruction, sizeof(t.instruction), "Roundabout to %s", street);
      else snprintf(t.instruction, sizeof(t.instruction), "Enter roundabout");
    } else if (strcmp(modifier, "right") == 0) {
      if (hasStreet) snprintf(t.instruction, sizeof(t.instruction), "Turn right on %s", street);
      else snprintf(t.instruction, sizeof(t.instruction), "Turn right");
    } else if (strcmp(modifier, "left") == 0) {
      if (hasStreet) snprintf(t.instruction, sizeof(t.instruction), "Turn left on %s", street);
      else snprintf(t.instruction, sizeof(t.instruction), "Turn left");
    } else if (strcmp(modifier, "slight right") == 0) {
      if (hasStreet) snprintf(t.instruction, sizeof(t.instruction), "Bear right onto %s", street);
      else snprintf(t.instruction, sizeof(t.instruction), "Bear right");
    } else if (strcmp(modifier, "slight left") == 0) {
      if (hasStreet) snprintf(t.instruction, sizeof(t.instruction), "Bear left onto %s", street);
      else snprintf(t.instruction, sizeof(t.instruction), "Bear left");
    } else if (strcmp(modifier, "sharp right") == 0) {
      if (hasStreet) snprintf(t.instruction, sizeof(t.instruction), "Sharp right onto %s", street);
      else snprintf(t.instruction, sizeof(t.instruction), "Sharp right");
    } else if (strcmp(modifier, "sharp left") == 0) {
      if (hasStreet) snprintf(t.instruction, sizeof(t.instruction), "Sharp left onto %s", street);
      else snprintf(t.instruction, sizeof(t.instruction), "Sharp left");
    } else if (strcmp(modifier, "uturn") == 0) {
      snprintf(t.instruction, sizeof(t.instruction), "Make a U-Turn");
    } else {
      if (hasStreet) snprintf(t.instruction, sizeof(t.instruction), "Continue on %s", street);
      else snprintf(t.instruction, sizeof(t.instruction), "Continue straight");
    }
  }

  static void tripBuzzer() {
#if defined(BUZZER_PIN) && (BUZZER_PIN >= 0)
    pinMode(BUZZER_PIN, OUTPUT);
    tone(BUZZER_PIN, 2400, 100);
#endif
  }

  // Member variables
  TaskHandle_t m_taskHandle;
  volatile NetConnState m_netState;
  std::atomic<WorkerCommand> m_workerCmd;
  volatile bool m_pendingRouteFetch;
  volatile bool m_isFetchingRoute;
  volatile bool m_routeReady;
  float m_roadDistanceM;

  char m_hotspotSsid[36];
  char m_hotspotPass[64];
  char m_statusMsg[48];
  char m_routeStatusMsg[48];
  char m_handshakeMsg[64];
  HandshakeState m_handshakeState;
  int m_internetLatencyMs;

  float m_originLat;
  float m_originLon;
  float m_destLat;
  float m_destLon;

  RoutePoint m_stagedRoute[512];
  int m_stagedRouteLen;

  TurnInstruction m_stagedTurns[MAX_TURNS];
  uint8_t m_stagedTurnCount;

  TbtNavigationState m_tbtState;
  RouteMatch match;
  float turnAt[MAX_TURNS]{};
  bool onlineRoute=false, rerouting=false;
  uint32_t rerouteMs=0;
  int alerted=-1;

  uint32_t m_connectStartMs;
  uint32_t m_routeNetSearchStartMs;
  uint32_t m_routeErrorExpiryMs;
  volatile bool m_noConnectableNetFound;
  ScannedWifiInfo m_scannedNetworks[MAX_SCANNED_WIFI];
  int m_scannedCount;

  SavedWifiCredential m_savedCreds[MAX_SAVED_WIFI];
  int m_savedCredsCount;

  uint32_t m_lastAutoScanMs;
  uint8_t m_bootRetriesLeft;
  std::atomic<bool> m_keepOnline{false}, m_manualOff{false};
  std::atomic<uint32_t> m_manualDisconnectUntilMs;
  volatile bool m_wantQuietRadio;
  bool m_radioQuietActive;

  void restoreSoftApMode() {
    bool wantAp = softApActive();
    wifi_mode_t wantMode = wantAp ? WIFI_AP_STA : WIFI_STA;
    if (WiFi.getMode() != wantMode) {
      if (!pauseAntForWifi()) return;
      WiFi.mode(wantMode);
      if (wantAp) WiFi.softAP("CycloComp", portalKey);
      wifiAntPause = false;
    } else if (wantAp && !(WiFi.getMode() & WIFI_MODE_AP)) {
      if (!pauseAntForWifi()) return;
      WiFi.softAP("CycloComp", portalKey);
      wifiAntPause = false;
    }
    m_lastAutoScanMs = 0;
    WiFi.setSleep(true);
    m_radioQuietActive = false;
  }
};

inline void AsyncNavRouting::drawManeuverIcon(CycleDisplay& disp, int cx, int cy, TurnManeuverType type, uint16_t color) {
  switch (type) {
    case MANEUVER_RIGHT:
    case MANEUVER_SHARP_RIGHT:
      // Bent right turn arrow
      disp.drawFastVLine(cx - 5, cy - 2, 8, color);
      disp.drawFastVLine(cx - 4, cy - 2, 8, color);
      disp.drawFastHLine(cx - 4, cy - 3, 7, color);
      disp.drawFastHLine(cx - 4, cy - 2, 7, color);
      disp.fillTriangle(cx + 3, cy - 7, cx + 8, cy - 2, cx + 3, cy + 3, color);
      break;
    case MANEUVER_LEFT:
    case MANEUVER_SHARP_LEFT:
      // Bent left turn arrow
      disp.drawFastVLine(cx + 4, cy - 2, 8, color);
      disp.drawFastVLine(cx + 3, cy - 2, 8, color);
      disp.drawFastHLine(cx - 3, cy - 3, 7, color);
      disp.drawFastHLine(cx - 3, cy - 2, 7, color);
      disp.fillTriangle(cx - 3, cy - 7, cx - 8, cy - 2, cx - 3, cy + 3, color);
      break;
    case MANEUVER_SLIGHT_RIGHT:
      disp.drawLine(cx - 4, cy + 5, cx + 3, cy - 3, color);
      disp.drawLine(cx - 3, cy + 5, cx + 4, cy - 3, color);
      disp.fillTriangle(cx + 5, cy - 6, cx + 6, cy + 1, cx - 1, cy - 5, color);
      break;
    case MANEUVER_SLIGHT_LEFT:
      disp.drawLine(cx + 4, cy + 5, cx - 3, cy - 3, color);
      disp.drawLine(cx + 3, cy + 5, cx - 4, cy - 3, color);
      disp.fillTriangle(cx - 5, cy - 6, cx - 6, cy + 1, cx + 1, cy - 5, color);
      break;
    case MANEUVER_UTURN:
      disp.drawCircle(cx, cy - 2, 5, color);
      disp.fillRect(cx - 5, cy, 11, 6, uiBg());
      disp.drawFastVLine(cx + 5, cy - 2, 8, color);
      disp.drawFastVLine(cx - 5, cy - 2, 8, color);
      disp.fillTriangle(cx - 8, cy + 2, cx - 5, cy + 7, cx - 2, cy + 2, color);
      break;
    case MANEUVER_ROUNDABOUT:
      disp.drawCircle(cx, cy, 6, color);
      disp.drawCircle(cx, cy, 5, color);
      disp.fillTriangle(cx + 4, cy - 6, cx + 8, cy - 1, cx + 2, cy - 2, color);
      break;
    case MANEUVER_ARRIVE:
      disp.fillCircle(cx, cy, 6, 0xF800); // Red destination disc
      disp.fillCircle(cx, cy, 3, 0xFFFF);
      disp.fillCircle(cx, cy, 1, 0xF800);
      break;
    case MANEUVER_DEPART:
    case MANEUVER_STRAIGHT:
    default:
      // Straight up arrow
      disp.drawFastVLine(cx, cy - 5, 12, color);
      disp.drawFastVLine(cx - 1, cy - 5, 12, color);
      disp.fillTriangle(cx - 5, cy - 3, cx, cy - 8, cx + 5, cy - 3, color);
      break;
  }
}

