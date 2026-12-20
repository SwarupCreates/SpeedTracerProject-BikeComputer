# SpeedTracer Project — End-to-End Engineering Context

> **Purpose:** Complete hardware, firmware architecture, build/flash workflow, UI/feature inventory, diagnostics, and open hardware/software caveats for handing off to another engineering session without re-discovery.

---

## 1. Project Overview

**SpeedTracer** (internally `CycloComp V2` in web UI/headers) is an ESP32-S3 multi-sport GPS computer and handheld navigator supporting **Cycling (`SPORT_RIDE`)**, **Running (`SPORT_RUN`)**, and **Walking (`SPORT_WALK`)** modes, built on the **Waveshare ESP32-S3-Touch-LCD-2.8** (V2 Rev1.1, 240x320 SPI TFT with capacitive touch) inside a custom 3D-printed enclosure with an external GEPRC M1025Q GPS+Compass puck, external barometer, and 3000mAh Li-Po pack.

- **Workspace Root:** `c:\Users\srpcr\Desktop\Codespace\SpeedTracerProject`
- **Primary Firmware Project:** `firmware/` (PlatformIO, `esp32-s3-devkitc-1`, Arduino framework). `firmware/src/` is the single source of truth.
- **Other Directories:**
  - `docs/` (`README.md`, `architecture/system_architecture.md`, `roadmap/roadmap.md`, `sample/` sample FIT/GPX)
  - `enclosure/` (3D print STLs / 3MF files: `Speedtracer.stl`, `gpstracking1234.stl`, `gps locator*.zip`)
  - `hardware/`, `maps/` (`.osm.pbf` and `.pak` vector basemap tiles), `tools/`, `artwork/`, `font/`, `icons/`

---

## 2. Hardware Architecture & Pinout

### Core Board: Waveshare ESP32-S3-Touch-LCD-2.8 (Rev1.1 V2)
- **MCU:** ESP32-S3 (QFN56 rev v0.2), 240MHz Dual-Core, 8MB Quad Flash, 8MB OPI PSRAM (`board_build.psram_type = opi`).
- **Display:** 240x320 ST7789 SPI TFT (`lcdSPI`: SCK=`GPIO 40`, MOSI=`GPIO 45`, CS=`GPIO 42`, DC=`GPIO 41`, RST=`GPIO 39`, Backlight PWM=`GPIO 5` active-high).
  - Backed by a PSRAM `16-bit RGB565` framebuffer (`240 * 320 * 2` = ~153.6 KB) inside `CycleDisplay` (`GFXcanvas16`) with 16x16 FNV-hashed dirty-tile SPI transfer (`display.refresh()`).
- **Touch Controller (`touchBus`, Wire 1):** CST3530 capacitive touch at `0x58` on `SDA=GPIO 1`, `SCL=GPIO 3`, INT=`GPIO 4`, RST=`GPIO 2`.
- **SD Card (`SD_MMC`):** 1-bit SDMMC (`SCK=14`, `CMD/MOSI=17`, `D0/MISO=16`, `CS=21`). Note: GPS hardware / SD cards share `SD_MMC` 1-bit bus for `.fit`, `.gpx`, `.csv`, `.summary.json`, `/maps/*.pak`, `/assistnow.ubx`.
- **Power & Battery Circuit:**
  - `GPIO 7`: `SYS_EN` / Power Latch (`HIGH` to stay latched on; pulled `LOW` to cut power / shutdown).
  - `GPIO 6`: `KEY_BAT` power button input (`INPUT_PULLUP`, EXT0 wakeup `LOW`).
  - `GPIO 8`: `BAT_ADC` (`analogReadMilliVolts(8)` * `3.0` from `200k + 100k` resistor divider).
  - Onboard charger IC (ETA6098-class PMIC) drives the green hardware `Charge` LED directly; **neither `5V VBUS` nor `CHRG/STAT` is wired to any ESP32-S3 GPIO on this PCB.** (`VBus` and unused `IO18` sit adjacent on the 12-pin expansion header.)
- **USB:** Native `USB_SERIAL_JTAG` (`ARDUINO_USB_CDC_ON_BOOT=1`, `ARDUINO_USB_MODE=1`, `D- = GPIO 19`, `D+ = GPIO 20`). On PC, enumerated on `COM4` (`115200` baud).

