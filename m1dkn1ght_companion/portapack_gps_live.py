#!/usr/bin/env python3
"""
M1DKN1GHT Live Moving GPS Bridge for PortaPack H1 / HackRF R9 (COM7).

Streams your live moving GPS position + heading at 1 Hz over USB serial (`gotgps` &
`gotorientation`) straight into PortaPack Mayhem's `GPS Live` app (and WardriveMap /
ADS-B / Foxhunt / GeoMap), so your yellow position arrow and breadcrumb trail move
LIVE in real time even on a PortaPack H1 without soldered I2C/UART GPS silicon!

Supported live GPS sources (auto-detected or explicitly chosen):
  1. --nmea COMx     : External USB NMEA GPS receiver puck (u-blox NEO-6M/8M/G-STAR/etc., 9600/4800/38400 baud)
  2. --win-loc       : Windows Location Service (WinRT Geolocator — laptop Wi-Fi/GNSS/cellular positioning)
  3. --demo          : Live moving NJ drive simulation around Ocean/Monmouth County (verify live map movement!)
  4. --fixed LAT LON : Pin a known coordinate once + keepalive

Usage:
  python portapack_gps_live.py --port COM7 --win-loc
  python portapack_gps_live.py --port COM7 --nmea COM8 --nmea-baud 9600
  python portapack_gps_live.py --port COM7 --demo
"""
from __future__ import annotations

import argparse
import math
import subprocess
import sys
import time

try:
    import serial
    import serial.tools.list_ports
except ImportError:
    print("ERROR: pyserial required (`pip install pyserial`).")
    sys.exit(1)


def find_portapack_port() -> str | None:
    for p in serial.tools.list_ports.comports():
        hwid = (p.hwid or "").upper()
        desc = (p.description or "").upper()
        if "1D50" in hwid and ("6018" in hwid or "6089" in hwid):
            return p.device
        if "PORTAPACK" in desc or "HACKRF" in desc:
            return p.device
    return None


def parse_nmea_coord(raw: str, hemi: str) -> float | None:
    if not raw or not hemi:
        return None
    try:
        dot = raw.index(".")
        deg_len = dot - 2
        deg = float(raw[:deg_len])
        mins = float(raw[deg_len:])
        val = deg + mins / 60.0
        if hemi in ("S", "W"):
            val = -val
        return val
    except Exception:
        return None


def compute_bearing(lat1: float, lon1: float, lat2: float, lon2: float) -> int:
    phi1, phi2 = math.radians(lat1), math.radians(lat2)
    dlon = math.radians(lon2 - lon1)
    y = math.sin(dlon) * math.cos(phi2)
    x = math.cos(phi1) * math.sin(phi2) - math.sin(phi1) * math.cos(phi2) * math.cos(dlon)
    brg = (math.degrees(math.atan2(y, x)) + 360.0) % 360.0
    return int(round(brg)) % 360


def poll_windows_location() -> tuple[float, float, int, int, int, int | None] | None:
    """Query Windows System.Device.Location.GeoCoordinateWatcher once."""
    ps = (
        "Add-Type -AssemblyName System.Device; "
        "$w = New-Object System.Device.Location.GeoCoordinateWatcher; "
        "$w.TryStart($false, [TimeSpan]::FromSeconds(4)) | Out-Null; "
        "$c = $w.Position.Location; "
        "if ($c.IsUnknown) { Write-Output 'UNKNOWN' } else { "
        "$alt = if ([double]::IsNaN($c.Altitude)) { 0 } else { [int]$c.Altitude }; "
        "$spd = if ([double]::IsNaN($c.Speed)) { 0 } else { [int]($c.Speed * 3.6) }; "
        "$crs = if ([double]::IsNaN($c.Course)) { -1 } else { [int]$c.Course }; "
        "Write-Output (\"{0:F6},{1:F6},{2},{3},{4}\" -f $c.Latitude,$c.Longitude,$alt,$spd,$crs) }; "
        "$w.Stop()"
    )
    r = subprocess.run(["powershell", "-NoProfile", "-Command", ps], capture_output=True, text=True, timeout=8)
    out = (r.stdout or "").strip().splitlines()
    if not out or out[-1] == "UNKNOWN":
        return None
    parts = out[-1].split(",")
    if len(parts) != 5:
        return None
    lat, lon = float(parts[0]), float(parts[1])
    alt, spd, crs = int(parts[2]), int(parts[3]), int(parts[4])
    return (lat, lon, alt, spd, 8, crs if crs >= 0 else None)


def send_gps_frame(ser: serial.Serial, lat: float, lon: float, alt: int, spd_kmh: int, sats: int, heading: int | None):
    cmd1 = f"gotgps {lat:.6f} {lon:.6f} {int(alt)} {int(spd_kmh)} {int(sats)}\r\n"
    ser.write(cmd1.encode("ascii"))
    ser.flush()
    time.sleep(0.04)
    if heading is not None:
        cmd2 = f"gotorientation {int(heading) % 360} 0\r\n"
        ser.write(cmd2.encode("ascii"))
        ser.flush()
    ser.read_all()


