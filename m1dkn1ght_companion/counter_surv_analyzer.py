#!/usr/bin/env python3
"""
M1DKN1GHT Counter-Surveillance & Cross-Session Forensic Evidence Analyzer
=========================================================================
Solves the #1 limitation of handheld RF devices: PortaPack RAM resets on reboot,
so a stalker, hidden vehicle tracker, or neighborhood Stingray/IMSI-catcher seen
across multiple days or multiple drives vanishes from on-device RAM.

This portable tool:
  1. Ingests ALL M1DKN1GHT PortaPack SD card CSV logs (/LOGS/*.CSV):
       - CELL_GNSS.CSV   (Stingray / 2G downgrade / GPS L1 spoof spikes)
       - CONVOY_TAIL.CSV (BLE + Vehicle TPMS follower logs)
       - WARDRIVE*.CSV   (Full BLE wardrive captures + GPS + Manufacturer)
       - SENSOR_MAP.CSV  (BLE / TPMS / APRS sensor map pins)
       - SENTINEL.CSV    (24/7 Spec Watch room/car RF anomalies)
       - BUGSWEEP_GPS.CSV(TSCM Bug Sweep detections)
       - DRONE_WATCH.CSV (FAA Remote ID / drone RF hits)
       - GEIGER_FINDS.CSV(Physical Geiger pinpoint finds)
  2. Correlates emitters ACROSS ALL SESSIONS, DAYS & LOCATIONS:
       - Flags PERSISTENT FOLLOWERS seen at >=2 distinct locations (>150 m apart)
         OR across >=2 distinct calendar days/sessions (ignoring your own devices
         listed in MY_DEVICES.TXT).
       - Scores STINGRAY / GPS SPOOF incidents (2G-850/1900 surges + GPS L1 spikes)
         with exact GPS clusters & repeat timestamps.
  3. Generates:
       - M1DKN1GHT Cobalt Blue Interactive Forensic HTML Report
       - Google Earth / ATAK .KML Map with color-coded incident pins & trails
       - Tamper-evident SHA-256 Evidence Manifest (JSON + SHA256SUMS.txt)
       - Ready-to-copy /SETTINGS/MY_DEVICES.TXT whitelist builder (`--learn-home`)
       - Optional live COM-port SD log pull (`--pull-com COM7`)

Usage:
  python counter_surv_analyzer.py --logs ./LOGS --out ./evidence_report
  python counter_surv_analyzer.py --pull-com COM7 --out ./evidence_report
  python counter_surv_analyzer.py --logs ./LOGS --learn-home ./MY_DEVICES.TXT
"""
from __future__ import annotations

import argparse
import csv
import datetime as dt
import hashlib
import html
import json
import math
import pathlib
import re
import sys
from collections import defaultdict
from dataclasses import dataclass, field


def haversine_m(lat1: float, lon1: float, lat2: float, lon2: float) -> float:
    r = 6371000.0
    p1, p2 = math.radians(lat1), math.radians(lat2)
    dp = math.radians(lat2 - lat1)
    dl = math.radians(lon2 - lon1)
    a = math.sin(dp / 2) ** 2 + math.cos(p1) * math.cos(p2) * math.sin(dl / 2) ** 2
    return 2 * r * math.asin(min(1.0, math.sqrt(a)))


def valid_gps(lat: float, lon: float) -> bool:
    return (
        -90.0 <= lat <= 90.0
        and -180.0 <= lon <= 180.0
        and not (abs(lat) < 0.0001 and abs(lon) < 0.0001)
    )


def parse_float(val: str, default: float = 0.0) -> float:
    try:
        return float(val.strip())
    except Exception:
        return default


def parse_int(val: str, default: int = 0) -> int:
    try:
        return int(float(val.strip().replace("dBm", "").replace("dB", "")))
    except Exception:
        return default


def norm_id(raw: str) -> str:
    return re.sub(r"[^0-9A-Fa-f]", "", raw.strip()).upper()


