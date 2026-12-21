#!/usr/bin/env python3
"""
M1DKN1GHT PC Digital RF & Sub-GHz Protocol Scanner (WSL2 HackRF USB Mode Bridge)

Modes:
  iot-rf   -> Live rtl_433 decoding 250+ Sub-GHz IoT protocols (315/345/433.92/915 MHz: smart meters,
              Honeywell/2GIG/DSC security sensors, weather stations, smart plugs, TPMS, doorbells)
  same-pc  -> Live NWS NOAA Weather Radio SAME/EAS ASCII text decoder via HackRF + multimon-ng
              (auto-accepts any US NOAA WX1..WX7 frequency across all 50 states)
  pocsag   -> Live POCSAG 512/1200/2400 & FLEX pager decoder via HackRF + multimon-ng
  digital  -> Live P25 Phase 1 / DMR / NXDN digital public-safety voice scanner (uses dsd-fme/dsd)
"""
from __future__ import annotations

import argparse
import shutil
import subprocess
import sys


NOAA_WX = {
    "1": 162400000, "2": 162425000, "3": 162450000, "4": 162475000,
    "5": 162500000, "6": 162525000, "7": 162550000,
}


def run_wsl(cmd: str) -> int:
    print(f"[M1DKN1GHT WSL2] {cmd}", flush=True)
    return subprocess.call(["wsl.exe", "-d", "Ubuntu", "-u", "bryan", "--", "bash", "-lc", cmd])


def main() -> int:
    ap = argparse.ArgumentParser(description="M1DKN1GHT PC Digital RF & Sub-GHz IoT Decoder")
    sub = ap.add_subparsers(dest="mode", required=True)

    p_iot = sub.add_parser("iot-rf", help="Decode 250+ Sub-GHz IoT protocols via rtl_433 + HackRF")
    p_iot.add_argument("--hop", type=int, default=15, help="Seconds per band (default 15)")

    p_same = sub.add_parser("same-pc", help="Decode live NWS SAME/EAS ASCII alerts via multimon-ng")
    p_same.add_argument("--wx", default="7", choices=list(NOAA_WX.keys()), help="NOAA WX1..WX7 (default 7 = 162.550)")

    p_poc = sub.add_parser("pocsag", help="Decode POCSAG/FLEX pager channels via multimon-ng")
    p_poc.add_argument("--freq", type=int, default=152480000, help="Center freq Hz (default 152480000)")

    p_dig = sub.add_parser("digital", help="Live P25/DMR/NXDN digital voice decoder via HackRF")
    p_dig.add_argument("--freq", type=int, default=771000000, help="Target digital channel Hz")

    args = ap.parse_args()

    print("[!] Ensure PortaPack is in HackRF USB Mode (on-device Utilities -> HackRF) and attached to WSL2 via usbipd if needed.")

    if args.mode == "iot-rf":
        cmd = (
            f"rtl_433 -d driver=hackrf "
            f"-f 433.92M -f 315M -f 345M -f 915M -H {args.hop} "
            f"-M level -M protocol -M time:local"
        )
        return run_wsl(cmd)

    if args.mode == "same-pc":
        freq = NOAA_WX[args.wx]
        print(f"[*] Listening for bit-exact NWS SAME/EAS bursts on WX{args.wx} ({freq/1e6:.3f} MHz)...")
        # Uses hackrf_transfer -> python/sox NFM demod -> multimon-ng -a EAS
        cmd = (
            f"rtl_fm -d driver=hackrf -f {freq} -M fm -s 22050 -g 40 - 2>/dev/null | "
            f"multimon-ng -t raw -a EAS /dev/stdin || "
            f"echo '[INFO] Tip: install soapy/rtl_fm bridge or pipe SDR++ NFM audio to: multimon-ng -a EAS'"
        )
        return run_wsl(cmd)

    if args.mode == "pocsag":
        cmd = (
            f"rtl_fm -d driver=hackrf -f {args.freq} -M fm -s 22050 -g 40 - 2>/dev/null | "
            f"multimon-ng -t raw -a POCSAG512 -a POCSAG1200 -a POCSAG2400 -a FLEX /dev/stdin"
        )
        return run_wsl(cmd)

    if args.mode == "digital":
        cmd = (
            "if command -v dsd-fme >/dev/null 2>&1; then "
            "  echo '[*] Starting dsd-fme P25/DMR/NXDN decoder (listen on UDP 7355 from SDR++ / GQRX)...'; "
            "  dsd-fme -i udp:0.0.0.0:7355 -fa; "
            "elif command -v dsd >/dev/null 2>&1; then "
            "  dsd -fa; "
            "else "
            "  echo '[INFO] dsd-fme not installed in WSL2 yet.'; "
            "  echo 'Install in 1 command inside WSL2:'; "
            "  echo '  git clone https://github.com/lwvmobile/dsd-fme && cd dsd-fme && ./install.sh'; "
            "  echo 'Or on Windows, download SDRTrunk (best 50-state P25 Phase 1/2 + DMR trunking GUI for HackRF):'; "
            "  echo '  https://github.com/DSheirer/sdrtrunk/releases'; "
            "fi"
        )
        return run_wsl(cmd)

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