### Peripherals on Primary Shared I2C Bus (`Wire`, `SDA=GPIO 11`, `SCL=GPIO 10`)
- **QMC5883L (`0x0D`):** 3-axis magnetometer on the external GEPRC M1025Q puck (`compass` in `geprc.h`). Supports figure-8 horizontal calibration, yaw/declination offset saved in NVS.
- **QMI8658 (`0x6B`, fallback `0x6A`):** Onboard 6-axis IMU (`imu` in `qmi8658.h`) used for:
  - Complementary-filtered road pitch / gradient (`gradePercent`, `pitchDeg`, `rollDeg`) with handlebar zero calibration and face-up/face-down handling.
  - Peak/valley pedometer step counting, cadence (SPM), adaptive stride length estimation, and fallback walking speed (`stepCount`, `stepCadenceSpm`, `strideLengthM`, `walkingPaceMinKm`).
- **PCF85063A (`0x51`):** Onboard hardware Real-Time Clock (`RtcClock` in `rtc_clock.h`), storing UTC across reboots when battery/coin cell maintains power. Boot restores UTC on start; synced automatically by SNTP, GPS UTC, BLE Apple CTS (`0x1805`), web UI `/time`, or post-upload script `CMD:SYNC_TIME <epoch>`.
- **Barometer (`0x46`/`0x47` or `0x77`/`0x76`):** Supports **7Semi BMP581** (`0x46` secondary / `0x47` default, 8x pressure OSR, 2x temp OSR, IIR coeff 3, 50Hz ODR) with **BMP3XX** (`0x77`/`0x76`) fallback. Tracks live sea-level offset (`dynamicSeaLevelPa`, `userBaroOffsetPa`) with optional Open-Meteo surface pressure anchoring and manual elevation calibration (`calibrateAltitudeTo()` / `CMD:CAL_ALT`).
- **Optional MCP23X17 (`0x20`):** Polled if present (`buttonsOk`; currently `BUTTONS_OK:0` on current build without external button module).

### GPS Module (`gpsSerial` UART1)
- **Module:** **GEPRC M1025Q** (u-blox M10 GNSS + QMC5883L compass), wired `RX=GPIO 44`, `TX=GPIO 43` at `115200` baud (`4096` byte RX buffer).
- **Protocol (`geprc.h`):** Parses binary `UBX-NAV-PVT` (`92` bytes, converts into synthetic `$GPRMC`/`$GPGGA` for `TinyGPSPlus`, plus `pDOP` gate) and NMEA `$GxGSV` (filtering out Signal ID `0` untracked almanac entries). Configures sport-aware `dynModel` (`3` Pedestrian for Walk, `0` Portable/Bike for Ride/Run) and rate. Also tracks `UBX-MGA-ACK` counts during AssistNow injection.

---

## 3. Dual-Core Task & Radio Architecture

Careful core isolation keeps real-time radios smooth and prevents SPI/SD/I2C bus contention:

- **Core 0:**
  - **ANT+ TDMA Stack (`ant_sensors.cpp` / `esp32-ant`):** Receives ANT+ HRM (`ANTPLUS_DEVTYPE_HRM`), Speed/Cadence (`ANTPLUS_DEVTYPE_BIKE_SPDCAD`), and Cycling Power (`ANTPLUS_DEVTYPE_BIKE_POWER`) into volatile globals (`antHR`, `antSpeed`, `antCad`, `antPower`, RSSI, devId).
  - **BLE (`NimBLE`, `ble_sensors.h`):** Up to 3 simultaneous peripheral slots (Heart Rate `0x180D`, CSC `0x1816`, Cycling Power `0x1818`) plus Apple Current Time Service (`0x1805`) client/server sync.
  - **Wi-Fi / HTTP WebServer / `AsyncNavRouting` Worker (`async_nav_routing.h`):** STA/AP management, OSRM routing / turn-by-turn maneuver extraction, Nominatim geocoding, Open-Meteo `WeatherService`, and local web dashboard (`/` `/status` `/time` `/ble` `/config` `/nav` `/upload` `/export` `/log`).
  - **Power-Aware Radio Quiet Mode:** `wantQuietWifi` silences SoftAP/background scans while waiting for GPS or recording offline rides on battery (`firmware.cpp:3511`).
