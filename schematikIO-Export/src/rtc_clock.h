#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <time.h>
#include <sys/time.h>
#include <esp_sntp.h>

// NXP PCF85063A Real-Time Clock on shared Wire bus (0x51).
// Stores UTC time across power cycles when backed by RTC coin cell / rail.
class RtcClock {
public:
  static constexpr uint8_t I2C_ADDR = 0x51;

  bool chipPresent = false;
  bool bootRestored = false;
  bool oscStopped = true;
  bool liveUtcTrusted = false;
  bool sntpConfigured = false;
  uint32_t lastSyncEpoch = 0;
  volatile uint32_t pendingSyncEpoch = 0;

  static RtcClock& instance() {
    static RtcClock inst;
    return inst;
  }

  // Thread-safe (never touches I2C): call from BLE/worker tasks to queue an RTC write on Core 1.
  void queueSyncFromWorker(time_t utcEpoch) {
    if (utcEpoch >= 1704067200) {
      liveUtcTrusted = true;
      lastSyncEpoch = (uint32_t)utcEpoch;
      pendingSyncEpoch = (uint32_t)utcEpoch;
    }
  }

  static uint8_t bcdToDec(uint8_t val) {
    return (uint8_t)(((val >> 4) * 10) + (val & 0x0F));
  }

  static uint8_t decToBcd(uint8_t val) {
    return (uint8_t)(((val / 10) << 4) | (val % 10));
  }

  static int64_t utcCalendarToEpoch(int year, int month, int day, int hour, int minute, int sec) {
    int y = year - (month <= 2 ? 1 : 0);
    int era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153U * (unsigned)(month + (month <= 2 ? 9 : -3)) + 2U) / 5U + (unsigned)day - 1U;
    unsigned doe = yoe * 365U + yoe / 4U - yoe / 100U + doy;
    int64_t days = (int64_t)era * 146097LL + (int64_t)doe - 719468LL;
    return days * 86400LL + (int64_t)hour * 3600LL + (int64_t)minute * 60LL + (int64_t)sec;
  }

  bool probe() {
    Wire.beginTransmission(I2C_ADDR);
    chipPresent = (Wire.endTransmission() == 0);
    return chipPresent;
  }

  bool readUtc(time_t& outUtc, bool& outOscStopped) {
    outUtc = 0;
    outOscStopped = true;
    if (!probe()) return false;

    Wire.beginTransmission(I2C_ADDR);
    Wire.write((uint8_t)0x04);
    if (Wire.endTransmission() != 0) return false;
    if (Wire.requestFrom(I2C_ADDR, (uint8_t)7) != 7) return false;

    uint8_t reg[7];
    for (int i = 0; i < 7; i++) reg[i] = Wire.read();

    outOscStopped = (reg[0] & 0x80) != 0;
    int sec = bcdToDec(reg[0] & 0x7F);
    int min = bcdToDec(reg[1] & 0x7F);
    int hr  = bcdToDec(reg[2] & 0x3F);
    int day = bcdToDec(reg[3] & 0x3F);
    int mon = bcdToDec(reg[5] & 0x1F);
    int yr  = 2000 + (int)bcdToDec(reg[6]);

    if (yr < 2025 || yr > 2099 || mon < 1 || mon > 12 || day < 1 || day > 31 ||
        hr > 23 || min > 59 || sec > 59) {
      return false;
    }

    int64_t ep = utcCalendarToEpoch(yr, mon, day, hr, min, sec);
    if (ep < 1735689600LL) return false;
    outUtc = (time_t)ep;
    return true;
  }

  // Call right after Wire.begin() in setup().
  // Overwrites frozen NVS clock only when 0x51 reports OS==0 and valid date.
  bool beginAndRestore() {
    time_t rtcUtc = 0;
    bool osFlag = true;
    bool valid = readUtc(rtcUtc, osFlag);
    oscStopped = osFlag;
    if (valid && !osFlag) {
      struct timeval tv = { .tv_sec = rtcUtc, .tv_usec = 0 };
      settimeofday(&tv, nullptr);
      bootRestored = true;
      liveUtcTrusted = true;
      lastSyncEpoch = (uint32_t)rtcUtc;
      Serial.printf("RTC(0x51): Restored live UTC epoch %lu (OS=0)\n", (unsigned long)rtcUtc);
      return true;
    }
    Serial.printf("RTC(0x51): present=%d oscStopped=%d valid=%d (awaiting SNTP/GPS/host sync)\n",
                  (int)chipPresent, (int)oscStopped, (int)valid);
    return false;
  }

  bool writeUtc(time_t utcEpoch, bool markTrusted = true, bool forceI2c = false) {
    if (utcEpoch < 1704067200) return false;
    if (markTrusted) {
      liveUtcTrusted = true;
      lastSyncEpoch = (uint32_t)utcEpoch;
    }

    // Throttle repetitive GPS/SNTP I2C writes unless forced or oscillator was stopped
    static uint32_t lastWriteMs = 0;
    uint32_t nowMs = millis();
    if (!forceI2c && !oscStopped && lastWriteMs != 0 && (nowMs - lastWriteMs < 60000UL)) {
      return chipPresent;
    }

    if (!probe()) return false;

    struct tm utc = {};
    gmtime_r(&utcEpoch, &utc);

    // Ensure Control_1 STOP=0, 24h mode
    Wire.beginTransmission(I2C_ADDR);
    Wire.write((uint8_t)0x00);
    Wire.write((uint8_t)0x00);
    if (Wire.endTransmission() != 0) return false;

    Wire.beginTransmission(I2C_ADDR);
    Wire.write((uint8_t)0x04);
    Wire.write((uint8_t)(decToBcd((uint8_t)utc.tm_sec) & 0x7F)); // Clear OS bit (bit 7 = 0)
    Wire.write(decToBcd((uint8_t)utc.tm_min));
    Wire.write(decToBcd((uint8_t)utc.tm_hour));
    Wire.write(decToBcd((uint8_t)utc.tm_mday));
    Wire.write((uint8_t)(utc.tm_wday & 0x07));
    Wire.write(decToBcd((uint8_t)(utc.tm_mon + 1)));
    Wire.write(decToBcd((uint8_t)((utc.tm_year + 1900) % 100)));
    if (Wire.endTransmission() != 0) return false;

    oscStopped = false;
    lastWriteMs = nowMs;
    return true;
  }

  // Call on Core 1 loop(): processes queued worker syncs and non-blocking SNTP updates.
  void pollSntpSync() {
    uint32_t queued = pendingSyncEpoch;
    if (queued >= 1704067200) {
      pendingSyncEpoch = 0;
      writeUtc((time_t)queued, true, true);
    }
    if ((WiFi.getMode() & WIFI_MODE_STA) == 0 || WiFi.status() != WL_CONNECTED) {
      return;
    }
    if (!sntpConfigured) {
      configTzTime("IST-5:30", "pool.ntp.org", "time.google.com", "time.cloudflare.com");
      sntpConfigured = true;
    }
    if (sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {
      time_t now = time(nullptr);
      if (now >= 1704067200) {
        if (writeUtc(now, true, false)) {
          Serial.printf("RTC(0x51): Synced via SNTP UTC %lu\n", (unsigned long)now);
        }
      }
    }
  }
};
