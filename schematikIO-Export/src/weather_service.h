#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <SD_MMC.h>
#include <Adafruit_GFX.h>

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
  char locationName[28];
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

  WeatherService()
    : m_fetching(false),
      m_lastFetchAttemptMs(0),
      m_lastSdAttemptMs(0),
      m_taskHandle(nullptr),
      m_pendingLat(0.0f),
      m_pendingLon(0.0f) {
    memset(&m_data, 0, sizeof(m_data));
    m_data.locationName[0] = '\0';
  }

public:
  static WeatherService& instance() {
    static WeatherService s_instance;
    return s_instance;
  }

  const WeatherData& getData() const { return m_data; }
  bool isFetching() const { return m_fetching; }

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

  static void drawConditionIcon(Adafruit_GFX& display, int cx, int cy, int sz, int code, bool darkTheme = true) {
    uint16_t c_sun = 0xFDE0;        // Vibrant Gold / Yellow
    uint16_t c_cloud = darkTheme ? 0xCE79 : 0xDEFB; // Silver grey
    uint16_t c_cloud_top = darkTheme ? 0xE73C : 0xFFFF;
    uint16_t c_dark_cloud = darkTheme ? 0x4A69 : 0x738E; // Dark Storm Cloud
    uint16_t c_rain = 0x05BF;       // Electric Blue / Cyan
    uint16_t c_lightning = 0xFFE0;  // Vivid Yellow
    uint16_t c_snow = 0xFFFF;       // Pure White
    uint16_t c_mist = 0x9CD3;       // Slate Cyan

    if (code == 0) { // Clear Sky
      int r = sz * 30 / 100;
      display.fillCircle(cx, cy, r, c_sun);
      for (int a = 0; a < 360; a += 45) {
        float rad = a * 0.0174533f;
        int x1 = cx + (int)roundf(cosf(rad) * (r + 2));
        int y1 = cy + (int)roundf(sinf(rad) * (r + 2));
        int x2 = cx + (int)roundf(cosf(rad) * (r + sz * 16 / 100));
        int y2 = cy + (int)roundf(sinf(rad) * (r + sz * 16 / 100));
        display.drawLine(x1, y1, x2, y2, c_sun);
      }
    } else if (code == 1 || code == 2) { // Mainly Clear / Partly Cloudy
      int sr = sz * 22 / 100;
      int scx = cx - sz * 22 / 100;
      int scy = cy - sz * 20 / 100;
      display.fillCircle(scx, scy, sr, c_sun);
      int r = sr;
      for (int a = 225; a <= 360; a += 45) {
        float rad = a * 0.0174533f;
        int x1 = scx + (int)roundf(cosf(rad) * (r + 1));
        int y1 = scy + (int)roundf(sinf(rad) * (r + 1));
        int x2 = scx + (int)roundf(cosf(rad) * (r + sz * 12 / 100));
        int y2 = scy + (int)roundf(sinf(rad) * (r + sz * 12 / 100));
        display.drawLine(x1, y1, x2, y2, c_sun);
      }
      // Cloud in front
      int r1 = sz * 13 / 100;
      int r2 = sz * 18 / 100;
      int r3 = sz * 12 / 100;
      display.fillCircle(cx - sz * 15 / 100, cy + sz * 7 / 100, r1, c_cloud);
      display.fillCircle(cx + sz * 3 / 100, cy - sz * 4 / 100, r2, c_cloud_top);
      display.fillCircle(cx + sz * 18 / 100, cy + sz * 5 / 100, r3, c_cloud);
      display.fillRect(cx - sz * 15 / 100, cy, sz * 33 / 100, sz * 16 / 100, c_cloud);
    } else if (code == 3) { // Overcast
      int r1 = sz * 14 / 100;
      int r2 = sz * 19 / 100;
      int r3 = sz * 13 / 100;
      display.fillCircle(cx - sz * 15 / 100, cy + sz * 5 / 100, r1, c_cloud);
      display.fillCircle(cx + sz * 3 / 100, cy - sz * 6 / 100, r2, c_cloud_top);
      display.fillCircle(cx + sz * 18 / 100, cy + sz * 4 / 100, r3, c_cloud);
      display.fillRect(cx - sz * 15 / 100, cy - 1, sz * 33 / 100, sz * 16 / 100, c_cloud);
    } else if (code == 45 || code == 48) { // Fog / Mist
      int hw = sz * 35 / 100;
      display.drawFastHLine(cx - hw, cy - sz * 15 / 100, hw * 2, c_mist);
      display.drawFastHLine(cx - hw - 2, cy - sz * 15 / 100 + 1, hw * 2 + 4, c_mist);
      display.drawFastHLine(cx - hw + 4, cy, hw * 2 - 8, c_mist);
      display.drawFastHLine(cx - hw + 4, cy + 1, hw * 2 - 8, c_mist);
      display.drawFastHLine(cx - hw, cy + sz * 15 / 100, hw * 2, c_mist);
      display.drawFastHLine(cx - hw, cy + sz * 15 / 100 + 1, hw * 2, c_mist);
    } else if (code == 95 || code == 96 || code == 99) { // Thunderstorm
      int r1 = sz * 14 / 100;
      int r2 = sz * 18 / 100;
      int r3 = sz * 13 / 100;
      display.fillCircle(cx - sz * 15 / 100, cy - sz * 6 / 100, r1, c_dark_cloud);
      display.fillCircle(cx + sz * 3 / 100, cy - sz * 16 / 100, r2, c_dark_cloud);
      display.fillCircle(cx + sz * 18 / 100, cy - sz * 6 / 100, r3, c_dark_cloud);
      display.fillRect(cx - sz * 15 / 100, cy - sz * 8 / 100, sz * 33 / 100, sz * 14 / 100, c_dark_cloud);
      // Lightning bolt
      int bx = cx;
      display.drawLine(bx + sz * 2 / 100, cy + sz * 4 / 100, bx - sz * 6 / 100, cy + sz * 16 / 100, c_lightning);
      display.drawLine(bx + sz * 3 / 100, cy + sz * 4 / 100, bx - sz * 5 / 100, cy + sz * 16 / 100, c_lightning);
      display.drawLine(bx - sz * 6 / 100, cy + sz * 16 / 100, bx + sz * 2 / 100, cy + sz * 16 / 100, c_lightning);
      display.drawLine(bx + sz * 2 / 100, cy + sz * 16 / 100, bx - sz * 6 / 100, cy + sz * 34 / 100, c_lightning);
      display.drawLine(bx + sz * 3 / 100, cy + sz * 16 / 100, bx - sz * 5 / 100, cy + sz * 34 / 100, c_lightning);
    } else if ((code >= 71 && code <= 77) || code == 85 || code == 86) { // Snow
      int r1 = sz * 14 / 100;
      int r2 = sz * 18 / 100;
      int r3 = sz * 13 / 100;
      display.fillCircle(cx - sz * 15 / 100, cy - sz * 6 / 100, r1, c_cloud);
      display.fillCircle(cx + sz * 3 / 100, cy - sz * 16 / 100, r2, c_cloud_top);
      display.fillCircle(cx + sz * 18 / 100, cy - sz * 6 / 100, r3, c_cloud);
      display.fillRect(cx - sz * 15 / 100, cy - sz * 8 / 100, sz * 33 / 100, sz * 14 / 100, c_cloud);
      // Snowflake dots
      display.fillCircle(cx - sz * 12 / 100, cy + sz * 16 / 100, 2, c_snow);
      display.fillCircle(cx + sz * 4 / 100, cy + sz * 24 / 100, 2, c_snow);
      display.fillCircle(cx + sz * 16 / 100, cy + sz * 14 / 100, 2, c_snow);
    } else { // Rain / Drizzle / Showers (default fallback)
      int r1 = sz * 14 / 100;
      int r2 = sz * 18 / 100;
      int r3 = sz * 13 / 100;
      display.fillCircle(cx - sz * 15 / 100, cy - sz * 6 / 100, r1, c_cloud);
      display.fillCircle(cx + sz * 3 / 100, cy - sz * 16 / 100, r2, c_cloud_top);
      display.fillCircle(cx + sz * 18 / 100, cy - sz * 6 / 100, r3, c_cloud);
      display.fillRect(cx - sz * 15 / 100, cy - sz * 8 / 100, sz * 33 / 100, sz * 14 / 100, c_cloud);
      // Slanted rain drops
      display.drawLine(cx - sz * 14 / 100, cy + sz * 12 / 100, cx - sz * 18 / 100, cy + sz * 26 / 100, c_rain);
      display.drawLine(cx - sz * 13 / 100, cy + sz * 12 / 100, cx - sz * 17 / 100, cy + sz * 26 / 100, c_rain);
      display.drawLine(cx + sz * 2 / 100, cy + sz * 12 / 100, cx - sz * 2 / 100, cy + sz * 26 / 100, c_rain);
      display.drawLine(cx + sz * 3 / 100, cy + sz * 12 / 100, cx - sz * 1 / 100, cy + sz * 26 / 100, c_rain);
      display.drawLine(cx + sz * 18 / 100, cy + sz * 12 / 100, cx + sz * 14 / 100, cy + sz * 26 / 100, c_rain);
      display.drawLine(cx + sz * 19 / 100, cy + sz * 12 / 100, cx + sz * 15 / 100, cy + sz * 26 / 100, c_rain);
    }
  }

  static void drawWaterDroplet(Adafruit_GFX& display, int cx, int cy, int size, uint16_t color) {
    int r = size / 3;
    display.fillCircle(cx, cy + r / 2, r, color);
    display.fillTriangle(cx, cy - size / 2, cx - r, cy + r / 2, cx + r, cy + r / 2, color);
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

  bool saveToSdCache(const String& payload) {
    File f = SD_MMC.open("/weather.json", FILE_WRITE);
    if (!f) return false;
    f.print(payload);
    f.close();
    return true;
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

    m_data.valid = true;
    m_data.isOfflineCache = isOffline;
    m_data.lastFetchMs = millis();
    m_data.lastFetchEpoch = 0; // populated if time() is valid
    return true;
  }

  bool isDataStale() const {
    if (!m_data.valid) return true;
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
      8192,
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
    float lat = m_pendingLat;
    float lon = m_pendingLon;

    // Format coordinate-based label unless regional match
    snprintf(m_data.locationName, sizeof(m_data.locationName), "%.2f%c, %.2f%c",
             fabsf(lat), (lat >= 0.0f) ? 'N' : 'S',
             fabsf(lon), (lon >= 0.0f) ? 'E' : 'W');
    m_data.locationName[sizeof(m_data.locationName) - 1] = '\0';

    char url[512];
    snprintf(url, sizeof(url),
             "http://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f&current=temperature_2m,relative_humidity_2m,apparent_temperature,precipitation,weather_code,wind_speed_10m,wind_direction_10m,surface_pressure,pressure_msl&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,precipitation_sum,uv_index_max&timezone=auto&forecast_days=7",
             lat, lon);

    Serial.printf("WeatherService: Querying Open-Meteo: %s\n", url);

    HTTPClient http;
    http.setTimeout(7000); // 7-second network timeout
    http.begin(url);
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
            saveToSdCache(payload);
            extern uint32_t uiRevision;
            uiRevision++; // Trigger immediate screen repaint on UI thread
            Serial.printf("WeatherService: Successfully parsed weather! Temp: %.1fC, Code: %d, Daily: %d days\n",
                          m_data.curTemp, m_data.curWeatherCode, m_data.dailyCount);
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
