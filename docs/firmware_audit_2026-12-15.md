# SpeedTracer firmware and peripheral audit

15 December 2026 · ESP32-S3 · working tree based on b91d683, including the local logging and ANT+ fixes

## Decision

Protect recorded rides first. Then measure and reduce background power while keeping the normal dashboard readable and GPS responsive. The most useful next features are dependable offline routes, wheel-based distance through GPS gaps and recovery after a restart. Each can work without a phone.

This review covers active PlatformIO sources, sensor and radio drivers, recording, the companion portal, map preparation, build artifacts and prior board observations. Line numbers reference this working tree under `firmware/src/` unless stated otherwise. This is a source audit with host tests, not an electrical measurement, hardware endurance test or competitor benchmark.

## 1. Protect the ride

| Priority | Finding and evidence | Change and verification |
|---|---|---|
| First | The three interrupted rides had zero-byte CSV files. CSV gets a row each second but no explicit periodic flush. GPX and FIT flush individual points. FIT patches its header, scans the entire file byte by byte and appends a CRC only at close. See `activity_archive.h:45–92`, `activity_fit.h:95–159,271–315`. | Add a compact sequential journal with sequence numbers, checksums and periodic durable checkpoints. Start with a five-second interval. Recover to a new file, preserving the original. As an interim measure flush CSV with existing track checkpoints, check each write and seek, and read CRC data in blocks. Test resets during recording, finalization and recovery. |
| First | `firmware.cpp:4900–4974` holds a point for the next GPS fix. `commitTrackPoint` receives sample time but FIT uses `fitNow()`, GPX uses `time(nullptr)`, and HR, speed, power and distance come from later live values. A normal point can be about three seconds out of sync, longer across gaps. | Capture UTC, monotonic time, position, sensor values and freshness together. Filter the position separately. Record a one-second FIT stream even if the map breadcrumb stays sparse. Replay a sharp speed change and check that its location, time and power align. The 21:13:50 GPX stamp in the crash investigation is a write time, not an exact GPS acquisition time. |
| First | `firmware.cpp:2034–2055` lets a workout start in live mode when storage is unavailable. The SD mount permits five simultaneous files. A map pack and three activity files can use four before logs, weather, transfers or recovery. | Require an explicit choice to proceed without recording. Show persistent recording health and last successful checkpoint age. Track open failures and prioritize the writer over previews and downloads. Test full, missing and slow cards. |
| First | `settings_app.h:6–16` writes the time to NVS. `firmware.cpp:4603–4609,4683–4694` requests this every 30 seconds and again every minute with valid GPS. That is approximately 180 persistence calls per hour, not 180 sector erases. The RTC already restores time. | Keep RAM time current. Use the RTC when healthy and checkpoint NVS on deliberate shutdown, major correction or a much slower fallback interval. Preserve offline cold boot without a working RTC. Coalesce pressure baseline changes too (`firmware.cpp:61–75`). |
| First | The previous crash dump implicated an ANT+ ISR fetching flash during a clock write. The corrected ELF places `ant_espphy_ticks` and the timer in IRAM and the division helper in ROM. The previous short idle test had ANT+ disabled. | Keep the fix. Audit every ISR callee and constant after toolchain changes. Test ANT+ on, paired and unpaired, alongside Wi-Fi scans, phone time sync and flash writes. Archive matching ELF, map and build hash for each release. A single dump does not explain every reset. |

## 2. Where to look for battery savings

The order below is a test priority. The actual ranking depends on brightness, coverage, connected sensors and riding time.

