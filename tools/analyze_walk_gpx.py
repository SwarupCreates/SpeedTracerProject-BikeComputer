import json
import math
import xml.etree.ElementTree as ET
from datetime import datetime

print("=== SUMMARY JSON ===")
print(open("logs/walk-2026-12-13/walk-2026-12-13-11-33-16.summary.json", encoding="utf-8").read())

root = ET.parse("logs/walk-2026-12-13/walk-2026-12-13-11-33-16.gpx").getroot()
ns = {"gpx": "http://www.topografix.com/GPX/1/1"}
pts = root.findall(".//gpx:trkpt", ns)
print("Total trkpts:", len(pts))


def haversine_m(lat1, lon1, lat2, lon2):
    R = 6371000.0
    p1, p2 = math.radians(lat1), math.radians(lat2)
    dp, dl = math.radians(lat2 - lat1), math.radians(lon2 - lon1)
    a = math.sin(dp / 2) ** 2 + math.cos(p1) * math.cos(p2) * math.sin(dl / 2) ** 2
    return 2 * R * math.asin(math.sqrt(a))


parsed = []
for i, p in enumerate(pts):
    la = float(p.attrib["lat"])
    lo = float(p.attrib["lon"])
    tm_el = p.find("gpx:time", ns)
    el_el = p.find("gpx:ele", ns)
    tm = tm_el.text if tm_el is not None else ""
    el = float(el_el.text) if el_el is not None else None
    t = datetime.strptime(tm, "%Y-%m-%dT%H:%M:%SZ")
    parsed.append((i, la, lo, el, t, tm))

print(f"First: {parsed[0][5]} ({parsed[0][1]:.6f}, {parsed[0][2]:.6f})")
print(f"Last : {parsed[-1][5]} ({parsed[-1][1]:.6f}, {parsed[-1][2]:.6f})")
print(f"Wall span: {(parsed[-1][4] - parsed[0][4]).total_seconds():.0f}s")

print("\n=== ALL GAPS dt>=5s OR JUMP dist>=15m OR IMPOSSIBLE SPEED (>12 km/h) ===")
for i in range(1, len(parsed)):
    dt = (parsed[i][4] - parsed[i - 1][4]).total_seconds()
    d = haversine_m(parsed[i - 1][1], parsed[i - 1][2], parsed[i][1], parsed[i][2])
    kmh = (d / dt * 3.6) if dt > 0 else 999.0
    if dt >= 5 or d >= 15 or kmh > 12.0:
        print(
            f"idx={i:4d} {parsed[i-1][5]} -> {parsed[i][5]} dt={dt:5.0f}s "
            f"dist={d:6.1f}m spd={kmh:5.1f}km/h "
            f"({parsed[i-1][1]:.6f},{parsed[i-1][2]:.6f})->({parsed[i][1]:.6f},{parsed[i][2]:.6f})"
        )

print("\n=== CSV COVERAGE CHECK ===")
csv_lines = open("logs/walk-2026-12-13/walk-2026-12-13-11-33-16.csv", encoding="utf-8").read().splitlines()
print("CSV lines:", len(csv_lines), "head:", csv_lines[:3], "tail:", csv_lines[-3:])
rows = []
for ln in csv_lines[1:]:
    parts = ln.split(",")
    if len(parts) == 4:
        try:
            rows.append((int(parts[0]), int(parts[1]), float(parts[2]), int(parts[3])))
        except Exception:
            pass
print("CSV parsed rows:", len(rows), "sec range:", rows[0][0], "->", rows[-1][0])
csv_gaps = []
zero_spd_runs = []
run_start = None
for k in range(1, len(rows)):
    dt = rows[k][0] - rows[k - 1][0]
    if dt > 2:
        csv_gaps.append((rows[k - 1][0], rows[k][0], dt))
    if rows[k][2] < 0.05:
        if run_start is None:
            run_start = rows[k][0]
    else:
        if run_start is not None:
            if rows[k - 1][0] - run_start >= 10:
                zero_spd_runs.append((run_start, rows[k - 1][0], rows[k - 1][0] - run_start))
            run_start = None
if run_start is not None and rows[-1][0] - run_start >= 10:
    zero_spd_runs.append((run_start, rows[-1][0], rows[-1][0] - run_start))
print("CSV time gaps >2s:", csv_gaps[:20])
print("CSV zero-speed stretches >=10s (in activity sec):", zero_spd_runs[:20])
