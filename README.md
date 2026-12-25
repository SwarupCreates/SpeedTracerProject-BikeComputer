<p align="center">
  <img src="artwork/banner.png" alt="SpeedTracer - Sunlight Cycling Navigation Computer" width="100%">
</p>

# SpeedTracer
### Multi-Sport GPS Computer & Offline Vector Navigator

[![PlatformIO](https://img.shields.io/badge/PlatformIO-ESP32--S3-orange.svg)](https://platformio.org/)
[![Framework](https://img.shields.io/badge/Framework-Arduino-blue.svg)](https://www.arduino.cc/)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

**SpeedTracer** is an open-source, DIY multi-sport GPS computer and handheld navigator inspired by modern Garmin Edge, Wahoo ELEMNT, and Magene units.

Built around the **Waveshare ESP32-S3-Touch-LCD-2.8** (240x320 IPS capacitive touch display, 8 MB Flash, 8 MB OPI PSRAM) inside a custom 3D-printed enclosure with an external **GEPRC GEP-M1025Q** u-blox M10 GNSS + compass puck, precision barometric altimeter, hardware RTC, and 3000mAh Li-Po pack, SpeedTracer delivers high-contrast Daylight & Dark themes, smooth PSRAM anti-aliased maps, dual-core BLE + ANT+ sensor telemetry, and standalone activity recording.

---

## Current Project Status

SpeedTracer is running on real outdoor hardware in daily field testing (validated on multi-hour rides and 2.5+ hour walks at ~18% battery drain per ~2h 26m active lockscreen walk with 5–6s warm/assisted GPS locks).

- **Implemented & Active Hardware**:
  - **Display & UI**: Waveshare ESP32-S3-Touch-LCD-2.8 (ST7789V2 FSPI + CST3530 capacitive touch) driven by a 16-bit PSRAM framebuffer with dirty-tile SPI refresh and shared PSRAM 4x4 MSAA / anti-aliased rendering (`mapRenderLineAA`, `mapFillPolygonAA`, `mapFillCircleAA`).
  - **GNSS & Magnetometer**: GEPRC GEP-M1025Q (u-blox M10 binary `UBX-NAV-PVT` + `GSV` + `QMC5883L` 3-axis compass) with EMI copper-foil harness shielding.
  - **Onboard IMU & RTC**: `QMI8658` 6-axis IMU (complementary pitch/road grade %, pedometer step count, SPM cadence, adaptive stride length) + `PCF85063A` hardware RTC (`0x51`) with UTC persistence across reboots.
  - **Barometric Altimeter**: `7Semi BMP581` (with `BMP3XX` fallback) fused with Open-Meteo MSL pressure tracking, manual elevation calibration, and sample-glitches hysteresis.
  - **Power**: 3000mAh Li-Po battery latched via `SYS_EN` (`GPIO 7`) + `KEY_BAT` (`GPIO 6`) sleep/wake; adaptive CPU clock scaling (`240 MHz` active / `160 MHz` idle-lockscreen).
- **Known Open Item**:
  - Hardware `VBUS`/`CHRG` pin is not exposed by the stock Waveshare PCB to an ESP32 GPIO, so wall-brick vs PC-USB charge detection relies on USB `SOF` heuristics (see [docs/PROJECT_CONTEXT.md](docs/PROJECT_CONTEXT.md) for wiring options).

---

## Key Features

* **Three Multi-Sport Modes (Ride, Run, Walk)**:
  * Live **Ride** animated speedometer dial, **Run** pace/cadence/HR dashboard, and **Walk** IMU step-count / cadence (SPM) / stride-length / GPS pace screens.
  * Auto-Pause with hysteresis + displacement checks, plus Manual Pause with automatic 10-second `"You seem to have resumed your activity"` confirmation prompt.
  * Short-session guard (`< 200m`) prompting `"Save anyways"` or `"Don't Save"` on stop.
* **Offline Vector Maps & Turn-by-Turn Navigation**:
  * Zoom-14 vector basemap `.pak` tile engine (`/maps/*.pak`) with `O(log N)` binary-search index lookup, precomputed per-feature AABB culling, and a **16-slot PSRAM LRU cache** (9 active viewport tiles + 7 warm neighbors).
  * Centered heading-up `mapAutoFollow` pointer locking, async **OSRM** routing, **Nominatim** destination search, Google Maps link/coordinate launcher from the phone web portal, and `200ms` multi-waypoint turn-by-turn HUD advancement.
* **Fast GPS Lock (u-blox AssistNow + Adaptive Power & Filtering)**:
  * Built-in **GPS Assist** app with on-screen keyboard to provision your own u-blox Thingstream ZTP token / chipcode (no hardcoded tokens), auto-sync 1/3/7/14-day `/assistnow.ubx` predictive orbits, download quota tracking, and an on-device `"See How To"` setup guide.
  * Adaptive GPS polling intervals (`200ms` active ride/map/nav, `1000ms` paused, `2000ms` idle UI, `5000ms` screen blanked), UBX `double`-precision coordinates with `hAcc` / `sAcc` / `pDOP` quality gates, post-dropout coherence settling, triangle detour rejection, and automatic `<trkseg>` breaks across indoor dead zones.
* **Dual-Core Wireless Sensors (Core 0 Radios)**:
  * **ANT+ TDMA (`esp32-ant`)**: Native Core 0 ANT+ receiver with strict per-category NVS bindings (`HRM`, `Speed`, `Cadence`, `Power` on dedicated channels `0..3`) plus a CRC-verified multi-device discovery channel (`ANT_SCAN_CH`), keeping Speed+Cadence combo channels isolated to bound categories. Strict Wi-Fi ↔ ANT+ mutual exclusion keeps `WiFi` OFF during rides and ANT+ scans (preventing `INT_WDT` coexist resets) while preserving the 4 s ANT+ boot head start and clean `WIFI_STA` handoff afterward.
  * **BLE (`NimBLE-Arduino`)**: Up to 4 concurrent BLE sensor slots (`0x180D` HRM including Apple Watch **HeartBLE**/**HeartCast**, `0x1816` CSC, `0x1818` Power) + Apple Current Time Service (`0x1805`). Active BLE scans/connects cleanly pause ANT+ and resume ANT+ coexistence immediately afterward, with `~2s` boot auto-reconnect and background BLE RPA recovery for rotating Apple Watch addresses.
  * **Unified Sensors App, Live Arrays & Quick Settings**:
    * Promoted `Sensors` (`CustomIcon::msDiagnosticsIcon`) in `All Apps` featuring alternating 6s BLE / 6s ANT+ auto-discovery, 48s real-time telemetry graphs, animated crank/heart hero screens (responsive `0.10s` stop damping on coasting), **HR Zone (Z1–Z5)** color-coded HRM cards, and `DISCONNECT` unpair controls.
    * Full-width **4-Sensor Array Cards** in both the **Homepage hero** (with live BPM/KMH/RPM/W values or `--` disabled states) and the **top Quick Settings shortcut pill**, paired with system-level **Bluetooth** and **ANT+** ON/OFF toggles displaying connected sensor counts.
* **Weather, Compass / Level & Utility Apps**:
  * **All Apps** launcher with **Grid**, **List**, and **Honeycomb** layouts (`Maps`, `Sensors`, `Compass`, `Weather`, `My Activities`, `Past Routes`, `Settings`, `Activity Settings`, `My Files`, `GPS Assist`, `StravaSync`, `HeartRate`, `Stitcher`).
  * **Weather App**: Open-Meteo current conditions + 7-day forecast with locality geocoding, **Erik Flowers Weather Icons**, and offline SD cache (`/weather.json`).
  * **Compass & Level Mode**: Smooth spring-damped compass rose + live pitch/roll digital level bubble.
  * **Icon System**: Custom anti-aliased LVGL alpha masks built from **Erik Flowers Weather Icons** (`icons/weather/`) and **Google Material Symbols Rounded** (`icons/material/`).
* **FIT / GPX / CSV Recording & StravaSync**:
  * Streams binary Garmin **FIT 1.0** files alongside **GPX 1.1**, 1 Hz **CSV**, and `.summary.json` into `/activities/` on MicroSD with real-time HR, Speed, Cadence, Power, Step Count, Elevation, Grade, and Calories.
  * **StravaSync App**: Direct HTTPS Strava API v3 upload with automatic OAuth2 `refresh_token` renewal, optional Auto-Sync on save, manual `.fit` upload picker, and Wi-Fi / Hotspot QR code companion links.
  * **Past Routes & Saved Activities** viewer with square mini-maps, zoomable route inspection, HR/Speed/Power/Cadence charts, total step counts (`K` formatting for walks), and Strava sync controls.
  * **Activity Stitcher App**: Auto-detects closely timed same-sport activities (`<= 2 h` gap) with a one-tap **Suggested Stitch** prompt, multi-select checkbox list, color-coded pure route preview (no basemap layer, top-left vertical distance legend), stitched HR/Cadence/Speed/Power/Altitude graphs with split markers, and **Save as new** or **Stitch & delete** modes. Uses 4 KB PSRAM-buffered single-pass CSV/FIT/GPX streaming, `<trkseg>` gap breaks, per-segment FIT `lap` messages, symmetric `2.5 m / 2.0 m` elevation hysteresis, and full FIT header/body CRC-16 verification.
  * **Web Companion Portal** (`CycloComp` AP at `192.168.4.1` or local Wi-Fi IP): Export `.fit`/`.gpx`/`.csv` activities, decode Google Maps short/full links directly into device Turn-by-Turn Nav, configure Strava OAuth & AssistNow tokens, manage BLE sensors, and view live telemetry.

---

## Wiring & Pinout Guide

| Peripheral / Function | Signal | ESP32-S3 GPIO | Notes |
| --- | --- | --- | --- |
| **Display (ST7789V2)** | SCK / MOSI / CS / DC / RST / BL | `40 / 45 / 42 / 41 / 39 / 5` | FSPI + PSRAM RGB565 canvas |
| **Touch (CST3530)** | SDA / SCL / INT / RST | `1 / 3 / 4 / 2` | Secondary I2C bus |
| **Shared Sensor I2C** | SDA / SCL | `11 / 10` | `QMC5883L` (`0x0D`), `QMI8658` (`0x6B`), `PCF85063A` (`0x51`), `BMP581`/`BMP3XX`, optional `MCP23017` (`0x20`) |
| **GPS (GEPRC M1025Q)** | RX (from GPS TX) / TX (to GPS RX) | `44 / 43` | UART1 @ `115200` baud, powered from `3V3` |
| **MicroSD (`SD_MMC`)** | SCK / CMD / D0 / CS | `14 / 17 / 16 / 21` | 1-bit SDMMC mode |
| **Power & Battery** | `SYS_EN` / `KEY_BAT` / `BAT_ADC` | `7 / 6 / 8` | Active high power latch; 1/3 resistor divider on GPIO 8 |

For complete connector and pin reservations, see [hardware/pinouts/pin_reservation.md](hardware/pinouts/pin_reservation.md).

---

## Quickstart & Building from Source

1. Install [VS Code](https://code.visualstudio.com/) with the [PlatformIO IDE extension](https://platformio.org/) (or PlatformIO CLI).
2. Clone this repository and build from `firmware/`:
   ```bash
   git clone https://github.com/SwarupCreates/SpeedTracerProject-BikeComputer.git
   cd SpeedTracerProject-BikeComputer/firmware
   pio run -e esp32-s3-devkitc-1
   ```
3. Flash directly over USB Type-C (`COM4` on Windows or `/dev/ttyACM0` on Linux/macOS):
   ```bash
   pio run -e esp32-s3-devkitc-1 -t upload --upload-port COM4
   ```
   A post-upload script (`firmware/tools/sync_time_post_upload.py`) automatically syncs the onboard `PCF85063A` RTC via `CMD:SYNC_TIME` after flashing.

*(Precompiled binaries and `flash.bat` / `flash.sh` are also available in `firmware/bin/` for quick `esptool` flashing without a compiler.)*

---

## Repository Structure

```
SpeedTracerProject/
├── firmware/
│   ├── src/
│   │   ├── firmware.cpp          # Main loop, AA renderers, live activity dash & FIT/GPX loop
│   │   ├── quick_settings.h      # Launcher, Quick Settings, Maps, Weather, Compass, GPS Assist, Touch UI
│   │   ├── route_archive.h       # Saved activities/routes viewer, GPX parser, Strava & graphs
│   │   ├── settings_app.h        # Settings UI, PIN lock, battery/power & theme/font/layout controls
│   │   ├── async_nav_routing.h   # Wi-Fi manager, OSRM routing, turn-by-turn HUD
│   │   ├── assistnow_service.h   # u-blox AssistNow ZTP provisioning & UBX ephemeris injection
│   │   ├── strava_sync.h         # Direct Strava API v3 FIT uploader & OAuth2 token refresh
│   │   ├── map_tile_cache.h      # Zoom-14 .pak vector basemap reader & 16-slot PSRAM LRU cache
│   │   ├── weather_service.h     # Open-Meteo current + 7-day forecast & SD cache
│   │   ├── geprc.h               # GEPRC M1025Q UBX-NAV-PVT/GSV GPS & QMC5883L compass driver
│   │   ├── qmi8658.h             # QMI8658 IMU road pitch/grade & pedometer/stride engine
│   │   ├── ble_sensors.h         # NimBLE HRM / CSC / Power + Apple CTS client
│   │   ├── ant_sensors.cpp/.h    # Core 0 ANT+ TDMA decoder
│   │   ├── rtc_clock.h           # PCF85063A RTC UTC sync & SNTP manager
│   │   ├── activity_fit.h        # Garmin FIT 1.0 binary activity writer
│   │   ├── activity_archive.h    # GPX 1.1, CSV & summary archive writers
│   │   ├── stitcher_core.h       # Pure C++ stitcher: auto-suggest, FIT codec/CRC, hysteresis
│   │   ├── stitcher_service.h    # 4 KB PSRAM-buffered FIT/GPX/CSV/summary stitch backend
│   │   ├── stitcher_ui.h         # On-device Stitcher app (select, route preview, graphs, save)
│   │   └── custom_icon_masks.h   # 176 anti-aliased Weather Icons & Material Symbols masks
│   ├── bin/                      # Standalone esptool flash scripts & offsets
│   └── platformio.ini            # PlatformIO build & library dependencies
├── icons/
│   ├── weather/                  # 32 Erik Flowers Weather Icons SVGs
│   ├── material/                 # 76 Google Material Symbols Rounded SVGs
│   └── *.svg                     # Custom SpeedTracer root SVGs
├── maps/                         # Basemap prep & vector .pak assets
├── enclosure/                    # 3D-printable enclosure CAD/STL/3MF models
├── hardware/                     # Board pinouts & connector reservations
├── docs/                         # PROJECT_CONTEXT.md, architecture & roadmap docs
└── tools/                        # Icon mask generators, GPX filter tests & diagnostic scripts
```

---

## Contributing & License

Contributions, enclosure improvements, and bug reports are welcome via issues and pull requests. Licensed under the [MIT License](LICENSE).
