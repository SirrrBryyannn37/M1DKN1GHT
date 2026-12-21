#!/usr/bin/env python3
"""
M1DKN1GHT Authorized Local-LAN IP-CCTV / ONVIF / RTSP / MJPEG Discovery & Live Viewer.

Complements PortaPack's RF `CCTV Vision` (analog wireless 900M/1.2G/2.4G/5.8G cameras)
by giving Operator digital IP/Wi-Fi camera capability on his own authorized local LAN:
  - WS-Discovery UDP multicast (239.255.255.250:3702) for ONVIF cameras on local LAN
  - Optional targeted authorized local-subnet check (ports 554 RTSP, 8554, 8000, 8080)
  - Direct live playback via ffplay / VLC or lightweight local MJPEG/snapshot viewer

Safety: Strictly restricted to RFC-1918 private local subnets (10.x, 172.16-31.x, 192.168.x)
and localhost; never scans public IPs or performs credential brute-forcing.

Usage:
  python cctv_ip_viewer.py --discover                  # ONVIF WS-Discovery on local LAN
  python cctv_ip_viewer.py --scan 192.168.1.0/24       # Check local LAN for RTSP/HTTP cam ports
  python cctv_ip_viewer.py --view rtsp://192.168.1.50:554/stream1
"""
from __future__ import annotations

import argparse
import concurrent.futures
import ipaddress
import re
import shutil
import socket
import subprocess
import sys
import uuid

WS_DISCOVERY_PROBE = """<?xml version="1.0" encoding="UTF-8"?>
<e:Envelope xmlns:e="http://www.w3.org/2003/05/soap-envelope"
            xmlns:w="http://schemas.xmlsoap.org/ws/2004/08/addressing"
            xmlns:d="http://schemas.xmlsoap.org/ws/2005/04/discovery"
            xmlns:dn="http://www.onvif.org/ver10/network/wsdl">
  <e:Header>
    <w:MessageID>uuid:{msg_id}</w:MessageID>
    <w:To e:mustUnderstand="true">urn:schemas-xmlsoap-org:ws:2005:04:discovery</w:To>
    <w:Action>http://schemas.xmlsoap.org/ws/2005/04/discovery/Probe</w:Action>
  </e:Header>
  <e:Body>
    <d:Probe>
      <d:Types>dn:NetworkVideoTransmitter</d:Types>
    </d:Probe>
  </e:Body>
</e:Envelope>"""


def is_private_network(cidr: str) -> ipaddress.IPv4Network:
    net = ipaddress.IPv4Network(cidr, strict=False)
    if not (net.is_private or net.is_loopback):
        raise ValueError(f"Refusing non-private subnet {cidr}: local LAN / lab subnets only.")
    if net.num_addresses > 1024:
        raise ValueError(f"Subnet {cidr} too large (>1024 hosts); use a /24 or smaller local LAN.")
    return net


def discover_onvif(timeout_s: float = 3.0) -> list[dict]:
    print(f"[ONVIF] Sending local WS-Discovery multicast probe (timeout {timeout_s}s)...")
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM, socket.IPPROTO_UDP)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    sock.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_TTL, 2)
    sock.settimeout(0.4)
    payload = WS_DISCOVERY_PROBE.format(msg_id=uuid.uuid4()).encode("utf-8")
    sock.sendto(payload, ("239.255.255.250", 3702))

    found: dict[str, dict] = {}
    import time
    end = time.time() + timeout_s
    while time.time() < end:
        try:
            data, addr = sock.recvfrom(8192)
            text = data.decode("utf-8", errors="ignore")
            xaddrs = re.findall(r"<[^:>]*XAddrs[^>]*>([^<]+)<", text)
            scopes = re.findall(r"<[^:>]*Scopes[^>]*>([^<]+)<", text)
            found[addr[0]] = {
                "ip": addr[0],
                "xaddrs": xaddrs[0].strip() if xaddrs else "",
                "scopes": scopes[0].strip()[:140] if scopes else "",
            }
        except socket.timeout:
            continue
        except OSError:
            break
    sock.close()
    return list(found.values())


def probe_host_ports(ip: str, ports: tuple[int, ...], timeout_s: float = 0.35) -> tuple[str, list[int]]:
    open_ports = []
    for port in ports:
        s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        s.settimeout(timeout_s)
        try:
            if s.connect_ex((ip, port)) == 0:
                open_ports.append(port)
        except OSError:
            pass
        finally:
            s.close()
    return (ip, open_ports)


def scan_local_lan(cidr: str):
    net = is_private_network(cidr)
    ports = (554, 8554, 8000, 8080, 80)
    print(f"[LAN CCTV] Checking {net} on camera ports {ports}...")
    hits = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=64) as ex:
        futs = [ex.submit(probe_host_ports, str(h), ports) for h in net.hosts()]
        for f in concurrent.futures.as_completed(futs):
            ip, op = f.result()
            if op:
                hits.append((ip, op))
    hits.sort(key=lambda x: tuple(int(p) for p in x[0].split(".")))
    if not hits:
        print("  No RTSP/HTTP camera endpoints detected on that subnet.")
    for ip, op in hits:
        tag = " [RTSP STREAM LIKELY]" if (554 in op or 8554 in op) else ""
        print(f"  {ip:15s} open={op}{tag}")


def view_stream(url: str):
    ffplay = shutil.which("ffplay")
    vlc = shutil.which("vlc") or (
        r"C:\Program Files\VideoLAN\VLC\vlc.exe"
        if shutil.which("vlc") is None and __import__("os").path.exists(r"C:\Program Files\VideoLAN\VLC\vlc.exe")
        else None
    )
    if ffplay:
        cmd = [ffplay, "-rtsp_transport", "tcp", "-fflags", "nobuffer", "-flags", "low_delay", "-window_title", f"M1DKN1GHT CCTV - {url}", url]
        print("Launching ffplay:", " ".join(cmd))
        subprocess.run(cmd)
    elif vlc:
        cmd = [vlc, "--network-caching=200", url]
        print("Launching VLC:", " ".join(cmd))
        subprocess.run(cmd)
    else:
        print("Install ffmpeg (`winget install Gyan.FFmpeg`) or VLC (`winget install VideoLAN.VLC`) to open live RTSP streams.")
        print(f"Target stream URL: {url}")


def main():
    ap = argparse.ArgumentParser(description="M1DKN1GHT Authorized LAN IP-CCTV Discovery & Live Viewer")
    ap.add_argument("--discover", action="store_true", help="Run ONVIF WS-Discovery on local LAN")
    ap.add_argument("--scan", metavar="CIDR", help="Scan private LAN subnet for RTSP/HTTP cam ports (e.g. 192.168.1.0/24)")
    ap.add_argument("--view", metavar="URL", help="Open live RTSP/MJPEG stream URL in ffplay/VLC")
    args = ap.parse_args()

    if not (args.discover or args.scan or args.view):
        args.discover = True

    if args.discover:
        cams = discover_onvif()
        print(f"[ONVIF] Found {len(cams)} local camera(s):")
        for c in cams:
            print(f"  IP={c['ip']} | XAddrs={c['xaddrs']} | {c['scopes']}")
    if args.scan:
        scan_local_lan(args.scan)
    if args.view:
        view_stream(args.view)


if __name__ == "__main__":
    main()
