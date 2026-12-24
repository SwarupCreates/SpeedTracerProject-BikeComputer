#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <SD_MMC.h>
#include <Adafruit_GFX.h>
#include "icons.h"

struct DailyForecast {
  char dateStr[12];     // "2026-11-12"
  char dayName[10];     // "TODAY", "FRI", "SAT"
  int weatherCode;      // WMO weather interpretation code
  float tempMin;        // Minimum temperature °C
  float tempMax;        // Maximum temperature °C
  int rainProb;         // Precipitation probability % (0..100)
  float rainSum;        // Daily precipitation sum (mm)
  float uvIndex;        // Max UV index
};

struct WeatherData {
  bool valid;
  bool isOfflineCache;
  uint32_t lastFetchEpoch;
  uint32_t lastFetchMs;
  float curTemp;
  float curFeelsLike;
  int curWeatherCode;
  float curPrecip;
  int curHumidity;
  float curWindSpeed;
  int curWindDir;
  float curPressure;
  float todayTempMin;
  float todayTempMax;
  int todayRainProb;
  float todayRainSum;
  float todayUvIndex;
  char locationName[32];
  DailyForecast daily[7];
  int dailyCount;
};

class WeatherService {
private:
  WeatherData m_data;
  volatile bool m_fetching;
  uint32_t m_lastFetchAttemptMs;
  uint32_t m_lastSdAttemptMs;
  TaskHandle_t m_taskHandle;
  float m_pendingLat;
  float m_pendingLon;
  bool m_hasSavedCoords;
  float m_savedLat;
  float m_savedLon;
  bool m_geoValid;
  float m_geoLat;
  float m_geoLon;
  char m_geoName[32];

  WeatherService()
    : m_fetching(false),
      m_lastFetchAttemptMs(0),
      m_lastSdAttemptMs(0),
      m_taskHandle(nullptr),
      m_pendingLat(0.0f),
      m_pendingLon(0.0f),
      m_hasSavedCoords(false),
      m_savedLat(0.0f),
      m_savedLon(0.0f),
      m_geoValid(false),
      m_geoLat(0.0f),
      m_geoLon(0.0f) {
    memset(&m_data, 0, sizeof(m_data));
    m_data.locationName[0] = '\0';
    m_geoName[0] = '\0';
  }

public:
  static WeatherService& instance() {
    static WeatherService s_instance;
    return s_instance;
  }

  const WeatherData& getData() const { return m_data; }
  bool isFetching() const { return m_fetching; }
  bool hasSavedCoords() const { return m_hasSavedCoords; }
  float savedLat() const { return m_savedLat; }
  float savedLon() const { return m_savedLon; }

  static const char* getWeatherDesc(int code) {
    switch (code) {
      case 0:  return "Clear Sky";
      case 1:  return "Mainly Clear";
      case 2:  return "Partly Cloudy";
      case 3:  return "Overcast";
      case 45: return "Fog";
      case 48: return "Depositing Fog";
      case 51: return "Light Drizzle";
      case 53: return "Moderate Drizzle";
      case 55: return "Dense Drizzle";
      case 56:
      case 57: return "Freezing Drizzle";
      case 61: return "Slight Rain";
      case 63: return "Moderate Rain";
      case 65: return "Heavy Rain";
      case 66:
      case 67: return "Freezing Rain";
      case 71: return "Slight Snow";
      case 73: return "Moderate Snow";
      case 75: return "Heavy Snow";
      case 77: return "Snow Grains";
      case 80: return "Light Showers";
      case 81: return "Moderate Showers";
      case 82: return "Violent Showers";
      case 85:
      case 86: return "Snow Showers";
      case 95: return "Thunderstorm";
      case 96:
      case 99: return "Severe Thunderstorm";
      default: return "Fair Weather";
    }
  }

  static uint16_t getWeatherColor(int code) {
    switch (code) {
      case 0:
      case 1:  return 0xFDE0; // Sun Gold
      case 2:  return 0xCE79; // Slate / Sun
      case 3:  return 0xB5B6; // Cloud Silver
      case 45:
      case 48: return 0x9CD3; // Mist Slate Cyan
      case 51:
      case 53:
      case 55:
      case 56:
      case 57:
      case 61:
      case 63:
      case 65:
      case 80:
      case 81:
      case 82: return 0x05BF; // Rain Blue
      case 71:
      case 73:
      case 75:
      case 77:
      case 85:
      case 86: return 0xFFFF; // Pure White Snow
      case 95:
      case 96:
      case 99: return 0xFFE0; // Lightning Yellow
      default: return 0x05BF;
    }
  }

