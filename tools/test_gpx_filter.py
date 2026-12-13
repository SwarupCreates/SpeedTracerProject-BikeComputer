import math
import xml.etree.ElementTree as ET
from datetime import datetime, timezone

RAW_PATH = "logs/walk-2026-12-13/walk-2026-12-13-11-33-16.gpx"
CLEAN_PATH = "logs/walk-2026-12-13/walk-2026-12-13-11-33-16_cleaned.gpx"

root = ET.parse(RAW_PATH).getroot()
ns = {"gpx": "http://www.topografix.com/GPX/1/1"}
pts_xml = root.findall(".//gpx:trkpt", ns)


def hav_m(a_lat, a_lon, b_lat, b_lon):
    R = 6371000.0
    p1, p2 = math.radians(a_lat), math.radians(b_lat)
    dp, dl = math.radians(b_lat - a_lat), math.radians(b_lon - a_lon)
    h = math.sin(dp / 2) ** 2 + math.cos(p1) * math.cos(p2) * math.sin(dl / 2) ** 2
    return 2 * R * math.asin(math.sqrt(h))


raw = []
for p in pts_xml:
    lat = float(p.attrib["lat"])
    lon = float(p.attrib["lon"])
    ele = float(p.find("gpx:ele", ns).text)
    tstr = p.find("gpx:time", ns).text
    t = int(datetime.strptime(tstr, "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc).timestamp())
    raw.append((lat, lon, ele, t, tstr))

# Simulate firmware filter for SPORT_WALK:
# Max walk speed 15 km/h (4.17 m/s), short burst max 18m in <=4.5s,
# plus 1-point lookahead triangle detour check + segment break on >=30s / >=40m gap
MAX_KMH = 15.0
MAX_BURST_M = 18.0

committed = []  # list of (lat, lon, ele, t, tstr, new_seg)
cand = None


def is_jump_bad(a, b):
    dt = max(1, b[3] - a[3])
    dm = hav_m(a[0], a[1], b[0], b[1])
    kmh = (dm / dt) * 3.6
    if dt <= 4.5 and dm > MAX_BURST_M:
        return True
    if dt < 30 and kmh > MAX_KMH:
        return True
    # Long blackout (>30s): check plausible human distance unless obvious multipath outlier >15 km/h
    if dt >= 30 and kmh > MAX_KMH:
        return True
    return False


for idx_raw, pt in enumerate(raw):
    # Skip exact timestamp bug at idx 0..1 (handled separately by clock fix)
    if idx_raw < 2:
        continue

    if not committed:
        committed.append((*pt, True))
        continue

    last = committed[-1]
    if cand is None:
        # Must not teleport far away from last unless gap >=30s
        if is_jump_bad(last, pt):
            continue
        cand = pt
        continue

    # Triangle spike check on (last -> cand -> pt)
    d_lc = hav_m(last[0], last[1], cand[0], cand[1])
    d_cp = hav_m(cand[0], cand[1], pt[0], pt[1])
    d_lp = hav_m(last[0], last[1], pt[0], pt[1])

    dt_lc = max(1, cand[3] - last[3])
    dt_cp = max(1, pt[3] - cand[3])
    v_lc = (d_lc / dt_lc) * 3.6
    v_cp = (d_cp / dt_cp) * 3.6

    # Reject cand if it spikes fast out or forms an out-and-back triangle detour
    detour_spike = (d_lc > 12.0 and d_cp > 12.0 and d_lp < 0.48 * (d_lc + d_cp))
    burst_spike = (dt_lc <= 4.5 and d_lc > MAX_BURST_M) or (v_lc > MAX_KMH)
    bounce_spike = (v_cp > MAX_KMH and (v_lc > 8.0 or d_lc > 40.0))

    if detour_spike or burst_spike or bounce_spike:
        # Discard cand; evaluate pt against last on next iteration unless pt itself is impossible
        if not is_jump_bad(last, pt):
            cand = pt
        else:
            cand = None
        continue

    # Check segment break for genuine indoor blackout (>=30s and >=40m)
    new_seg = (dt_lc >= 30 and d_lc >= 40.0)
    committed.append((*cand, new_seg))
    cand = pt if not is_jump_bad(cand, pt) else None

if cand is not None and not is_jump_bad(committed[-1], cand):
    committed.append((*cand, (cand[3] - committed[-1][3] >= 30 and hav_m(committed[-1][0], committed[-1][1], cand[0], cand[1]) >= 40.0)))

# Post-pass: drop tiny <3-point orphan island segments isolated after/before blackout gaps
segments = []
cur_seg = []
for p in committed:
    if p[5] and cur_seg:
        segments.append(cur_seg)
        cur_seg = [p]
    else:
        cur_seg.append(p)
if cur_seg:
    segments.append(cur_seg)
committed = [p for seg in segments if len(seg) >= 3 for p in seg]
# Ensure first point after a dropped island marks new_seg properly if gap >=30s / >=40m
final_committed = []
for i, p in enumerate(committed):
    if i == 0:
        final_committed.append((*p[:5], True))
    else:
        prev = final_committed[-1]
        ns_flag = p[5] or ((p[3] - prev[3] >= 30) and hav_m(prev[0], prev[1], p[0], p[1]) >= 40.0)
        final_committed.append((*p[:5], ns_flag))
committed = final_committed

# Stats
max_spd = 0.0
tot_km = 0.0
seg_breaks = 0
outliers_left = []
for i in range(1, len(committed)):
    if committed[i][5]:
        seg_breaks += 1
        continue
    dm = hav_m(committed[i - 1][0], committed[i - 1][1], committed[i][0], committed[i][1])
    dt = max(1, committed[i][3] - committed[i - 1][3])
    kmh = (dm / dt) * 3.6
    tot_km += dm / 1000.0
    if kmh > max_spd:
        max_spd = kmh
    if kmh > 15.0 or dm > 30.0:
        outliers_left.append((i, committed[i - 1][4], committed[i][4], dt, dm, kmh))

print(f"Raw pts={len(raw)}, Clean pts={len(committed)}, Segment breaks={seg_breaks}")
print(f"Clean GPS dist={tot_km:.2f} km, Max seg speed={max_spd:.2f} km/h, Remaining outliers={len(outliers_left)}")
for o in outliers_left[:10]:
    print("  outlier:", o)

with open(CLEAN_PATH, "w", encoding="utf-8") as f:
    f.write('<?xml version="1.0"?><gpx version="1.1" creator="CycloComp-Filtered" xmlns="http://www.topografix.com/GPX/1/1"><trk><trkseg>\n')
    for idx, (la, lo, el, _, tm, new_seg) in enumerate(committed):
        if idx > 0 and new_seg:
            f.write("</trkseg>\n<trkseg>\n")
        clamped_ele = max(-10.0, min(50.0, el))
        f.write(f'<trkpt lat="{la:.7f}" lon="{lo:.7f}"><ele>{clamped_ele:.2f}</ele><time>{tm}</time></trkpt>\n')
    f.write("</trkseg></trk>\n</gpx>\n")
print("Wrote", CLEAN_PATH)