| Area | Current behavior | Recommended policy |
|---|---|---|
| Backlight | `quick_settings.h:6442–6488` only auto-blanks outside an activity. A paused ride still counts as started. Blanking turns off PWM and suppresses rendering, but the firmware does not issue a panel sleep command there. | Keep normal ride brightness user-controlled. Add optional dimming on pause and an endurance mode with a minimum readable level, instant touch wake and full brightness before turns. Test panel sleep and wake separately. A dark theme alone does not lower the configured PWM. |
| Wi-Fi | SoftAP starts at boot. A connected station prevents quiet mode even when no transfer is running. When disconnected, eligible scans start after four seconds and repeat every 45 seconds. Screen blanking is not a quiet-mode trigger. See `firmware.cpp:3940–3943,4626–4638`, `async_nav_routing.h:1060–1074,1118–1145`. | Open the portal on demand with an idle timeout. Allow brief sync windows after saving. Let active uploads, assist downloads and genuine navigation requests keep Wi-Fi awake. Back off failed scans. Preserve BLE sensor connections independently. |
| Duplicate connection attempts | `doScanWifi()` can save a candidate to NVS and SD and call `doConnectHotspot()`. The automatic caller selects and connects again after the scan returns. See `async_nav_routing.h:260–297,1133–1144,1277–1289`. | Make scanning return results only. One owner selects and connects once. Only persist credentials on explicit save. Assert one connection attempt per scan in logs. |
| Idle sensors | Blank idle is not a paused session. IMU updates can run every 15 ms, compass every 25 ms, pressure reads every 100 ms. Both pressure driver setups request 50 Hz. `firmware.cpp:963,988,4705–4720,5173`, `qmi8658.h:95,278`, `geprc.h:385–392`. | In blank idle, use IMU standby unless steps or wake motion are needed, slow or stop compass reads, and lower pressure conversion rate as well as polling. Restore full rates before activity, calibration or level mode. Retune time-dependent filters after rate changes. |
| CPU and touch | CPU stays at 240 MHz. Main-loop delay changes from 4 to 10 ms when blanked. Touch still polls about every 80 ms at rest. `firmware.cpp:4639–4648`, `quick_settings.h:6464–6488`. | Reduce idle work and wakeups first. Test lower clocks only after validating PWM, I²C, GNSS UART, SD, BLE and tap wake. Keep active map rendering fast. Do not enter deep sleep while recording. |
| GNSS and BLE | Active recording or navigation requests 5 Hz GNSS even with the screen off. Idle blank requests a five-second measurement interval. Saved disconnected BLE sensors are retried every 15 seconds. `firmware.cpp:4672–4679`, `ble_sensors.h:288`. | Keep 5 Hz for normal cycling. Compare 1 Hz on steady sections in an optional endurance profile. Verify actual receiver current, distance and corner fidelity. Back off reconnects for absent sensors outside workouts. Keep ANT+ opt-in. |

### Make the power numbers trustworthy

`firmware.cpp:4649–4663` estimates load from constants. `settings_app.h:671–706` also estimates charge current and remaining runtime using a nominal 3,000 mAh pack. These values are not current measurements. USB power changes the recorded charging state and radio policy, so USB-connected idle observations are not battery-life evidence.

Measure battery-side average current and energy under repeatable conditions. For each state, stabilize for two minutes, run ten minutes and repeat three times in alternating order. Log average mA, mWh, brightness, GPS rate, Wi-Fi state, radio peers, maximum loop delay, SD latency and dropped records. Record cold-start energy separately.

1. Blank idle with Wi-Fi off, then AP only, connected station and disconnected scanning.
2. Same open-sky dashboard at 25%, 50% and 100% brightness with radios off except GNSS.
3. Same dashboard with BLE HR, ANT+ listening, then a paired ANT+ sensor.
4. Repeat with map following, turn alerts, pause and post-save sync. Compare one change at a time.

For a planning budget with 15% reserve, 3,000 × 0.85 = 2,550 mAh nominal usable capacity. A 12-hour target allows **213 mA**, 16 hours **159 mA**, and 20 hours **128 mA** average at the battery, rounded. Replace the nominal capacity with measured usable capacity. These are targets, not predicted runtimes. A future board revision should expose charge status and battery current or use a fuel gauge.

## 3. Use the available hardware better

* **Wheel distance.** The only positive `distAccum` update is inside GPS processing (`firmware.cpp:4812–4833`). External speed can validate movement but does not carry distance through a tunnel. Use fresh wheel revolution deltas and calibrated circumference, switch sources explicitly and re-anchor GPS without double counting. Preserve zeros, distinguish stale data and handle counter wrap. This also enables indoor rides.
* **Sensor selection.** `ble_sensors.h:411–443` applies fresh ANT+ readings after BLE. Add a preferred source per metric and a stable device binding, with explicit fallback and source indicators. Test two nearby HR straps and a dual-protocol sensor.
* **Rendering.** `firmware.cpp:863–905,5396–5494` hashes all 300 tiles on a normal refresh and transfers full frames when scrolling. A 240 × 320 RGB565 frame is 153,600 bytes, at least 15.36 ms on the configured 80 MHz SPI bus before overhead. Invalidate visible widgets only. Cache static dial and basemap layers in PSRAM. Measure frame time and dropped GPS bytes before introducing DMA. Keep interrupt data and essential transfer buffers internal.
* **Memory.** The board previously reported about 8.0 million free PSRAM bytes at idle but temporarily only 50 KB of free internal heap. These pools are not interchangeable. Record largest free internal block, minimum free heap and task stack margins under map plus TLS load. Stream Strava uploads instead of allocating a whole FIT file up to 4 MiB (`strava_sync.h:145–172`). Reserve space for recording before loading optional tiles.
* **CPU readings.** `system_logs.h` estimates work before the first idle period in each tick. It can miss work after idle resumes. Use it as a trend, and validate it against task runtime counters or idle-time instrumentation before tuning frequencies.

## 4. Maps and phone-free operation

The offline basemap is useful. New route requests still rely on a network service. Prioritize reliable offline course following, elevation previews, off-course guidance and reverse-track return before attempting regional on-device route calculation.