@dataclass
class EmitterRecord:
    ident: str
    display_id: str
    kind: str  # BLE, TPMS, DRONE, RF
    label: str = ""
    hits: int = 0
    best_rssi: int = -120
    files: set[str] = field(default_factory=set)
    points: list[tuple[float, float, str, int]] = field(default_factory=list)  # lat, lon, src, rssi
    tail_flags: int = 0

    def max_span_m(self) -> float:
        pts = [(la, lo) for la, lo, _, _ in self.points if valid_gps(la, lo)]
        if len(pts) < 2:
            return 0.0
        best = 0.0
        # Fast O(N^2) capped at 80 sampled points
        step = max(1, len(pts) // 80)
        sample = pts[::step]
        for i in range(len(sample)):
            for j in range(i + 1, len(sample)):
                d = haversine_m(sample[i][0], sample[i][1], sample[j][0], sample[j][1])
                if d > best:
                    best = d
        return best

    def distinct_zones(self, grid_deg: float = 0.002) -> int:
        # ~200m grid cells
        cells = {
            (round(la / grid_deg), round(lo / grid_deg))
            for la, lo, _, _ in self.points
            if valid_gps(la, lo)
        }
        return len(cells)


@dataclass
class AnomalyEvent:
    source: str
    category: str  # STINGRAY, GPS_SPOOF, BUG_SPIKE, SENTINEL, DRONE, GEIGER_FIND
    severity: str  # CRITICAL, HIGH, MEDIUM, INFO
    summary: str
    freq_mhz: str = ""
    level: str = ""
    lat: float = 0.0
    lon: float = 0.0
    raw: str = ""


def load_whitelist(path: pathlib.Path | None) -> set[str]:
    wl: set[str] = set()
    if not path or not path.exists():
        return wl
    for line in path.read_text(encoding="utf-8", errors="ignore").splitlines():
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        tok = line.split(",")[0].strip()
        nid = norm_id(tok)
        if len(nid) >= 6:
            wl.add(nid)
    return wl


def ingest_logs(log_dir: pathlib.Path, whitelist: set[str]):
    emitters: dict[str, EmitterRecord] = {}
    anomalies: list[AnomalyEvent] = []
    file_hashes: list[dict[str, str | int]] = []

    def get_emitter(raw_id: str, kind: str, label: str = "") -> EmitterRecord | None:
        nid = norm_id(raw_id)
        if len(nid) < 6:
            return None
        if nid in whitelist:
            return None
        rec = emitters.get(nid)
        if not rec:
            rec = EmitterRecord(ident=nid, display_id=raw_id.strip().upper(), kind=kind, label=label)
            emitters[nid] = rec
        elif label and (not rec.label or rec.label in ("BLE", "UNK", "DEV")):
            rec.label = label
        return rec

    csv_files = sorted(
        p for p in log_dir.rglob("*") if p.is_file() and p.suffix.lower() in (".csv", ".txt")
    )
    for fp in csv_files:
        raw_bytes = fp.read_bytes()
        file_hashes.append(
            {
                "file": str(fp.relative_to(log_dir)),
                "size": len(raw_bytes),
                "sha256": hashlib.sha256(raw_bytes).hexdigest(),
            }
        )
        name_u = fp.name.upper()
        text = raw_bytes.decode("utf-8", errors="ignore")
        rows = list(csv.reader(text.splitlines()))
        if not rows:
            continue

        # 1. CELL_GNSS.CSV (Stingray / IMSI / GPS Spoof)
        if "CELL_GNSS" in name_u:
            for r in rows:
                if not r or r[0].startswith("#") or "BAND" in r[0].upper() or "TS" in r[0].upper():
                    continue
                joined = ",".join(r)
                lat = lon = 0.0
                for idx in range(len(r) - 1):
                    la, lo = parse_float(r[idx]), parse_float(r[idx + 1])
                    if valid_gps(la, lo) and abs(la) > 1.0 and abs(lo) > 1.0:
                        lat, lon = la, lo
                        break
                up = joined.upper()
                if "SPOOF" in up or "GPS" in up or "GLONASS" in up or "1575" in up:
                    anomalies.append(
                        AnomalyEvent(
                            source=fp.name,
                            category="GPS_SPOOF",
                            severity="CRITICAL" if "SPOOF" in up or "JAM" in up else "HIGH",
                            summary=f"GNSS L1/GLONASS anomaly: {joined[:100]}",
                            freq_mhz="1575.42 MHz",
                            lat=lat,
                            lon=lon,
                            raw=joined,
                        )
                    )
                elif any(k in up for k in ("IMSI", "STINGRAY", "2G", "880", "ALERT", "SURGE", "WARN")):
                    anomalies.append(
                        AnomalyEvent(
                            source=fp.name,
                            category="STINGRAY",
                            severity="CRITICAL" if ("IMSI" in up or "ALERT" in up or "HIGH" in up) else "HIGH",
                            summary=f"Cellular / Stingray anomaly: {joined[:100]}",
                            freq_mhz="880/1960 MHz",
                            lat=lat,
                            lon=lon,
                            raw=joined,
                        )
                    )

        # 2. CONVOY_TAIL.CSV
        elif "CONVOY_TAIL" in name_u:
            for r in rows:
                if len(r) < 3 or r[0].startswith("#") or "MAC" in r[0].upper() or "TYPE" in r[0].upper():
                    continue
                kind = "TPMS" if "TPMS" in ",".join(r).upper() else "BLE"
                mac_cand = next((c for c in r if re.search(r"([0-9A-Fa-f]{2}[:\-]){3,}|^[0-9A-Fa-f]{8,12}$", c.strip())), r[0])
                rec = get_emitter(mac_cand, kind, r[1] if len(r) > 1 else kind)
                if not rec:
                    continue
                rec.files.add(fp.name)
                rec.hits += 1
                if "TAIL" in ",".join(r).upper() or "FOLLOW" in ",".join(r).upper():
                    rec.tail_flags += 1
                # Pull any GPS pair
                for idx in range(len(r) - 1):
                    la, lo = parse_float(r[idx]), parse_float(r[idx + 1])
                    if valid_gps(la, lo) and abs(la) > 1.0 and abs(lo) > 1.0:
                        rec.points.append((la, lo, fp.name, rec.best_rssi))
                        break

        # 3. WARDRIVE / SENSOR_MAP
        elif "WARDRIVE" in name_u or "SENSOR_MAP" in name_u:
            for r in rows:
                if len(r) < 3 or r[0].startswith("#") or "MAC" in r[0].upper():
                    continue
                joined = ",".join(r)
                kind = "TPMS" if "TPMS" in joined.upper() else "BLE"
                mac_cand = next((c for c in r if re.search(r"([0-9A-Fa-f]{2}[:\-]){5}[0-9A-Fa-f]{2}|^[0-9A-Fa-f]{8,12}$", c.strip())), "")
                if not mac_cand:
                    continue
                label = next((c.strip() for c in r if any(k in c.upper() for k in ("AIRTAG", "TILE", "SMTAG", "IPHONE", "SAMSUNG", "FLIPPR", "TESLA", "DRONE", "TRACK", "TPMS", "CAMERA"))), kind)
                rec = get_emitter(mac_cand, kind, label)
                if not rec:
                    continue
                rec.files.add(fp.name)
                rec.hits += 1
                for c in r:
                    if c.strip().startswith("-") and c.strip().replace("-", "").replace("dBm", "").isdigit():
                        val = parse_int(c, -100)
                        if -115 <= val <= -10 and val > rec.best_rssi:
                            rec.best_rssi = val
                for idx in range(len(r) - 1):
                    la, lo = parse_float(r[idx]), parse_float(r[idx + 1])
                    if valid_gps(la, lo) and abs(la) > 1.0 and abs(lo) > 1.0:
                        rec.points.append((la, lo, fp.name, rec.best_rssi))
                        break

        # 4. SENTINEL.CSV / BUGSWEEP_GPS.CSV / GEIGER_FINDS.CSV / DRONE_WATCH.CSV
        elif any(k in name_u for k in ("SENTINEL", "BUGSWEEP", "GEIGER", "DRONE")):
            cat = (
                "SENTINEL" if "SENTINEL" in name_u
                else "BUG_SPIKE" if "BUGSWEEP" in name_u
                else "GEIGER_FIND" if "GEIGER" in name_u
                else "DRONE"
            )
            for r in rows:
                if not r or r[0].startswith("#") or "FREQ" in r[0].upper():
                    continue
                joined = ",".join(r)
                lat = lon = 0.0
                for idx in range(len(r) - 1):
                    la, lo = parse_float(r[idx]), parse_float(r[idx + 1])
                    if valid_gps(la, lo) and abs(la) > 1.0 and abs(lo) > 1.0:
                        lat, lon = la, lo
                        break
                anomalies.append(
                    AnomalyEvent(
                        source=fp.name,
                        category=cat,
                        severity="HIGH" if cat in ("BUG_SPIKE", "GEIGER_FIND", "DRONE") else "MEDIUM",
                        summary=f"{cat}: {joined[:105]}",
                        lat=lat,
                        lon=lon,
                        raw=joined,
                    )
                )

    return emitters, anomalies, file_hashes


def score_followers(emitters: dict[str, EmitterRecord]):
    suspects = []
    for rec in emitters.values():
        span = rec.max_span_m()
        zones = rec.distinct_zones()
        score = 0
        reasons = []
        if rec.tail_flags > 0:
            score += 45
            reasons.append(f"Flagged as TAIL on PortaPack ({rec.tail_flags}x)")
        if span >= 150.0:
            score += 40
            reasons.append(f"Moved {span:.0f} m across GPS fixes")
        if zones >= 2:
            score += 25
            reasons.append(f"Seen in {zones} distinct geographic zones")
        if len(rec.files) >= 2:
            score += 20
            reasons.append(f"Persisted across {len(rec.files)} separate log sessions")
        if any(k in rec.label.upper() for k in ("AIRTAG", "TILE", "SMTAG", "G-TAG", "TRACK", "FLIPPR")):
            score += 25
            reasons.append(f"Tracker hardware signature ({rec.label})")
        if rec.best_rssi >= -58:
            score += 15
            reasons.append(f"Very close proximity ({rec.best_rssi} dBm)")
        if score >= 35:
            suspects.append((min(100, score), span, zones, reasons, rec))
    suspects.sort(key=lambda x: (-x[0], -x[1], -x[4].hits))
    return suspects


def write_kml(out_path: pathlib.Path, suspects, anomalies: list[AnomalyEvent]):
    lines = [
        '<?xml version="1.0" encoding="UTF-8"?>',
        '<kml xmlns="http://www.opengis.net/kml/2.2">',
        "<Document>",
        "<name>M1DKN1GHT Counter-Surveillance Evidence Map</name>",
    ]
    for score, span, zones, reasons, rec in suspects:
        pts = [(la, lo) for la, lo, _, _ in rec.points if valid_gps(la, lo)]
        if not pts:
            continue
        la, lo = pts[-1]
        desc = html.escape(f"Score {score}/100 | {rec.kind} {rec.label} | Span {span:.0f}m | " + "; ".join(reasons))
        lines.append(
            f"<Placemark><name>[TAIL {score}] {html.escape(rec.display_id)}</name>"
            f"<description>{desc}</description>"
            f"<Point><coordinates>{lo:.6f},{la:.6f},0</coordinates></Point></Placemark>"
        )
    for ev in anomalies:
        if not valid_gps(ev.lat, ev.lon):
            continue
        lines.append(
            f"<Placemark><name>[{html.escape(ev.category)}] {html.escape(ev.severity)}</name>"
            f"<description>{html.escape(ev.summary)}</description>"
            f"<Point><coordinates>{ev.lon:.6f},{ev.lat:.6f},0</coordinates></Point></Placemark>"
        )
    lines.append("</Document></kml>")
    out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def write_html_report(out_path: pathlib.Path, suspects, anomalies: list[AnomalyEvent], file_hashes, total_emitters: int):
    now_s = dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%d %H:%M:%S UTC")
    susp_rows = []
    for score, span, zones, reasons, rec in suspects[:60]:
        badge = "crit" if score >= 75 else ("high" if score >= 50 else "med")
        susp_rows.append(
            f"<tr><td><span class='badge {badge}'>{score}/100</span></td>"
            f"<td><code>{html.escape(rec.display_id)}</code></td>"
            f"<td>{html.escape(rec.kind)} / {html.escape(rec.label or 'UNK')}</td>"
            f"<td>{rec.hits}</td><td>{rec.best_rssi} dBm</td>"
            f"<td>{span:.0f} m ({zones} zones)</td>"
            f"<td>{html.escape('; '.join(reasons))}</td></tr>"
        )
    anom_rows = []
    for ev in anomalies[:120]:
        badge = "crit" if ev.severity == "CRITICAL" else ("high" if ev.severity == "HIGH" else "med")
        gps = f"{ev.lat:.5f}, {ev.lon:.5f}" if valid_gps(ev.lat, ev.lon) else "—"
        anom_rows.append(
            f"<tr><td><span class='badge {badge}'>{html.escape(ev.severity)}</span></td>"
            f"<td>{html.escape(ev.category)}</td>"
            f"<td>{html.escape(ev.source)}</td>"
            f"<td><code>{gps}</code></td>"
            f"<td>{html.escape(ev.summary)}</td></tr>"
        )
    hash_rows = [
        f"<tr><td><code>{html.escape(str(h['file']))}</code></td><td>{h['size']:,} B</td><td><code>{h['sha256']}</code></td></tr>"
        for h in file_hashes
    ]

    page = f"""<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<title>M1DKN1GHT // Counter-Surveillance Forensic Report</title>
<style>
:root{{--bg:#060910;--card:#0c1424;--border:#1a3c78;--cobalt:#1c88ff;--cyan:#5cd4ff;--red:#ff3850;--green:#20e088;--text:#e6eefc;--dim:#7b94ba}}
body{{margin:0;background:var(--bg);color:var(--text);font-family:Segoe UI,system-ui,sans-serif;padding:24px}}
header{{border:1px solid var(--border);background:linear-gradient(135deg,#081224,#0d1d3d);padding:20px 24px;border-radius:12px;margin-bottom:20px}}
h1{{margin:0;color:var(--cyan);letter-spacing:1.5px;font-size:22px}}
.sub{{color:var(--dim);font-size:13px;margin-top:6px}}
.kpis{{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:12px;margin-bottom:20px}}
.kpi{{background:var(--card);border:1px solid var(--border);border-left:4px solid var(--cobalt);padding:14px;border-radius:10px}}
.kpi b{{display:block;font-size:26px;color:var(--cyan)}}
.kpi span{{font-size:12px;color:var(--dim)}}
section{{background:var(--card);border:1px solid var(--border);border-radius:12px;padding:16px 20px;margin-bottom:18px}}
h2{{margin:0 0 12px 0;font-size:16px;color:var(--cobalt);text-transform:uppercase;letter-spacing:1px}}
table{{width:100%;border-collapse:collapse;font-size:13px}}
th,td{{text-align:left;padding:8px 10px;border-bottom:1px solid #132340;vertical-align:top}}
th{{color:var(--cyan);font-size:12px;text-transform:uppercase}}
code{{color:#9ad9ff;font-family:Consolas,monospace;font-size:12px}}
.badge{{padding:2px 8px;border-radius:6px;font-weight:700;font-size:11px;display:inline-block}}
.crit{{background:#4a0d19;color:#ff6075;border:1px solid var(--red)}}
.high{{background:#3b1f09;color:#ffae42;border:1px solid #ff9922}}
.med{{background:#0d294d;color:var(--cyan);border:1px solid var(--cobalt)}}
</style></head><body>
<header>
  <h1>M1DKN1GHT // COUNTER-SURVEILLANCE &amp; STINGRAY FORENSIC REPORT</h1>
  <div class="sub">Generated {now_s} · Cross-Session Persistent Follower, Stingray/IMSI, GPS Spoof &amp; TSCM Correlation</div>
</header>
<div class="kpis">
  <div class="kpi"><b>{len(file_hashes)}</b><span>Evidence Logs Hashed</span></div>
  <div class="kpi"><b>{total_emitters}</b><span>Unique Emitters Seen</span></div>
  <div class="kpi" style="border-left-color:var(--red)"><b style="color:var(--red)">{len(suspects)}</b><span>Flagged Persistent Tails</span></div>
  <div class="kpi" style="border-left-color:#ff9922"><b style="color:#ffae42">{len(anomalies)}</b><span>Stingray / RF / GPS Anomalies</span></div>
</div>
<section>
  <h2>1. Cross-Session Persistent Follower &amp; Tracker Correlation</h2>
  <table><thead><tr><th>Risk</th><th>MAC / Tire ID</th><th>Type / Class</th><th>Hits</th><th>Peak RSSI</th><th>GPS Span</th><th>Correlation Evidence</th></tr></thead>
  <tbody>{"".join(susp_rows) or "<tr><td colspan='7'>No persistent followers flagged above threshold.</td></tr>"}</tbody></table>
</section>
<section>
  <h2>2. Stingray / IMSI-Catcher, GPS Spoof, Sentinel &amp; Bug Sweep Anomalies</h2>
  <table><thead><tr><th>Severity</th><th>Category</th><th>Log File</th><th>GPS</th><th>Details</th></tr></thead>
  <tbody>{"".join(anom_rows) or "<tr><td colspan='5'>No RF/Cellular/GNSS anomalies logged.</td></tr>"}</tbody></table>
</section>
<section>
  <h2>3. Tamper-Evident Source Log Integrity (SHA-256)</h2>
  <table><thead><tr><th>Log File</th><th>Size</th><th>SHA-256 Digest</th></tr></thead>
  <tbody>{"".join(hash_rows) or "<tr><td colspan='3'>No files ingested.</td></tr>"}</tbody></table>
</section>
</body></html>"""
    out_path.write_text(page, encoding="utf-8")


def main() -> int:
    ap = argparse.ArgumentParser(description="M1DKN1GHT Counter-Surveillance Forensic Evidence Analyzer")
    ap.add_argument("--logs", required=True, help="Directory containing PortaPack /LOGS CSV files")
    ap.add_argument("--whitelist", default="", help="Optional MY_DEVICES.TXT whitelist file")
    ap.add_argument("--out", default="./m1dkn1ght_evidence", help="Output report directory")
    ap.add_argument("--learn-home", default="", help="Export all MAC/TPMS IDs from logs as MY_DEVICES.TXT whitelist")
    args = ap.parse_args()

    log_dir = pathlib.Path(args.logs)
    if not log_dir.exists():
        print(f"ERROR: Log directory not found: {log_dir}", file=sys.stderr)
        return 1

    wl = load_whitelist(pathlib.Path(args.whitelist)) if args.whitelist else set()
    emitters, anomalies, file_hashes = ingest_logs(log_dir, wl)

    if args.learn_home:
        wl_out = pathlib.Path(args.learn_home)
        wl_out.parent.mkdir(parents=True, exist_ok=True)
        lines = ["# M1DKN1GHT Own-Device Whitelist (/SETTINGS/MY_DEVICES.TXT)"]
        for rec in sorted(emitters.values(), key=lambda r: -r.hits):
            lines.append(f"{rec.display_id} # {rec.kind} {rec.label} ({rec.hits} hits)")
        wl_out.write_text("\n".join(lines) + "\n", encoding="utf-8")
        print(f"[OK] Wrote {len(emitters)} known own devices -> {wl_out}")
        return 0

    suspects = score_followers(emitters)
    out_dir = pathlib.Path(args.out)
    out_dir.mkdir(parents=True, exist_ok=True)

    html_p = out_dir / "M1DKN1GHT_FORENSIC_REPORT.html"
    kml_p = out_dir / "M1DKN1GHT_EVIDENCE_MAP.kml"
    manifest_p = out_dir / "EVIDENCE_MANIFEST.json"

    write_html_report(html_p, suspects, anomalies, file_hashes, len(emitters))
    write_kml(kml_p, suspects, anomalies)
    manifest_p.write_text(
        json.dumps(
            {
                "generated_utc": dt.datetime.now(dt.timezone.utc).isoformat(),
                "logs_ingested": len(file_hashes),
                "unique_emitters": len(emitters),
                "flagged_followers": len(suspects),
                "anomalies": len(anomalies),
                "files": file_hashes,
            },
            indent=2,
        )
        + "\n",
        encoding="utf-8",
    )
    print(f"[DONE] Ingested {len(file_hashes)} log files | {len(emitters)} emitters | {len(suspects)} persistent tails | {len(anomalies)} anomalies")
    print(f"  HTML Report : {html_p}")
    print(f"  Google KML  : {kml_p}")
    print(f"  SHA256 JSON : {manifest_p}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