def run_nmea_bridge(pp_ser: serial.Serial, nmea_port: str, nmea_baud: int):
    print(f"[GPS Bridge] Reading live NMEA stream from {nmea_port} @ {nmea_baud} baud -> PortaPack...")
    lat = lon = None
    alt = 0
    spd_kmh = 0
    sats = 0
    hdg = None
    last_send = 0.0
    with serial.Serial(nmea_port, nmea_baud, timeout=1.0) as gps:
        while True:
            line = gps.readline().decode("ascii", errors="ignore").strip()
            if not line.startswith("$"):
                continue
            parts = line.split("*")[0].split(",")
            tag = parts[0][-3:]
            if tag == "GGA" and len(parts) >= 10:
                la = parse_nmea_coord(parts[2], parts[3])
                lo = parse_nmea_coord(parts[4], parts[5])
                if la is not None and lo is not None:
                    lat, lon = la, lo
                if parts[7].isdigit():
                    sats = int(parts[7])
                if parts[9]:
                    try:
                        alt = int(round(float(parts[9])))
                    except ValueError:
                        pass
            elif tag == "RMC" and len(parts) >= 9 and parts[2] == "A":
                la = parse_nmea_coord(parts[3], parts[4])
                lo = parse_nmea_coord(parts[5], parts[6])
                if la is not None and lo is not None:
                    lat, lon = la, lo
                if parts[7]:
                    try:
                        spd_kmh = int(round(float(parts[7]) * 1.852))  # knots -> km/h
                    except ValueError:
                        pass
                if parts[8]:
                    try:
                        hdg = int(round(float(parts[8]))) % 360
                    except ValueError:
                        pass
            now = time.time()
            if lat is not None and lon is not None and (now - last_send) >= 1.0:
                send_gps_frame(pp_ser, lat, lon, alt, spd_kmh, sats, hdg)
                print(f"[LIVE NMEA] lat={lat:.5f} lon={lon:.5f} alt={alt}m spd={spd_kmh}km/h hdg={hdg} sats={sats}")
                last_send = now


def run_win_location_bridge(pp_ser: serial.Serial, interval: float):
    print("[GPS Bridge] Streaming live Windows Location -> PortaPack (Ctrl+C to stop)...")
    prev = None
    while True:
        fix = poll_windows_location()
        if fix:
            lat, lon, alt, spd, sats, crs = fix
            if crs is None and prev and (abs(lat - prev[0]) > 1e-5 or abs(lon - prev[1]) > 1e-5):
                crs = compute_bearing(prev[0], prev[1], lat, lon)
            send_gps_frame(pp_ser, lat, lon, alt, spd, sats, crs)
            print(f"[LIVE WIN] lat={lat:.5f} lon={lon:.5f} alt={alt}m spd={spd}km/h hdg={crs} sats={sats}")
            prev = (lat, lon)
        else:
            print("[WAIT] Windows Location unavailable (enable Settings -> Privacy -> Location Services, or use --nmea COMx).")
        time.sleep(interval)


def run_demo_bridge(pp_ser: serial.Serial):
    print("[GPS Bridge] Running live moving demo track (Ocean/Monmouth County NJ) -> PortaPack (Ctrl+C to stop)...")
    center_lat, center_lon = 39.9537, -74.1979
    radius = 0.012
    angle = 0.0
    prev = None
    while True:
        lat = center_lat + radius * math.sin(angle)
        lon = center_lon + (radius * 1.3) * math.cos(angle)
        hdg = compute_bearing(prev[0], prev[1], lat, lon) if prev else 0
        send_gps_frame(pp_ser, lat, lon, 18, 42, 11, hdg)
        print(f"[DEMO LIVE] lat={lat:.5f} lon={lon:.5f} alt=18m spd=42km/h hdg={hdg:03d}deg sats=11")
        prev = (lat, lon)
        angle += 0.12
        time.sleep(1.0)


def main():
    ap = argparse.ArgumentParser(description="Live Moving GPS Streamer for PortaPack M1DKN1GHT")
    ap.add_argument("--port", help="PortaPack CDC COM port (auto-detects VID 1D50:6018 if omitted)")
    ap.add_argument("--nmea", help="External USB NMEA GPS COM port (e.g. COM8)")
    ap.add_argument("--nmea-baud", type=int, default=9600)
    ap.add_argument("--win-loc", action="store_true", help="Stream live Windows Location Services GPS")
    ap.add_argument("--demo", action="store_true", help="Stream live moving NJ route to verify map movement")
    ap.add_argument("--fixed", nargs=2, type=float, metavar=("LAT", "LON"), help="Push a fixed coordinate + keepalive")
    ap.add_argument("--interval", type=float, default=1.5)
    args = ap.parse_args()

    port = args.port or find_portapack_port()
    if not port:
        print("ERROR: PortaPack not detected on USB serial. Plug in PortaPack USB and re-run (or pass --port COM7).")
        sys.exit(1)

    print(f"[GPS Bridge] Opening PortaPack on {port}...")
    with serial.Serial(port, 115200, timeout=0.5) as pp:
        pp.write(b"\r\n")
        pp.flush()
        time.sleep(0.15)
        pp.read_all()

        if args.nmea:
            run_nmea_bridge(pp, args.nmea, args.nmea_baud)
        elif args.demo:
            run_demo_bridge(pp)
        elif args.fixed:
            lat, lon = args.fixed
            while True:
                send_gps_frame(pp, lat, lon, 15, 0, 9, 0)
                print(f"[FIXED] lat={lat:.5f} lon={lon:.5f}")
                time.sleep(args.interval)
        else:
            run_win_location_bridge(pp, args.interval)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\n[GPS Bridge] Stopped cleanly.")