* **Reproduced compiler defect.** `tools/compile_map_tiles.py:118–155` groups vertices by containing tile without intersecting crossing edges. With synthetic primary-road nodes at latitude 22.48 and longitudes −0.001 and +0.001, the actual extractor emitted zero features. A same-tile control emitted one. A four-point crossing lost its middle span. Clip each segment into every traversed tile, share boundary endpoints, clip polygons separately and regenerate packs. Verify seams visually and with fixtures.
* **Coverage.** `map_tile_cache.h:126–143` opens the first valid hardcoded pack. A small city pack can shadow a regional one. Discover packs, select by coverage and fall back per missing tile. Sort indexes on the computer and verify ordering on load before skipping the existing boot sort.
* **Long courses.** `async_nav_routing.h:41,647–665,1449–1463` reduces geometry to 512 points by stride and caps maneuver storage at 32. Preserve turns and endpoints when simplifying, page cues from SD and show a warning if guidance is incomplete. Test a 100 km course with more than 32 turns and a self-intersection.
* **Independent portal.** Keep the browser companion optional. Replace the shared AP password with device-specific pairing, stop auto-joining unknown open networks, require authorization for personal data and settings, return only credential presence and verify server certificates. Review `firmware.cpp:3940–4042`, `async_nav_routing.h:1176–1202,1629`, and the TLS clients in Strava, AssistNow and weather. Offer offline GPX import, local FIT export, configuration backup and a diagnostic export that omits secrets.

### Host verification

Run `python tools/audit_map_packs.py` from the repository root. All three local archives passed header, index uniqueness, range, tile and feature-bound checks. All indexes were unsorted. The runtime currently sorts them. Structural validity cannot detect missing roads.

| Pack | Tiles | Index bytes | Largest tile bytes |
|---|---:|---:|---:|
| Kolkata test | 55 | 660 | 52,092 |
| Kolkata | 342 | 4,104 | 50,872 |
| West Bengal | 33,414 | 400,968 | 50,872 |

The packaged `firmware/bin/firmware.bin` and current PlatformIO application have different SHA-256 hashes. Treat them as separate builds. Generate the installer, matching ELF, partition table, build flags and checksums together. The linked ELF showed no `lv_` text symbols, so removing the LVGL dependency is a build-time experiment, not a demonstrated battery saving.

## 5. Suggested release gates

1. **Recorder reliability.** Force resets on a test card at each save stage. Require readable recovered activities, monotonic timestamps, no duplicated distance and no more than the chosen checkpoint interval lost. Repeat with storage full and intermittent GPS.
2. **Power and radio stability.** Run the measurement matrix, then a 12-hour mixed-use test including at least 40 minutes of idle operation, the previous failure window, and separate ANT+ enabled trials. Record resets, radio outages, RAM lows and energy per hour.
3. **Navigation independence.** Follow a long imported course with Wi-Fi off, cross a pack boundary, deliberately go off route and complete a reverse-track return. Export the activity locally without a cloud account.
4. **Cycling features.** Build on validated one-second records to add customizable data pages, manual and automatic laps, interval workouts, power and HR zones, climb profiles and bike-specific odometers. Keep setup and playback available on the device.

## 6. Barometric Altitude Reference Overhaul (`fix/altitude-reference`)

* **Root causes fixed:** Removed duplicated un-gated GPS baseline snapping blocks in `firmware.cpp`, slowed the 20 s GPS bleed loop to a 20-minute time constant (`3 Pa/min` hard cap), expired manual (`userAltCal`) and NVS baselines after bounded windows instead of locking indefinitely, and bridged `WeatherService` (Core 0) live `pressure_msl` updates safely via atomic handoff.
* **Model & priority (`firmware/src/altitude_reference.h`):** `MANUAL` (3 h expiry) > `WEATHER` (`pressure_msl`, < 3 h age) > `GPS_AVG` (`satellites >= 8`, UBX `vAcc <= 8 m` or fallback `hdop < 1.0 && pdop < 1.5`, 60–90 s weighted median window `>= 15` samples) > stale/`NONE` (restored NVS baselines > 2 h or missing `seaEpoch` are display-only until replaced; legacy `userAltCal=true` migrates as expired).
* **Ride freeze & elevation isolation:** Baseline freezes during active recording (`rideStarted && !ridePaused`), permitting at most one initial snap if `NONE`/stale before altitude is recorded. Elevation gain/loss uses a fixed ride-start barometric baseline (`s_rideElevSeaLevelPa`).
* **Diagnostics & optional wind compensation:** Appended `pressure_pa,baseline_pa,baseline_src,gps_alt_m,gps_vacc_m` to activity `.csv` (`activity_archive.h`, FIT/GPX unchanged), added `ALT_STATUS` / `CMD:ALT_STATUS` serial reporting, added opt-in `altDynK` (default `0.0`) with `tools/fit_dynamic_pressure.py`, and verified logic via host C++ tests (`tests/run_altitude_tests.ps1`).
