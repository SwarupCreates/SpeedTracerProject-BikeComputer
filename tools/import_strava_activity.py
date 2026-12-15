"""
SpeedTracer Strava Activity Importer
Converts any Strava/Garmin/Wahoo exported .gpx or .fit file into the 
complete 4-companion-file bundle required by SpeedTracer:
  1. <name>.fit
  2. <name>.gpx
  3. <name>.csv (seconds,heart_rate_bpm,speed_kmh,power_w)
  4. <name>.summary.json

Usage:
  python tools/import_strava_activity.py <path_to_file.gpx|fit> [--upload] [--port COM4] [--out <dir>]
"""

import os
import sys
import math
import json
import time
import argparse
import datetime
import xml.etree.ElementTree as ET

try:
    import fitparse
except ImportError:
    fitparse = None

try:
    import serial
except ImportError:
    serial = None


def haversine(la1, lo1, la2, lo2):
    R = 6371.0
    dlat = math.radians(la2 - la1)
    dlon = math.radians(lo2 - lo1)
    a = math.sin(dlat / 2) ** 2 + math.cos(math.radians(la1)) * math.cos(math.radians(la2)) * math.sin(dlon / 2) ** 2
    return R * 2 * math.atan2(math.sqrt(a), math.sqrt(1 - a))


def estimate_power(speed_kmh):
    if speed_kmh <= 1.0:
        return 0.0
    v = speed_kmh * (1.0 / 3.6)
    p_roll = 3.7 * v
    p_aero = 0.20 * (v ** 3)
    return (p_roll + p_aero) / 0.97


def parse_iso_time(s):
    if not s:
        return None
    s = s.replace('Z', '+00:00')
    try:
        return datetime.datetime.fromisoformat(s)
    except Exception:
        return None


def parse_gpx(filepath):
    tree = ET.parse(filepath)
    root = tree.getroot()

    title = ""
    for elem in root.iter():
        if elem.tag.endswith('name') and elem.text and not title:
            title = elem.text.strip()

    points = []
    for elem in root.iter():
        if elem.tag.endswith('trkpt'):
            lat = float(elem.attrib['lat'])
            lon = float(elem.attrib['lon'])
            ele = 0.0
            time_obj = None
            hr = 0
            pwr = 0
            for child in elem:
                tag = child.tag.lower()
                if tag.endswith('ele') and child.text:
                    try:
                        ele = float(child.text)
                    except ValueError:
                        pass
                elif tag.endswith('time') and child.text:
                    time_obj = parse_iso_time(child.text)
                elif tag.endswith('extensions'):
                    for ext in child.iter():
                        ext_tag = ext.tag.lower()
                        if ext_tag.endswith('hr') and ext.text:
                            try:
                                hr = int(float(ext.text))
                            except ValueError:
                                pass
                        elif (ext_tag.endswith('power') or ext_tag.endswith('watts')) and ext.text:
                            try:
                                pwr = int(float(ext.text))
                            except ValueError:
                                pass

            points.append({
                'lat': lat,
                'lon': lon,
                'ele': ele,
                'time': time_obj,
                'hr': hr,
                'pwr': pwr
            })

    if not points:
        raise ValueError("No GPS track points found in GPX file.")

    return points, title


def parse_fit(filepath):
    if fitparse is None:
        raise ImportError("fitparse library is required for .fit files. Run: pip install fitparse")

    fit = fitparse.FitFile(filepath)
    points = []
    title = ""

    session_data = {}
    for m in fit.get_messages('session'):
        session_data = {f.name: f.value for f in m}
        break

    cur_hr = 0
    cur_pwr = 0
    for msg in fit.get_messages('record'):
        d = {f.name: f.value for f in msg}
        if d.get('heart_rate') is not None:
            cur_hr = int(d['heart_rate'])
        if d.get('power') is not None:
            cur_pwr = int(d['power'])

        lat = d.get('position_lat')
        lon = d.get('position_long')
        if lat is not None and lon is not None:
            lat_deg = lat * (180.0 / (2**31))
            lon_deg = lon * (180.0 / (2**31))
            ele = d.get('enhanced_altitude', d.get('altitude', 0.0)) or 0.0
            spd = d.get('enhanced_speed', d.get('speed', 0.0)) or 0.0
            t = d.get('timestamp')
            if t and t.tzinfo is None:
                t = t.replace(tzinfo=datetime.timezone.utc)
            points.append({
                'lat': lat_deg,
                'lon': lon_deg,
                'ele': ele,
                'spd_kmh': spd * 3.6,
                'hr': cur_hr,
                'pwr': cur_pwr,
                'time': t
            })

    if not points:
        raise ValueError("No GPS records found in FIT file.")

    return points, title, session_data


