"""
Rebuild cleaned GPX, summary.json, and Garmin FIT 1.0 binary for walk-2026-12-13-11-33-16
from the pulled logs, and upload them onto the ESP32 SD card via COM4.
"""

import json
import math
import os
import struct
import time
import xml.etree.ElementTree as ET
from datetime import datetime, timezone
import serial

RAW_GPX = "logs/walk-2026-12-13/walk-2026-12-13-11-33-16_cleaned.gpx"
RAW_CSV = "logs/walk-2026-12-13/walk-2026-12-13-11-33-16.csv"
RAW_SUM = "logs/walk-2026-12-13/walk-2026-12-13-11-33-16.summary.json"

OUT_DIR = "logs/walk-2026-12-13/corrected"
os.makedirs(OUT_DIR, exist_ok=True)
OUT_GPX = os.path.join(OUT_DIR, "walk-2026-12-13-11-33-16.gpx")
OUT_SUM = os.path.join(OUT_DIR, "walk-2026-12-13-11-33-16.summary.json")
OUT_FIT = os.path.join(OUT_DIR, "walk-2026-12-13-11-33-16.fit")

FIT_EPOCH_OFFSET = 631065600  # seconds between 1970-01-01 and 1989-12-31


def fit_crc(crc, byte_val):
    crc ^= byte_val
    for _ in range(8):
        crc = (crc >> 1) ^ 0xA001 if (crc & 1) else (crc >> 1)
    return crc


def hav_km(la1, lo1, la2, lo2):
    r = 6371.0
    p1, p2 = math.radians(la1), math.radians(la2)
    dp, dl = math.radians(la2 - la1), math.radians(lo2 - lo1)
    a = math.sin(dp / 2) ** 2 + math.cos(p1) * math.cos(p2) * math.sin(dl / 2) ** 2
    return 2 * r * math.asin(math.sqrt(a))


# Parse cleaned GPX segments & also sanitize <ele> jumps > 4m between consecutive samples
root = ET.parse(RAW_GPX).getroot()
ns = {"gpx": "http://www.topografix.com/GPX/1/1"}
segments_raw = root.findall(".//gpx:trkseg", ns)

# Recover unfiltered <ele> from original GPX by exact timestamp so baro clamp starts from raw baro values
orig_root = ET.parse("logs/walk-2026-12-13/walk-2026-12-13-11-33-16.gpx").getroot()
orig_ele_by_ts = {}
for p in orig_root.findall(".//gpx:trkpt", ns):
    tm = p.find("gpx:time", ns).text
    el = float(p.find("gpx:ele", ns).text)
    orig_ele_by_ts[tm] = el

clean_segments = []
last_good_ele = None
ele_gain_m = 0.0
elev_min = None
elev_max = None

all_pts = []
cum_km = 0.0
prev_pt_in_seg = None

