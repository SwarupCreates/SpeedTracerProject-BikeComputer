# Ride diagnostics

Open **Settings → Logs** after a restart. Avoid clearing events until you have copied the files from the card.

* **Events** shows the latest 64 entries, newest first. Swipe vertically for older entries. Times use the device clock or show uptime when the clock is unavailable. A missing close means the previous log had a start without a corresponding close. The warning is timestamped at the next boot. The last recorded track point is a better estimate of when recording stopped.
* **Battery** shows the recorded history until the first detected full charge. Charging at 98% or higher followed by unplugging starts a new cycle. The graph keeps both ends and reduces intermediate detail on long cycles. Charger detection is approximate on the stock board.
* **System** shows estimated CPU load per core, internal heap usage and PSRAM usage. CPU alerts require two consecutive samples at or above 80%. Memory alerts trigger at 82% internal heap usage, below 56 KB free internal heap, or 85% PSRAM usage. Repeated alerts of the same type have a one-minute cooldown.

## Interpreting a restart

Compare `/system_logs.txt` with `/bat_hist.csv` and the matching files under `/activities/`. A shutdown or restart request is logged before the corresponding power transition. A sudden power loss or watchdog reset can prevent any final entry. Logs require a writable SD card to survive a reboot.

`INT_WDT` identifies an interrupt watchdog reset. It does not identify the offending code. If retained ANT+ events exist, firmware appends their timestamps in microseconds and event arguments to `/crash_trace.txt`. These timestamps belong to the preceding boot.

## 15 December 2026 crash investigation

The pre-update device dump passed CRC32 verification and its ELF hash prefix
(`f4e38352afc7e245`) matched the application read from flash. The original
symbol ELF was unavailable. Function identification used the saved stack,
old image call targets, instruction matches against the rebuilt ELF, and
the old image's string literals.

* The loop task was writing the `clock` namespace's `epoch` key via
  `Preferences::putULong`, NVS and `esp_flash_write`. Stack values included
  21:13:51 IST, one second after the third GPX's final point.
* The Bluetooth interrupt stack contained `hook_scan_rx` and `decode_rx_desc`.
  The latter loaded target `0x4207da38` from `0x40374a1c`. The saved PC was
  `0x4207da3a`, inside the flash-resident entry of `ant_espphy_ticks`.
* The likely failure was an interrupt fetching flash code during the flash
  cache transition. The two cores share this constraint. The old scan
  started automatically, without any explicit pairing request.
* The corrected build puts the helper and timer in IRAM and uses ROM for
  the division routine. Check these placements again after SDK updates.
  This dump cannot establish the cause of the other resets.

## Bench checks

1. Boot with a writable card. Leave ANT+ off and check idle operation, Wi-Fi scans and a short recording. Save it and check for matching start and save events.
2. Restart from the power dialog during a test activity. Check for the restart request, activity close and next boot. Verify that the files can be opened.
3. Repeat with **Quick Settings → ANT+ → Turn On** and check BLE scanning and Wi-Fi connection separately. ANT+ defaults to off after every reboot. Record which radios were active if a reset occurs.
4. Check battery history before and after a restart, then across a detected full charge and unplug. Verify that partial charges retain the earlier graph.