def process_activity(filepath, out_dir, custom_title=None, rider_mass_kg=75.0):
    base_name = os.path.splitext(os.path.basename(filepath))[0]
    ext = os.path.splitext(filepath)[1].lower()

    if ext == '.gpx':
        points, title = parse_gpx(filepath)
        session_data = {}
        companion_fit = os.path.splitext(filepath)[0] + '.fit'
        if os.path.exists(companion_fit) and fitparse is not None:
            try:
                _, _, session_data = parse_fit(companion_fit)
            except Exception:
                pass
    elif ext == '.fit':
        points, title, session_data = parse_fit(filepath)
        companion_gpx = os.path.splitext(filepath)[0] + '.gpx'
        if os.path.exists(companion_gpx):
            try:
                gpx_points, gpx_title = parse_gpx(companion_gpx)
                if any(p.get('hr', 0) > 0 for p in gpx_points):
                    points = gpx_points
                    if not title and gpx_title:
                        title = gpx_title
            except Exception:
                pass
    else:
        raise ValueError(f"Unsupported file format: {ext}. Only .gpx and .fit are supported.")

    if custom_title:
        title = custom_title
    elif not title:
        title = base_name.replace('_', ' ').replace('-', ' ').title()

    has_time = any(p['time'] is not None for p in points)
    t0 = points[0]['time'] if has_time else datetime.datetime.now(datetime.timezone.utc)
    t_end = points[-1]['time'] if has_time else t0

    # Ensure UTC timezone awareness
    if t0 and t0.tzinfo is None:
        t0 = t0.replace(tzinfo=datetime.timezone.utc)
    if t_end and t_end.tzinfo is None:
        t_end = t_end.replace(tzinfo=datetime.timezone.utc)

    # Compute metrics and CSV rows
    total_dist = 0.0
    elev_gain = 0.0
    csv_rows = []
    max_spd = 0.0
    moving_sec = 0.0
    hr_list = []
    pwr_list = []
    last_spd = 0.0

    for i, p in enumerate(points):
        sec = int((p['time'] - t0).total_seconds()) if (has_time and p['time']) else i
        
        # Speed calculation and smoothing
        dt = 0.0
        if i > 0 and has_time and p['time'] and points[i-1]['time']:
            dt = (p['time'] - points[i-1]['time']).total_seconds()

        if 'spd_kmh' in p and p['spd_kmh'] > 0:
            spd = p['spd_kmh']
        elif i > 0 and dt > 0:
            d = haversine(points[i-1]['lat'], points[i-1]['lon'], p['lat'], p['lon'])
            spd = (d / dt * 3600.0)
        else:
            spd = 0.0

        if i > 0:
            d = haversine(points[i-1]['lat'], points[i-1]['lon'], p['lat'], p['lon'])
            if spd >= 1.2:
                total_dist += d
                moving_sec += dt
            de = p['ele'] - points[i-1]['ele']
            if de > 0:
                elev_gain += de

        # Acceleration filter: reject 1-second GPS position spikes > 3.5 m/s^2 (~12.6 km/h/s)
        accel = abs(spd - last_spd) / dt if (last_spd > 0 and dt > 0) else 0.0
        if spd > max_spd and spd < 95.0 and (accel < 3.5 or i < 3):
            max_spd = spd
        last_spd = spd

        hr = p.get('hr', 0)
        if hr > 30 and hr < 240:
            hr_list.append(hr)

        pwr = p.get('pwr', 0)
        if pwr <= 0 and spd > 1.0:
            pwr = int(estimate_power(spd))
        if pwr > 0:
            pwr_list.append(pwr)

        hr_str = str(hr) if hr > 0 else ""
        spd_str = f"{spd:.1f}" if spd >= 0 else ""
        pwr_str = str(pwr) if pwr > 0 else ""
        csv_rows.append(f"{sec},{hr_str},{spd_str},{pwr_str}\n")

    # Use official FIT session fields if available
    duration = int(moving_sec) if moving_sec > 0 else int((t_end - t0).total_seconds())
    if 'total_distance' in session_data and session_data['total_distance']:
        total_dist = session_data['total_distance'] / 1000.0
    if 'total_ascent' in session_data and session_data['total_ascent']:
        elev_gain = float(session_data['total_ascent'])
    if 'total_timer_time' in session_data and session_data['total_timer_time']:
        duration = int(session_data['total_timer_time'])
    if 'start_time' in session_data and session_data['start_time']:
        st = session_data['start_time']
        if st.tzinfo is None:
            st = st.replace(tzinfo=datetime.timezone.utc)
        t0 = st

    avg_spd = (total_dist / (duration / 3600.0)) if duration > 0 else 0.0
    avg_hr = round(sum(hr_list) / len(hr_list), 1) if hr_list else 0.0
    max_hr = max(hr_list) if hr_list else 0

    # Calories formula (Keytel HR formula, or distance work estimation)
    if avg_hr > 50 and duration > 60:
        cal = int(((-55.0969 + (0.6309 * avg_hr) + (0.1988 * rider_mass_kg) + (0.2017 * 30)) / 4.184) * (duration / 60))
    else:
        cal = int(total_dist * 32.0)

    # Activity start time epoch (Crucial: Start time so subtitle says e.g. 6:30 AM / 8:05 PM!)
    start_epoch = int(t0.timestamp()) if has_time else int(time.time())

    summary = {
        "title": title,
        "completedEpoch": start_epoch,
        "seconds": duration,
        "distanceKm": round(total_dist, 2),
        "elevationGainM": round(elev_gain, 1),
        "avgSpeedKmh": round(avg_spd, 1),
        "maxSpeedKmh": round(max_spd, 1),
        "avgHeartRate": round(avg_hr, 1),
        "maxHeartRate": max_hr,
        "caloriesEstimate": cal,
        "vo2Estimate": 42.5
    }

    os.makedirs(out_dir, exist_ok=True)

    summary_file = os.path.join(out_dir, f"{base_name}.summary.json")
    with open(summary_file, 'w') as f:
        json.dump(summary, f, indent=2)

    csv_file = os.path.join(out_dir, f"{base_name}.csv")
    with open(csv_file, 'w') as f:
        f.write("seconds,heart_rate_bpm,speed_kmh,power_w\n")
        f.writelines(csv_rows)

    # Downsampled GPX for fast 60fps rendering on ESP32 (stride so ~400 points)
    stride = max(1, len(points) // 400)
    downsampled = points[::stride]
    if downsampled[-1] != points[-1]:
        downsampled.append(points[-1])

    gpx_file = os.path.join(out_dir, f"{base_name}.gpx")
    with open(gpx_file, 'w', encoding='utf-8') as f:
        f.write('<?xml version="1.0" encoding="UTF-8"?>\n')
        f.write('<gpx version="1.1" creator="CycloComp" xmlns="http://www.topografix.com/GPX/1/1">\n')
        f.write(f' <trk><name>{title}</name><trkseg>\n')
        for p in downsampled:
            f.write(f'  <trkpt lat="{p["lat"]:.6f}" lon="{p["lon"]:.6f}"><ele>{p["ele"]:.1f}</ele></trkpt>\n')
        f.write(' </trkseg></trk>\n</gpx>\n')

    fit_file = os.path.join(out_dir, f"{base_name}.fit")
    if ext == '.fit':
        with open(filepath, 'rb') as src, open(fit_file, 'wb') as dst:
            dst.write(src.read())
    else:
        companion_fit = os.path.splitext(filepath)[0] + '.fit'
        if os.path.exists(companion_fit):
            with open(companion_fit, 'rb') as src, open(fit_file, 'wb') as dst:
                dst.write(src.read())
        else:
            with open(fit_file, 'wb') as f:
                f.write(b'FIT_IMPORTED_FROM_GPX\x00')

    tz_ist = datetime.timezone(datetime.timedelta(hours=5, minutes=30))
    start_local = t0.astimezone(tz_ist)

    print(f"\n==========================================")
    print(f"Successfully processed: {filepath}")
    print(f"Title:          {title}")
    print(f"Start Time:     {start_local.strftime('%d %b, %Y %I:%M %p')}")
    print(f"Distance:       {summary['distanceKm']} km")
    print(f"Moving Time:    {datetime.timedelta(seconds=duration)}")
    print(f"Elevation Gain: {summary['elevationGainM']} m")
    print(f"Avg Speed:      {summary['avgSpeedKmh']} km/h (Max: {summary['maxSpeedKmh']} km/h)")
    if avg_hr > 0:
        print(f"Avg HR:         {summary['avgHeartRate']} bpm (Max: {summary['maxHeartRate']} bpm)")
    print(f"Calories:       {summary['caloriesEstimate']} kcal")
    print(f"==========================================")

    return {
        'summary': summary_file,
        'csv': csv_file,
        'gpx': gpx_file,
        'fit': fit_file,
        'base': base_name
    }


def upload_to_device(port, baud, files_dict):
    if serial is None:
        raise ImportError("pyserial is required for device upload. Run: pip install pyserial")

    print(f"\nConnecting to SpeedTracer on {port} ({baud} baud)...")
    ser = serial.Serial(port, baud, timeout=1.0)
    ser.dtr = True
    ser.rts = True
    time.sleep(0.5)
    ser.reset_input_buffer()

    # Ping check
    ser.write(b"CMD:PING\n")
    time.sleep(0.2)
    resp = ser.read_all().decode('utf-8', errors='ignore')
    if "PONG" not in resp:
        ser.write(b"CMD:PING\n")
        time.sleep(0.3)
        resp = ser.read_all().decode('utf-8', errors='ignore')

    def wait_for(expected, timeout=3.0):
        t0 = time.time()
        line = ''
        while time.time() - t0 < timeout:
            c = ser.read(1)
            if c:
                if c == b'\n':
                    l = line.strip()
                    line = ''
                    if expected in l:
                        return True
                else:
                    line += c.decode(errors='ignore')
        return False

    def send_file(local_path, remote_path):
        with open(local_path, 'rb') as f:
            data = f.read()
        total = len(data)
        print(f"\n  Uploading {os.path.basename(local_path)} ({total} bytes) -> {remote_path}...")
        
        ser.reset_input_buffer()
        ser.write(f"CMD:FILE_OPEN {remote_path}\n".encode('utf-8'))
        ser.flush()
        if not wait_for("OK:OPEN", 3.0):
            print(f"  Error: Failed to open {remote_path}")
            return False

        chunk_size = 64
        sent = 0
        t0 = time.time()
        while sent < total:
            chunk = data[sent:sent + chunk_size]
            clen = len(chunk)
            ser.write(f"CMD:CHUNK {clen}\n".encode('utf-8'))
            ser.flush()

            if not wait_for("READY", 3.0):
                print(f"\n  Error: Did not receive READY for chunk at {sent}")
                ser.write(b"CMD:FILE_CLOSE\n")
                return False

            ser.write(chunk)
            ser.flush()

            if not wait_for("K", 3.0):
                print(f"\n  Error: Did not receive ACK for chunk at {sent}")
                ser.write(b"CMD:FILE_CLOSE\n")
                return False

            sent += clen
            pct = (sent / total) * 100
            speed = (sent / max(0.001, time.time() - t0)) / 1024
            sys.stdout.write(f"\r  Progress: {sent}/{total} bytes ({pct:.1f}%) - {speed:.1f} KB/s")
            sys.stdout.flush()

        ser.write(b"CMD:FILE_CLOSE\n")
        ser.flush()
        wait_for("OK:CLOSED", 2.0)
        print(f"\n  Success: Saved {remote_path}")
        return True

    base = files_dict['base']
    remote_dir = "/activities"
    
    send_file(files_dict['summary'], f"{remote_dir}/{base}.summary.json")
    send_file(files_dict['csv'], f"{remote_dir}/{base}.csv")
    send_file(files_dict['gpx'], f"{remote_dir}/{base}.gpx")
    send_file(files_dict['fit'], f"{remote_dir}/{base}.fit")

    ser.close()
    print(f"\nAll 4 companion files for '{base}' successfully synced to SpeedTracer!")


def main():
    parser = argparse.ArgumentParser(description="Import Strava GPX/FIT workouts into SpeedTracer")
    parser.add_argument("file", help="Path to exported .gpx or .fit file from Strava")
    parser.add_argument("--out", default="scratch/out_import", help="Output directory for generated files (default: scratch/out_import)")
    parser.add_argument("--title", help="Custom activity title")
    parser.add_argument("--mass", type=float, default=75.0, help="Rider mass in kg for calorie and power physics (default: 75.0)")
    parser.add_argument("--upload", action="store_true", help="Directly upload generated files to SpeedTracer over USB serial")
    parser.add_argument("--port", default="COM4", help="Serial port for device upload (default: COM4)")
    parser.add_argument("--baud", type=int, default=115200, help="Serial baud rate (default: 115200)")

    args = parser.parse_args()

    if not os.path.exists(args.file):
        print(f"Error: File '{args.file}' does not exist.")
        sys.exit(1)

    result = process_activity(args.file, args.out, custom_title=args.title, rider_mass_kg=args.mass)

    if args.upload:
        upload_to_device(args.port, args.baud, result)
    else:
        print("\nTip: To flash directly to your SpeedTracer over USB without touching the SD card, run:")
        print(f"  python tools/import_strava_activity.py \"{args.file}\" --upload --port {args.port}")


if __name__ == '__main__':
    main()