  static const char* getWindDirStr(int deg) {
    deg = (deg % 360 + 360) % 360;
    static const char* dirs[] = {"N", "NNE", "NE", "ENE", "E", "ESE", "SE", "SSE",
                                 "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"};
    int idx = (int)((deg + 11.25f) / 22.5f) % 16;
    return dirs[idx];
  }

  static const char* getWindDirFriendly(int deg) {
    deg = (deg % 360 + 360) % 360;
    if (deg >= 338 || deg < 23)   return "FROM NORTH";
    if (deg < 68)                 return "FROM NE";
    if (deg < 113)                return "FROM EAST";
    if (deg < 158)                return "FROM SE";
    if (deg < 203)                return "FROM SOUTH";
    if (deg < 248)                return "FROM SW";
    if (deg < 293)                return "FROM WEST";
    return "FROM NW";
  }

  static const char* getDayNameFromDateStr(const char* dateStr, int dayIndex) {
    if (dayIndex == 0) return "TODAY";
    if (dayIndex == 1) return "TOM";
    if (!dateStr || strlen(dateStr) < 10) return "DAY";
    int y = atoi(dateStr);
    int m = atoi(dateStr + 5);
    int d = atoi(dateStr + 8);
    static const char* days[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
    static int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (m < 3) y -= 1;
    int w = (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
    return days[w];
  }

  static CustomIcon getConditionIcon(int code) {
    switch (code) {
      case 0:  return CustomIcon::wiDaySunnyIcon;
      case 1:  return CustomIcon::wiDaySunnyOvercastIcon;
      case 2:  return CustomIcon::wiDayCloudyIcon;
      case 3:  return CustomIcon::wiCloudyIcon;
      case 45:
      case 48: return CustomIcon::wiFogIcon;
      case 51:
      case 53:
      case 55: return CustomIcon::wiSprinkleIcon;
      case 56:
      case 57:
      case 66:
      case 67: return CustomIcon::wiRainMixIcon;
      case 61:
      case 63:
      case 65: return CustomIcon::wiRainIcon;
      case 71:
      case 73:
      case 75:
      case 77: return CustomIcon::wiSnowIcon;
      case 80:
      case 81:
      case 82: return CustomIcon::wiShowersIcon;
      case 85:
      case 86: return CustomIcon::wiDaySnowIcon;
      case 95: return CustomIcon::wiThunderstormIcon;
      case 96:
      case 99: return CustomIcon::wiStormShowersIcon;
      default: return CustomIcon::wiDayCloudyIcon;
    }
  }

  static void drawConditionIcon(Adafruit_GFX& display, int cx, int cy, int sz, int code, bool darkTheme = true) {
    uint16_t col = getWeatherColor(code);
    if (!darkTheme) {
      if (code == 0 || code == 1) col = 0xEA60;            // Rich amber-gold for daylight bg
      else if (code == 2 || code == 3) col = 0x5AEB;       // Crisp slate grey on light cards
      else if (code == 45 || code == 48) col = 0x3C76;     // Deep slate cyan
      else if ((code >= 71 && code <= 77) || code == 85 || code == 86) col = 0x4DFD; // Ice blue snow
      else if (code == 95 || code == 96 || code == 99) col = 0xDC80; // Deep storm amber
    }
    if (sz <= 0) sz = 32;
    drawCustomIcon(display, cx - sz / 2, cy - sz / 2, col, getConditionIcon(code), sz, sz);
  }

  static void drawWaterDroplet(Adafruit_GFX& display, int cx, int cy, int size, uint16_t color) {
    if (size <= 0) size = 20;
    drawCustomIcon(display, cx - size / 2, cy - size / 2, color, CustomIcon::wiRaindropIcon, size, size);
  }

  static void drawWindVector(Adafruit_GFX& display, int cx, int cy, int size, int deg, uint16_t color) {
    float rad = radians((float)deg);
    int r = size / 2;
    int tipX = cx + (int)roundf(sinf(rad) * r);
    int tipY = cy - (int)roundf(cosf(rad) * r);
    int tailX = cx - (int)roundf(sinf(rad) * r);
    int tailY = cy + (int)roundf(cosf(rad) * r);
    display.drawLine(tailX, tailY, tipX, tipY, color);
    // Arrow head
    float a1 = rad + 2.5f;
    float a2 = rad - 2.5f;
    int hLen = size / 3;
    display.drawLine(tipX, tipY, tipX - (int)roundf(sinf(a1) * hLen), tipY + (int)roundf(cosf(a1) * hLen), color);
    display.drawLine(tipX, tipY, tipX - (int)roundf(sinf(a2) * hLen), tipY + (int)roundf(cosf(a2) * hLen), color);
  }

  bool loadFromSdCache() {
    m_lastSdAttemptMs = millis();
    extern bool sdOk;
    if (!sdOk || !SD_MMC.exists("/weather.json")) return false;
    File f = SD_MMC.open("/weather.json", FILE_READ);
    if (!f) return false;
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (err) return false;

    return parseJsonDoc(doc, true);
  }

  bool saveToSdCacheDoc(JsonDocument& doc) {
    extern bool sdOk;
    if (!sdOk) return false;
    if (m_data.locationName[0] != '\0') doc["savedLocationName"] = m_data.locationName;
    if (m_hasSavedCoords) {
      doc["savedLat"] = m_savedLat;
      doc["savedLon"] = m_savedLon;
    }
    File f = SD_MMC.open("/weather.json", FILE_WRITE);
    if (!f) return false;
    serializeJson(doc, f);
    f.close();
    return true;
  }

  static bool containsWordICase(const char* haystack, const char* needle) {
    if (!haystack || !needle || !needle[0]) return false;
    size_t nLen = strlen(needle);
    for (size_t i = 0; haystack[i] != '\0'; i++) {
      size_t j = 0;
      while (j < nLen && haystack[i + j] != '\0' &&
             tolower((unsigned char)haystack[i + j]) == tolower((unsigned char)needle[j])) {
        j++;
      }
      if (j == nLen) return true;
    }
    return false;
  }

  static bool isMicroSubdivision(const char* val) {
    if (!val || !val[0]) return true;
    return containsWordICase(val, "block") ||
           containsWordICase(val, "sector") ||
           containsWordICase(val, "ward") ||
           containsWordICase(val, "pocket") ||
           containsWordICase(val, "phase");
  }

  static float calcDistanceKm(float lat1, float lon1, float lat2, float lon2) {
    float rLat1 = lat1 * (PI / 180.0f);
    float rLat2 = lat2 * (PI / 180.0f);
    float dLat = (lat2 - lat1) * (PI / 180.0f);
    float dLon = (lon2 - lon1) * (PI / 180.0f);
    float a = sinf(dLat * 0.5f) * sinf(dLat * 0.5f) +
              cosf(rLat1) * cosf(rLat2) * sinf(dLon * 0.5f) * sinf(dLon * 0.5f);
    return 6371.0f * 2.0f * asinf(constrain(sqrtf(a), 0.0f, 1.0f));
  }

  static void copyCleanLoc(char* dst, size_t dstSize, const char* src) {
    if (!dst || dstSize == 0) return;
    if (!src || !src[0]) { dst[0] = '\0'; return; }
    size_t j = 0;
    for (size_t i = 0; src[i] != '\0' && j + 1 < dstSize; i++) {
      unsigned char c = (unsigned char)src[i];
      if (c >= 32 && c < 127) dst[j++] = (char)c;
    }
    while (j > 0 && dst[j - 1] == ' ') j--;
    dst[j] = '\0';
  }

  bool reverseGeocodeLocation(float lat, float lon) {
    if (m_geoValid && m_geoName[0] != '\0' &&
        fabsf(lat - m_geoLat) < 0.004f && fabsf(lon - m_geoLon) < 0.004f) {
      strncpy(m_data.locationName, m_geoName, sizeof(m_data.locationName) - 1);
      m_data.locationName[sizeof(m_data.locationName) - 1] = '\0';
      return true;
    }

    char resolved[32] = {0};
    char fallbackResolved[32] = {0};

    // Primary: Photon OSM reverse geocoder (compact JSON returning neighbourhood/locality/city)
    {
      VerifiedClient client;
      client.setTimeout(5);
      HTTPClient http;
      char geoUrl[160];
      snprintf(geoUrl, sizeof(geoUrl), "https://photon.komoot.io/reverse?lat=%.5f&lon=%.5f", lat, lon);
      if (http.begin(client, geoUrl)) {
        http.setTimeout(5000);
        http.setUserAgent("SpeedTracer-ESP32/1.0");
        int code = http.GET();
        if (code == HTTP_CODE_OK) {
          String payload = http.getString();
          JsonDocument gdoc;
          if (!deserializeJson(gdoc, payload)) {
            JsonVariant props = gdoc["features"][0]["properties"];
            if (props.is<JsonObject>()) {
              const char* keys[] = {"locality", "suburb", "town", "village", "district", "city", "county", "state"};
              for (const char* k : keys) {
                const char* val = props[k] | "";
                if (val[0] != '\0') {
                  if (fallbackResolved[0] == '\0') copyCleanLoc(fallbackResolved, sizeof(fallbackResolved), val);
                  if (!isMicroSubdivision(val)) {
                    copyCleanLoc(resolved, sizeof(resolved), val);
                    if (resolved[0] != '\0') break;
                  }
                }
              }
            }
          }
        }
        http.end();
      }
    }

    // Fallback: BigDataCloud HTTPS reverse geocoder
    if (resolved[0] == '\0') {
      VerifiedClient verified;
      HTTPClient http;
      char bdcUrl[180];
      snprintf(bdcUrl, sizeof(bdcUrl),
               "https://api.bigdatacloud.net/data/reverse-geocode-client?latitude=%.4f&longitude=%.4f&localityLanguage=en",
               lat, lon);
      if (http.begin(verified, bdcUrl)) {
        http.setTimeout(5000);
        http.setUserAgent("SpeedTracer-ESP32/1.0");
        int code = http.GET();
        if (code == HTTP_CODE_OK) {
          String payload = http.getString();
          JsonDocument bdoc;
          if (!deserializeJson(bdoc, payload)) {
            const char* keys[] = {"locality", "city", "principalSubdivision"};
            for (const char* k : keys) {
              const char* val = bdoc[k] | "";
              if (val[0] != '\0') {
                if (fallbackResolved[0] == '\0') copyCleanLoc(fallbackResolved, sizeof(fallbackResolved), val);
                if (!isMicroSubdivision(val)) {
                  copyCleanLoc(resolved, sizeof(resolved), val);
                  if (resolved[0] != '\0') break;
                }
              }
            }
          }
        }
        http.end();
      }
    }

    if (resolved[0] == '\0' && fallbackResolved[0] != '\0') {
      strncpy(resolved, fallbackResolved, sizeof(resolved) - 1);
      resolved[sizeof(resolved) - 1] = '\0';
    }

    if (resolved[0] != '\0') {
      strncpy(m_data.locationName, resolved, sizeof(m_data.locationName) - 1);
      m_data.locationName[sizeof(m_data.locationName) - 1] = '\0';
      strncpy(m_geoName, resolved, sizeof(m_geoName) - 1);
      m_geoName[sizeof(m_geoName) - 1] = '\0';
      m_geoLat = lat;
      m_geoLon = lon;
      m_geoValid = true;
      Serial.printf("WeatherService: Resolved locality '%s'\n", m_data.locationName);
      return true;
    }
    return false;
  }

  bool parseJsonDoc(JsonDocument& doc, bool isOffline) {
    if (!doc["current"].is<JsonObject>()) return false;

    JsonObject cur = doc["current"];
    m_data.curTemp = cur["temperature_2m"] | 0.0f;
    m_data.curFeelsLike = cur["apparent_temperature"] | m_data.curTemp;
    m_data.curWeatherCode = cur["weather_code"] | 0;
    m_data.curHumidity = cur["relative_humidity_2m"] | 0;
    m_data.curPrecip = cur["precipitation"] | 0.0f;
    m_data.curWindSpeed = cur["wind_speed_10m"] | 0.0f;
    m_data.curWindDir = cur["wind_direction_10m"] | 0;
    m_data.curPressure = cur["surface_pressure"] | 0.0f;
    float pMsl = cur["pressure_msl"] | 0.0f;
    if (!isOffline && pMsl >= 870.0f && pMsl <= 1120.0f) {
      extern void updateSeaLevelBaselineFromWeather(float pMslPa);
      updateSeaLevelBaselineFromWeather(pMsl * 100.0f);
    }

    JsonObject daily = doc["daily"];
    if (daily) {
      JsonArray times = daily["time"];
      JsonArray codes = daily["weather_code"];
      JsonArray tMaxs = daily["temperature_2m_max"];
      JsonArray tMins = daily["temperature_2m_min"];
      JsonArray rains = daily["precipitation_probability_max"];
      JsonArray sums = daily["precipitation_sum"];
      JsonArray uvs = daily["uv_index_max"];

      int numDays = min((int)times.size(), 7);
      m_data.dailyCount = numDays;

      for (int i = 0; i < numDays; i++) {
        DailyForecast& df = m_data.daily[i];
        const char* tStr = times[i] | "";
        strncpy(df.dateStr, tStr, sizeof(df.dateStr) - 1);
        df.dateStr[sizeof(df.dateStr) - 1] = '\0';
        strncpy(df.dayName, getDayNameFromDateStr(df.dateStr, i), sizeof(df.dayName) - 1);
        df.dayName[sizeof(df.dayName) - 1] = '\0';

        df.weatherCode = codes[i] | 0;
        df.tempMax = tMaxs[i] | 0.0f;
        df.tempMin = tMins[i] | 0.0f;
        df.rainProb = rains[i] | 0;
        df.rainSum = sums[i] | 0.0f;
        df.uvIndex = uvs[i] | 0.0f;

        if (i == 0) {
          m_data.todayTempMax = df.tempMax;
          m_data.todayTempMin = df.tempMin;
          m_data.todayRainProb = df.rainProb;
          m_data.todayRainSum = df.rainSum;
          m_data.todayUvIndex = df.uvIndex;
        }
      }
    }

    if (doc["savedLocationName"].is<const char*>()) {
      copyCleanLoc(m_data.locationName, sizeof(m_data.locationName), doc["savedLocationName"].as<const char*>());
    }
    if (doc["savedLat"].is<float>() && doc["savedLon"].is<float>()) {
      float slat = doc["savedLat"].as<float>();
      float slon = doc["savedLon"].as<float>();
      if (isfinite(slat) && isfinite(slon) && (slat != 0.0f || slon != 0.0f)) {
        m_savedLat = slat;
        m_savedLon = slon;
        m_hasSavedCoords = true;
      }
    }

    m_data.valid = true;
    m_data.isOfflineCache = isOffline;
    if (!isOffline) m_data.lastFetchMs = millis();
    m_data.lastFetchEpoch = 0; // populated if time() is valid
    return true;
  }

  bool isSavedLocationDistant(float curLat, float curLon, float maxKm = 2.0f) const {
    if (!m_hasSavedCoords) return false;
    if (!isfinite(curLat) || !isfinite(curLon) || (curLat == 0.0f && curLon == 0.0f)) return false;
    return calcDistanceKm(curLat, curLon, m_savedLat, m_savedLon) > maxKm;
  }

  bool isDataStale(float curLat = 0.0f, float curLon = 0.0f) const {
    if (!m_data.valid || m_data.isOfflineCache || m_data.locationName[0] == '\0') return true;
    if (m_hasSavedCoords && isfinite(curLat) && isfinite(curLon) && (curLat != 0.0f || curLon != 0.0f)) {
      if (calcDistanceKm(curLat, curLon, m_savedLat, m_savedLon) >= 0.8f) return true;
    }
    return (millis() - m_data.lastFetchMs > 1800000UL); // 30 minutes
  }

  static void weatherTaskEntry(void* param) {
    WeatherService* svc = (WeatherService*)param;
    svc->executeFetch();
    svc->m_taskHandle = nullptr;
    vTaskDelete(NULL);
  }

  bool fetchWeather(float lat, float lon, bool force = false, bool sync = false) {
    if (m_fetching) return false;

    // Rate-limit: minimum 15 seconds between attempts unless forced
    if (!force && m_lastFetchAttemptMs > 0 && (millis() - m_lastFetchAttemptMs < 15000)) {
      return m_data.valid;
    }

    if (WiFi.status() != WL_CONNECTED) {
      // Offline: Attempt reading from SD card cache
      if (!m_data.valid && (m_lastSdAttemptMs == 0 || millis() - m_lastSdAttemptMs > 15000)) {
        loadFromSdCache();
      }
      return m_data.valid;
    }

    if (isnan(lat) || isnan(lon) || (lat == 0.0f && lon == 0.0f)) {
      return false;
    }
    m_pendingLat = lat;
    m_pendingLon = lon;
    m_fetching = true;
    m_lastFetchAttemptMs = millis();

    if (sync) {
      executeFetch();
      return m_data.valid;
    }

    BaseType_t res = xTaskCreatePinnedToCore(
      weatherTaskEntry,
      "weatherFetch",
      10240,
      this,
      1,
      &m_taskHandle,
      0 // Core 0 (background radio/network core)
    );

    if (res != pdPASS) {
      m_fetching = false;
      m_taskHandle = nullptr;
      return false;
    }

    return true;
  }

  void executeFetch() {
    TlsSessionGuard tls(2000UL, 32768UL, 1);
    if (!tls.locked()) {
      Serial.println("WeatherService: TLS busy or low internal RAM, using cache");
      if (!m_data.valid) loadFromSdCache();
      m_fetching = false;
      return;
    }
    float lat = m_pendingLat;
    float lon = m_pendingLon;
    // Default coordinate label only if both live geocoder services fail
    bool movedFromSaved = m_hasSavedCoords && (calcDistanceKm(lat, lon, m_savedLat, m_savedLon) >= 0.5f);
    m_savedLat = lat;
    m_savedLon = lon;
    m_hasSavedCoords = true;

    if (m_data.locationName[0] == '\0' || movedFromSaved || (m_geoValid && calcDistanceKm(lat, lon, m_geoLat, m_geoLon) >= 0.5f)) {
      snprintf(m_data.locationName, sizeof(m_data.locationName), "%.2f%c, %.2f%c",
               fabsf(lat), (lat >= 0.0f) ? 'N' : 'S',
               fabsf(lon), (lon >= 0.0f) ? 'E' : 'W');
      m_data.locationName[sizeof(m_data.locationName) - 1] = '\0';
    }

    reverseGeocodeLocation(lat, lon);

    char url[512];
    snprintf(url, sizeof(url),
             "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f&current=temperature_2m,relative_humidity_2m,apparent_temperature,precipitation,weather_code,wind_speed_10m,wind_direction_10m,surface_pressure,pressure_msl&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,precipitation_sum,uv_index_max&timezone=auto&forecast_days=7",
             lat, lon);

    Serial.printf("WeatherService: Querying Open-Meteo: %s\n", url);

    VerifiedClient verified;
    HTTPClient http;
    http.setTimeout(7000); // 7-second network timeout
    http.begin(verified, url);
    http.setUserAgent("ESP32-CycleComputer-Weather/1.0");
    http.addHeader("Accept", "application/json");

    int httpCode = http.GET();
    Serial.printf("WeatherService: HTTP GET result %d\n", httpCode);

    bool ok = false;
    if (httpCode == HTTP_CODE_OK) {
      String payload = http.getString();
      if (payload.length() > 50) {
        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, payload);
        if (!err) {
          ok = parseJsonDoc(doc, false);
          if (ok) {
            saveToSdCacheDoc(doc);
            extern uint32_t uiRevision;
            uiRevision++; // Trigger immediate screen repaint on UI thread
            Serial.printf("WeatherService: Successfully parsed weather! Loc: '%s', Temp: %.1fC, Code: %d, Daily: %d days\n",
                          m_data.locationName, m_data.curTemp, m_data.curWeatherCode, m_data.dailyCount);
          }
        } else {
          Serial.printf("WeatherService: JSON deserialization error: %s\n", err.c_str());
        }
      }
    } else {
      Serial.printf("WeatherService: HTTP failed (%d). Attempting SD cache fallback...\n", httpCode);
      if (!m_data.valid) {
        loadFromSdCache();
      }
    }

    http.end();
    m_fetching = false;
  }
};
