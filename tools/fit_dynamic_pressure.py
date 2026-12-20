#!/usr/bin/env python3
"""
Fit optional wind / dynamic-pressure compensation constant `altDynK`
from a SpeedTracer activity CSV containing barometric and GPS diagnostics.

Firmware model:
  corrected_pressure_pa = measured_pressure_pa + altDynK * v_ms**2

During steady-elevation segments, expected static pressure is approximated from
GPS altitude using a fixed reference sea-level pressure:
  p_expected(h) = ref_sea_pa * (1.0 - h / 44330.0) ** (1.0 / 0.1903)

So the pressure residual is:
  r_i = p_expected(gps_alt_m[i]) - pressure_pa[i] = seg_offset + altDynK * v_ms[i]**2

Pooling within-segment demeaned residuals across all qualified steady segments
estimates `altDynK` while cancelling per-segment GPS elevation bias and slow
weather pressure drift.
"""

from __future__ import annotations

import argparse
import csv
import math
import statistics
import sys
from typing import Dict, List, Optional, Tuple


BARO_COEFF = 44330.0
BARO_EXP_INV = 1.0 / 0.1903


def pressure_from_altitude(alt_m: float, sea_level_pa: float = 101325.0) -> float:
    term = 1.0 - (alt_m / BARO_COEFF)
    if term <= 0.0:
        return float("nan")
    return sea_level_pa * (term ** BARO_EXP_INV)


def _try_float(val: Optional[str]) -> Optional[float]:
    if val is None:
        return None
    s = val.strip()
    if not s:
        return None
    try:
        x = float(s)
        return x if math.isfinite(x) else None
    except ValueError:
        return None


def load_rows(
    csv_path: str,
    max_vacc_m: float,
) -> List[Dict[str, float]]:
    rows: List[Dict[str, float]] = []
    with open(csv_path, "r", encoding="utf-8", errors="replace", newline="") as f:
        reader = csv.DictReader(f)
        if not reader.fieldnames:
            raise ValueError("Empty CSV file or missing header")
        required = {"seconds", "speed_kmh", "pressure_pa", "gps_alt_m"}
        missing = required - set(reader.fieldnames)
        if missing:
            raise ValueError(
                f"CSV missing required columns {sorted(missing)}; "
                f"found {reader.fieldnames}"
            )

        for r in reader:
            t = _try_float(r.get("seconds"))
            spd_kmh = _try_float(r.get("speed_kmh"))
            p_pa = _try_float(r.get("pressure_pa"))
            gps_alt = _try_float(r.get("gps_alt_m"))
            if None in (t, spd_kmh, p_pa, gps_alt):
                continue
            if not (30000.0 <= p_pa <= 125000.0):
                continue
            if not (-200.0 <= gps_alt <= 9000.0):
                continue

            vacc = _try_float(r.get("gps_vacc_m"))
            if vacc is not None and vacc > max_vacc_m:
                continue

            base_pa = _try_float(r.get("baseline_pa"))
            rows.append(
                {
                    "t": t,
                    "v_ms": max(0.0, spd_kmh / 3.6),
                    "p_pa": p_pa,
                    "gps_alt": gps_alt,
                    "base_pa": base_pa if (base_pa is not None and 87000.0 <= base_pa <= 112000.0) else float("nan"),
                }
            )
    return rows


def extract_steady_segments(
    rows: List[Dict[str, float]],
    max_dt_s: float,
    max_vert_rate_mps: float,
    max_elev_span_m: float,
    min_seg_samples: int,
    min_seg_dur_s: float,
) -> List[List[Dict[str, float]]]:
    if not rows:
        return []

    segments: List[List[Dict[str, float]]] = []
    cur: List[Dict[str, float]] = [rows[0]]
    seg_min_alt = rows[0]["gps_alt"]
    seg_max_alt = rows[0]["gps_alt"]

    for row in rows[1:]:
        prev = cur[-1]
        dt = row["t"] - prev["t"]
        d_alt = abs(row["gps_alt"] - prev["gps_alt"])
        new_min = min(seg_min_alt, row["gps_alt"])
        new_max = max(seg_max_alt, row["gps_alt"])

        steady_dt = 0.0 < dt <= max_dt_s
        steady_rate = steady_dt and ((d_alt / dt) <= max_vert_rate_mps)
        steady_span = (new_max - new_min) <= max_elev_span_m

        if steady_dt and steady_rate and steady_span:
            cur.append(row)
            seg_min_alt = new_min
            seg_max_alt = new_max
        else:
            if len(cur) >= min_seg_samples and (cur[-1]["t"] - cur[0]["t"]) >= min_seg_dur_s:
                segments.append(cur)
            cur = [row]
            seg_min_alt = row["gps_alt"]
            seg_max_alt = row["gps_alt"]

    if len(cur) >= min_seg_samples and (cur[-1]["t"] - cur[0]["t"]) >= min_seg_dur_s:
        segments.append(cur)
    return segments