- **Core 1 (`setup` / `loop` UI & File Owner):**
  - Owns `display`, `touchBus`, primary `Wire` I2C bus (note `RtcClock::queueSyncFromWorker()` defers I2C RTC writes from Core 0 workers to Core 1!), `gpsSerial` UART, and **all `SD_MMC` file I/O** (`AssistNowService` runs HTTPS network downloads on a Core 1 worker while UI is idle, writing `/assistnow.ubx` safely on Core 1 so Core 0 ANT+ TDMA is untouched).
  - Adaptive CPU clock scaling (`240 MHz` active, `160 MHz` when screen blanked or locked in hero clock mode; APB stays 80 MHz).

---

## 4. Firmware Module Inventory (`firmware/src/` — 25 Files)

| File | Lines | Responsibility |
| --- | ---: | --- |
| `firmware.cpp` | 4,231 | Main app entrypoint, PSRAM display (`CycleDisplay`), shared AA map/shape rasterizer (`mapRenderLineAA`, `mapFillPolygonAA`, `mapFillCircleAA`), barometer/altitude calibration, `updateBattery()`, live workout dashboards (`SCR_DASH`, `SCR_METRICS`, `SCR_MAP`, `SCR_CONTROLS`), auto-pause & manual-resume detection, FIT/GPX recording loop, serial `CMD:` CLI, adaptive CPU/Wi-Fi control |
| `quick_settings.h` | 5,772 | Home launcher (`HOME_MAIN`), Apps grid/list/honeycomb (`HOME_APPS` — 10 apps), Quick Settings pull-down, Wi-Fi manager & on-screen keyboard, standalone Maps viewer (`drawMapViewerApp`, `drawMapSelfLocApp`, `renderMapTiles`), GPS radar/waiting gate (`HOME_RIDES`/pre-start), Compass app (`HOME_COMPASS`), Weather app (`HOME_WEATHER`), Sensors pairing UI (`HOME_SENSORS`), GPS Assist app (`HOME_GPS_ASSIST`), File browser (`HOME_FILES`), CST3530 touch driver & screen lock/blanking wake state machine |
| `route_archive.h` | 1,031 | Past Rides/Routes list (`HOME_ROUTES`), FIT/GPX/CSV/`.summary.json` reader, anti-aliased route overview card (`drawActivitySquareMap`), zoomed basemap+track inspector (`previewDraw`), HR/Speed/Power graphs |
| `settings_app.h` | 979 | Minimalist settings UI (`SET_MAIN`, Theme/Font, Language, Time/Region, Security PIN, Battery diagnostics, Power/Shutdown screen, Factory Reset) |
| `async_nav_routing.h` | 1,653 | Async Wi-Fi STA/AP manager, saved Wi-Fi credentials (`MAX_SAVED_WIFI 16`), OSRM turn-by-turn routing & HUD (`renderTbtHud`), `MAX_TURNS 32` |
| `assistnow_service.h` | 655 | u-blox AssistNow Predictive Orbits: Thingstream ZTP provisioning (`chipcode`), `1/3/7/14`-day `.ubx` download to `/assistnow.ubx`, paced `256`-byte UART injection & `UBX-MGA-ACK` tracking. Zero hardcoded user tokens |
| `map_tile_cache.h` | 381 | Zoom-14 vector `.pak` reader (`/maps/kolkata_z14.pak`, etc.) with `3x3` (`9`-tile) PSRAM LRU sliding window (`MapFeatureType`: motorway..cycleway, water, park) |
| `weather_service.h` | 499 | Open-Meteo current + 7-day forecast fetcher, offline SD cache, supplies live surface MSL pressure `pMslPa` to altimeter |
| `geprc.h` | 330 | `GeprcGps` UBX-NAV-PVT + NMEA GSV parser & M10 configurator; `Compass` QMC5883L driver & calibration |
| `qmi8658.h` | 436 | `Qmi8658` 6-axis IMU complementary pitch/roll/grade filter + walking step/cadence/stride detector |
| `ble_sensors.h` | 344 | `NimBLE` multi-slot HRM/CSC/Power client + Apple CTS time sync |
| `ant_sensors.cpp` / `ant_sensors.h` | 154 / 29 | Core 0 ANT+ TDMA decoder for HRM, Speed/Cadence, Power |
| `rtc_clock.h` | 178 | `RtcClock` PCF85063A (`0x51`) UTC read/write + SNTP & thread-safe sync queue |
| `activity_fit.h` / `activity_archive.h` | 70 / 141 | Garmin FIT 1.0 binary writer + companion `.gpx`, `.csv` (including barometric `pressure_pa,baseline_pa,baseline_src,gps_alt_m,gps_vacc_m`), and `.summary.json` writers; `altitudeAvailable()` / `speedAvailable()` gates (no fake 0s) |
| `altitude_reference.h` | 522 | Pure C++17 sea-level pressure reference model (`MANUAL`/`WEATHER`/`GPS_AVG`), weighted median GPS filter, NVS expiry/migration, and ride freeze |
| `icons.h`, `custom_icon_masks.h`, `lvgl_icons.h` | 295 / 1365 / 197 | Status bar/battery/compass/puck AA vector drawers (`drawCompassCoin`, `drawMapHeadingMarker`) and alpha-masked bitmap icons |
| `boot_logo.h`, `metropolis_fonts.h`, `system_fonts.h`, `smooth_*.h` | ~20,400 | Anti-aliased RGB565 brand artwork + multi-weight typography assets |