for seg in segments_raw:
    seg_pts = []
    prev_pt_in_seg = None
    for p in seg.findall("gpx:trkpt", ns):
        lat = float(p.attrib["lat"])
        lon = float(p.attrib["lon"])
        tm = p.find("gpx:time", ns).text
        ep = int(datetime.strptime(tm, "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc).timestamp())

        raw_ele = orig_ele_by_ts.get(tm, float(p.find("gpx:ele", ns).text))
        # Clamp barometer I2C spikes (>4.5m jump or outside local walk range 0..35m)
        if 0.0 <= raw_ele <= 35.0:
            if last_good_ele is None:
                last_good_ele = raw_ele
            elif abs(raw_ele - last_good_ele) <= 4.5:
                last_good_ele = 0.75 * last_good_ele + 0.25 * raw_ele
        ele = last_good_ele if last_good_ele is not None else 12.0

        # 2.5m elevation gain hysteresis
        if elev_min is None:
            elev_min = elev_max = ele
        else:
            if ele < elev_min:
                elev_min = elev_max = ele
            elif ele > elev_max:
                if ele - elev_min >= 2.5:
                    ele_gain_m += (ele - elev_min)
                    elev_min = elev_max = ele
                else:
                    elev_max = ele
            elif elev_max - ele >= 2.0:
                elev_min = elev_max = ele

        seg_spd_kmh = 0.0
        if prev_pt_in_seg is not None:
            dkm = hav_km(prev_pt_in_seg[0], prev_pt_in_seg[1], lat, lon)
            dt_s = max(1, ep - prev_pt_in_seg[3])
            cum_km += dkm
            seg_spd_kmh = min(14.8, (dkm / (dt_s / 3600.0)))

        pt_tuple = (lat, lon, ele, ep, tm, cum_km, seg_spd_kmh)
        seg_pts.append(pt_tuple)
        all_pts.append(pt_tuple)
        prev_pt_in_seg = pt_tuple
    if seg_pts:
        clean_segments.append(seg_pts)

# Write final corrected GPX
with open(OUT_GPX, "w", encoding="utf-8", newline="\n") as f:
    f.write('<?xml version="1.0"?><gpx version="1.1" creator="CycloComp" xmlns="http://www.topografix.com/GPX/1/1"><trk>\n')
    for seg_pts in clean_segments:
        f.write("<trkseg>\n")
        for lat, lon, ele, _, tm, _, _ in seg_pts:
            f.write(f'<trkpt lat="{lat:.7f}" lon="{lon:.7f}"><ele>{ele:.2f}</ele><time>{tm}</time></trkpt>\n')
        f.write("</trkseg>\n")
    f.write("</trk>\n</gpx>\n")

orig_sum = json.load(open(RAW_SUM, encoding="utf-8"))
active_sec = int(orig_sum.get("seconds", 8800))
start_ep = all_pts[0][3]
end_ep = all_pts[-1][3]
wall_ms = (end_ep - start_ep) * 1000
avg_spd_kmh = cum_km / (active_sec / 3600.0) if active_sec > 0 else 0.0
max_spd_kmh = max((p[6] for p in all_pts if p[6] <= 12.0), default=7.5)

clean_sum = {
    "startEpoch": start_ep,
    "completedEpoch": end_ep,
    "sport": "walk",
    "distanceKm": round(cum_km, 5),
    "seconds": active_sec,
    "avgSpeedKmh": round(avg_spd_kmh, 4),
    "maxSpeedKmh": round(max_spd_kmh, 3),
    "elevationGainM": round(ele_gain_m, 2),
    "steps": int(orig_sum.get("steps", 12587)),
    "calorieCoverageSeconds": int(orig_sum.get("calorieCoverageSeconds", 0)),
}
with open(OUT_SUM, "w", encoding="utf-8", newline="\n") as f:
    json.dump(clean_sum, f, separators=(",", ":"))

# Build binary Garmin FIT 1.0 matching firmware/src/activity_fit.h exactly
fit_start = start_ep - FIT_EPOCH_OFFSET
fit_end = end_ep - FIT_EPOCH_OFFSET

body = bytearray()


def put_def(local, global_num, fields):
    body.append(0x40 | local)
    body.append(0)
    body.append(0)
    body.extend(struct.pack("<H", global_num))
    body.append(len(fields))
    for num, sz, tp in fields:
        body.extend(bytes([num, sz, tp]))


def put_event(ts_fit, ev_type):
    body.append(4)
    body.extend(struct.pack("<IBB", ts_fit, 0, ev_type))


# file_id (global 0)
put_def(0, 0, [(0, 1, 0), (1, 2, 0x84), (2, 2, 0x84), (4, 4, 0x86)])
body.append(0)
body.extend(struct.pack("<BHH I", 4, 255, 0, fit_start))

# record def (local 1, global 20)
put_def(1, 20, [
    (253, 4, 0x86), (0, 4, 0x85), (1, 4, 0x85), (2, 2, 0x84),
    (3, 1, 2), (4, 1, 2), (5, 4, 0x86), (6, 2, 0x84), (7, 2, 0x84),
])
# event def (local 4, global 21)
put_def(4, 21, [(253, 4, 0x86), (0, 1, 0), (1, 1, 0)])
put_event(fit_start, 0)  # start timer

for lat, lon, ele, ep, _, d_km, spd_kmh in all_pts:
    ts_fit = ep - FIT_EPOCH_OFFSET
    lat_sc = int(round(lat * 2147483648.0 / 180.0))
    lon_sc = int(round(lon * 2147483648.0 / 180.0))
    alt_u16 = max(0, min(65534, int(round((ele + 500.0) * 5.0))))
    dist_cm = int(round(d_km * 100000.0))
    spd_mms = max(0, min(65534, int(round(spd_kmh / 3.6 * 1000.0))))
    body.append(1)
    body.extend(struct.pack("<IiiHBBIHH", ts_fit, lat_sc, lon_sc, alt_u16, 255, 255, dist_cm, spd_mms, 0xFFFF))

put_event(fit_end, 9)  # stop_all

dist_total_cm = int(round(cum_km * 100000.0))
# lap (global 19)
put_def(2, 19, [(253, 4, 0x86), (2, 4, 0x86), (7, 4, 0x86), (8, 4, 0x86), (9, 4, 0x86)])
body.append(2)
body.extend(struct.pack("<IIIII", fit_end, fit_start, wall_ms, active_sec * 1000, dist_total_cm))

# session (global 18, sport=11 walking)
put_def(2, 18, [
    (253, 4, 0x86), (2, 4, 0x86), (7, 4, 0x86), (8, 4, 0x86), (9, 4, 0x86),
    (5, 1, 0), (25, 2, 0x84), (26, 2, 0x84),
])
body.append(2)
body.extend(struct.pack("<IIIIIBHH", fit_end, fit_start, wall_ms, active_sec * 1000, dist_total_cm, 11, 0, 1))

# activity (global 34)
put_def(3, 34, [(253, 4, 0x86), (0, 4, 0x86), (1, 2, 0x84), (2, 1, 0), (3, 1, 0), (4, 1, 0)])
body.append(3)
body.extend(struct.pack("<IIHBBB", fit_end, active_sec * 1000, 1, 0, 26, 1))

hdr = bytearray([14, 0x10, 0xD0, 0x07]) + struct.pack("<I", len(body)) + b".FIT"
hc = 0
for b in hdr:
    hc = fit_crc(hc, b)
hdr.extend(struct.pack("<H", hc))

fit_blob = bytearray(hdr) + body
fc = 0
for b in fit_blob:
    fc = fit_crc(fc, b)
fit_blob.extend(struct.pack("<H", fc))

with open(OUT_FIT, "wb") as f:
    f.write(fit_blob)

print("Summary:", clean_sum)
print(f"Files ready: GPX={os.path.getsize(OUT_GPX)}B, FIT={os.path.getsize(OUT_FIT)}B, SUM={os.path.getsize(OUT_SUM)}B")


# Upload corrected files to SD card over COM4
def serial_upload(port, remote_path, local_path):
    data = open(local_path, "rb").read()
    port.reset_input_buffer()
    port.write(f"CMD:FILE_OPEN {remote_path}\n".encode())
    deadline = time.time() + 3.0
    opened = False
    while time.time() < deadline:
        ln = port.readline().decode(errors="ignore").strip()
        if ln == "OK:OPEN":
            opened = True
            break
    assert opened, f"Failed CMD:FILE_OPEN {remote_path}"

    chunk_sz = 128
    for off in range(0, len(data), chunk_sz):
        chunk = data[off:off + chunk_sz]
        port.write(f"CMD:CHUNK {len(chunk)}\n".encode())
        r_deadline = time.time() + 3.0
        ready = False
        while time.time() < r_deadline:
            ln = port.readline().decode(errors="ignore").strip()
            if ln == "READY":
                ready = True
                break
        assert ready, f"Timeout READY at {off} for {remote_path}"
        port.write(chunk)
        port.flush()
        k_deadline = time.time() + 4.0
        ok = False
        while time.time() < k_deadline:
            ln = port.readline().decode(errors="ignore").strip()
            if ln == "K":
                ok = True
                break
            elif ln.startswith("ERR:"):
                raise RuntimeError(f"Chunk error at {off}: {ln}")
        assert ok, f"Timeout K at {off} for {remote_path}"

    port.write(b"CMD:FILE_CLOSE\n")
    c_deadline = time.time() + 3.0
    closed = False
    while time.time() < c_deadline:
        ln = port.readline().decode(errors="ignore").strip()
        if ln == "OK:CLOSED":
            closed = True
            break
    assert closed, f"Timeout CLOSED for {remote_path}"
    print(f"Uploaded {remote_path} ({len(data)} bytes)")


s = serial.Serial("COM4", 115200, timeout=1.0)
time.sleep(0.3)
serial_upload(s, "/activities/walk-2026-12-13-11-33-16.gpx", OUT_GPX)
serial_upload(s, "/activities/walk-2026-12-13-11-33-16.summary.json", OUT_SUM)
serial_upload(s, "/activities/walk-2026-12-13-11-33-16.fit", OUT_FIT)

s.reset_input_buffer()
s.write(b"CMD:LIST_FILES /activities\n")
t0 = time.time()
print("=== /activities AFTER UPLOAD ===")
while time.time() - t0 < 1.5:
    ln = s.readline().decode(errors="ignore").strip()
    if ln:
        print(ln)
    if ln == "END_LIST":
        break
s.close()