def fit_alt_dyn_k(segments: List[List[Dict[str, float]]]) -> Tuple[float, float, float, int, float, float]:
    """
    Returns (k, std_err, r2_within, n_samples, min_v_kmh, max_v_kmh).
    """
    base_vals = [
        r["base_pa"]
        for seg in segments
        for r in seg
        if math.isfinite(r["base_pa"])
    ]
    ref_sea_pa = statistics.median(base_vals) if base_vals else 101325.0

    xs_tilde: List[float] = []
    ys_tilde: List[float] = []
    v_all: List[float] = []

    for seg in segments:
        seg_x = [r["v_ms"] ** 2 for r in seg]
        seg_y = [pressure_from_altitude(r["gps_alt"], ref_sea_pa) - r["p_pa"] for r in seg]
        if any(not math.isfinite(y) for y in seg_y):
            continue
        mx = statistics.fmean(seg_x)
        my = statistics.fmean(seg_y)
        for x, y, r in zip(seg_x, seg_y, seg):
            xs_tilde.append(x - mx)
            ys_tilde.append(y - my)
            v_all.append(r["v_ms"] * 3.6)

    n = len(xs_tilde)
    if n < 10:
        raise ValueError(f"Insufficient samples in steady segments ({n} < 10)")

    sxx = sum(x * x for x in xs_tilde)
    sxy = sum(x * y for x, y in zip(xs_tilde, ys_tilde))
    syy = sum(y * y for y in ys_tilde)
    if sxx <= 1e-6:
        raise ValueError("Insufficient speed variation across steady segments to fit v^2")

    k = sxy / sxx
    sse = sum((y - k * x) ** 2 for x, y in zip(xs_tilde, ys_tilde))
    dof = max(1, n - len(segments) - 1)
    sigma2 = sse / dof
    std_err = math.sqrt(sigma2 / sxx)
    r2 = 1.0 - (sse / syy) if syy > 1e-9 else 0.0
    return k, std_err, r2, n, min(v_all), max(v_all)


def main(argv: Optional[List[str]] = None) -> int:
    parser = argparse.ArgumentParser(
        description="Fit altDynK wind/dynamic-pressure coefficient from a SpeedTracer ride CSV."
    )
    parser.add_argument("csv_path", help="Path to recorded ride .csv file")
    parser.add_argument("--max-vacc", type=float, default=8.0, help="Max GPS vAcc (m) to accept (default: 8.0)")
    parser.add_argument("--max-dt", type=float, default=5.0, help="Max gap (s) inside a steady segment (default: 5.0)")
    parser.add_argument("--max-vert-rate", type=float, default=0.35, help="Max GPS |dh/dt| (m/s) in steady segment (default: 0.35)")
    parser.add_argument("--max-elev-span", type=float, default=6.0, help="Max GPS elevation span (m) per steady segment (default: 6.0)")
    parser.add_argument("--min-seg-samples", type=int, default=15, help="Min samples per steady segment (default: 15)")
    parser.add_argument("--min-seg-sec", type=float, default=20.0, help="Min duration (s) per steady segment (default: 20.0)")
    args = parser.parse_args(argv)

    rows = load_rows(args.csv_path, args.max_vacc)
    if not rows:
        print("Error: no valid diagnostic rows (pressure_pa, gps_alt_m, speed_kmh) found.", file=sys.stderr)
        return 1

    segments = extract_steady_segments(
        rows,
        max_dt_s=args.max_dt,
        max_vert_rate_mps=args.max_vert_rate,
        max_elev_span_m=args.max_elev_span,
        min_seg_samples=args.min_seg_samples,
        min_seg_dur_s=args.min_seg_sec,
    )
    if not segments:
        print(
            f"Error: no steady segments found among {len(rows)} valid rows "
            f"(try increasing --max-elev-span or --max-vert-rate).",
            file=sys.stderr,
        )
        return 1

    k, se, r2, n, v_min, v_max = fit_alt_dyn_k(segments)
    print(f"File:                {args.csv_path}")
    print(f"Valid rows:          {len(rows)}")
    print(f"Steady segments:     {len(segments)} ({n} samples)")
    print(f"Speed range:         {v_min:.1f} .. {v_max:.1f} km/h")
    print(f"Within-segment R^2:  {r2:.4f}")
    print(f"Suggested altDynK:   {k:.5f} +/- {se:.5f} Pa/(m/s)^2")
    print(f"At 30 km/h (8.33m/s):{k * (8.3333 ** 2):+.2f} Pa ({-k * (8.3333 ** 2) / 12.0:+.2f} m baro shift)")
    print(f"Config JSON:         {{\"altDynK\": {k:.5f}}}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