---

## 5. Key Subsystems & Recent Architectural Changes

1. **Map & Vector Anti-Aliasing (`firmware.cpp`, `quick_settings.h`, `route_archive.h`, `icons.h`):**
   - All map renderers (Live Activity Map, standalone Maps app, Dropped Pin / Self-Location previews, Past Routes square overview & zoomed inspector, Compass Coin, and Self-Location Puck) were just unified onto shared PSRAM AA primitives: `mapRenderLineAA()`, `mapFillPolygonAA()` (4x4 MSAA, 16 alpha levels via `blendText`), and `mapFillCircleAA()`, using subpixel `float` projections.
2. **AssistNow GPS Fast Fix + GPS Assist App (`assistnow_service.h`, `quick_settings.h`):**
   - On-device **GPS Assist** app lets any end user enter their Thingstream ZTP token / chipcode via on-screen keyboard, toggle Auto-Sync and Orbit Horizon (`1/3/7/14` days), and view a step-by-step `"See How To"` setup guide without hardcoding tokens in firmware.
   - Works alongside PCF85063A RTC (`0x51`) so offline cold starts already have accurate UTC time before GPS lock.
3. **No-Fake-Data Telemetry Policy (`activity_archive.h`, `firmware.cpp`):**
   - Sensors report `NAN` / `--` / `nullptr` until validated/calibrated (`altitudeAvailable()`, `speedAvailable()`, `ride.altM = NAN` until calibrated or GPS-alt fixed).
4. **3 Sport Modes + Auto-Pause / Manual-Resume Prompt (`firmware.cpp`, `qmi8658.h`):**
   - Modes cycle Ride -> Run -> Walk. Walk uses QMI8658 IMU for step count/SPM/stride/grade and GPS for pace/speed.
   - Manual pause throttles GPS checks and pops a 10-second `"You seem to have resumed your activity"` confirmation (`RESUME NOW` / `KEEP PAUSED`) if movement/displacement is detected.
5. **Barometric Altitude Reference Model (`altitude_reference.h`, `firmware.cpp`, `activity_archive.h`):**
   - **Priority order:** `MANUAL` (3 h expiry) > `WEATHER` (Open-Meteo `pressure_msl` when online, < 3 h age) > `GPS_AVG` (`sats >= 8`, UBX `vAcc <= 8 m` or `hdop < 1.0 && pdop < 1.5`, 60–90 s weighted median `>= 15` samples, `tau = 1200 s`, hard cap `3 Pa/min`) > stale/`NONE`. Restored NVS baselines (`seaLevelPa`, `seaSrc`, `seaEpoch`) > 2 h old or missing timestamp stay display-only until replaced; legacy `userAltCal=true` migrates as expired.
   - **Freeze & elevation isolation:** Baseline freezes while `rideStarted && !ridePaused` (allowing one initial snap if stale/`NONE` before any ride altitude is recorded). Climb/descent hysteresis tracks pressure altitude against a fixed ride-start baseline (`s_rideElevSeaLevelPa`).
   - **Optional wind compensation & diagnostics:** `Config::altDynK` (default `0.0`, off; fitted with `tools/fit_dynamic_pressure.py`) adjusts pressure as `measured + altDynK * v_ms^2`. Activity `.csv` appends `pressure_pa,baseline_pa,baseline_src,gps_alt_m,gps_vacc_m` (FIT and GPX layouts unchanged).

---

## 6. Build, Flash & Serial Verification Workflow

```powershell
# Compile & Upload to COM4 (PlatformIO)
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e esp32-s3-devkitc-1 -t upload --upload-port COM4
```
- **Latest Verified Build (`2026-12-13`):** Compiles cleanly with zero warnings (`RAM: 39.7%` = `130,212 / 327,680 B`, `Flash: 61.1%` = `2,042,397 / 3,342,336 B`), flashed to `COM4`.
- **Post-Upload Script (`firmware/tools/sync_time_post_upload.py`):** Automatically waits 2.5s after upload and sends `CMD:SYNC_TIME <epoch>` on `COM4` so the RTC/system clock stays synced.
- **Useful Serial Commands (`115200` baud over `COM4`, `DtrEnable=$false`, `RtsEnable=$false`):**
  - `CMD:SYS_INFO`, `CMD:BAT`, `CMD:ASSIST_STATUS`, `CMD:ASSIST_SYNC`, `CMD:ASSIST_INJECT`, `CMD:RTC_CHECK`, `CMD:IMU`, `CMD:IMU_CALIBRATE`, `CMD:CAL_ALT <meters>`, `CMD:ALT_STATUS`, `CMD:SEA_LEVEL_PA`, `CMD:COMPASS_DEBUG`, `CMD:I2C_SCAN`, `CMD:GPS_ID`, `CMD:GPS_LOG`, `CMD:WEATHER`.
- **Host Unit Tests (`tests/run_altitude_tests.ps1`):** Compiles and runs `tests/test_altitude_reference.cpp` with WinLibs `g++` (`-std=c++17 -O2 -Wall -Wextra -Werror`).

---

## 7. Known Open Issues & Parked Items

### Parked: Battery Percentage & Charger Detection (`updateBattery()` in `firmware.cpp:1218-1448`)
Currently parked for a future cleanup/upgrade pass. Known root causes audited on `2026-12-13`:
1. **No Hardware `VBUS`/`CHRG` Pin Wired on PCB:** `HWCDC::isPlugged()` only detects USB `SOF` packets from a PC host (not dumb wall/iPhone chargers). Worse, when `COM4` is closed/idle on Windows, USB Selective Suspend stops SOF frames so `HWCDC::isPlugged()` drops to `0` (`usbHost=0`) while still plugged into the PC.
2. **Broken Voltage-Delta Wall-Charger Guess:** Lines `1277-1285` require `stepDelta >= +110mV` for 2 consecutive 1-second samples while `s_lastRawVbat` updates every sample (`L1332`), making 2 consecutive jumps unreachable; meanwhile `trendDelta >= +80mV` (24s) misses high-SoC wall charging (`90%+`) and can false-trigger when Wi-Fi load drops on battery.
3. **Percentage Counted Down While Charging (`100 -> 98 -> 97 -> 94 -> 93%`):** `updateBattery(true)` runs in `setup()` before screen/GPS/Wi-Fi loads stabilize, `chgOffset` (`-60mV`) pulls `target` below `100%`, and lines `1404-1414` explicitly permit `batteryPercent--` while `batteryCharging == true`.
4. **Recommended Future Fix:**
   - **Best (Hardware + 3 lines of software):** Wire `VBus` from the left 12-pin header through a 2-resistor voltage divider (e.g., `10kΩ + 10kΩ` -> max `2.5V`, never raw `5V`) into unused `IO18` (`GPIO 18`) for exact hardware charger detection (`digitalRead(18) || HWCDC::isPlugged()`), and replace the 230-line heuristic block with a clean monotonic charging % guard + post-boot stabilization.
   - **Software-Only Alternative:** Remove voltage-jump wall-charger guessing altogether (accepting that wall bricks only light the board's green LED), delay initial SoC latch until peripherals settle, remove `chgOffset` oscillation, and disallow `batteryPercent--` while `batteryCharging` is `true`.
