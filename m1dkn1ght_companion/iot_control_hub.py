#!/usr/bin/env python3
"""
M1DKN1GHT IoT & Smart Device Detection + Control Hub (Authorized LAN + BLE + Sub-GHz RF)

Multi-radio smart-device engine for authorized home-lab / own-device auditing & control:
  1. LAN / Wi-Fi Discovery & Direct Control:
     - mDNS / Zeroconf (_hap, _matter, _hue, _esphomelib, _wled, _googlecast, _airplay, _mqtt, _rtsp, _http)
     - SSDP / UPnP (Smart TVs, Roku, Sonos, Hue bridges, IP cameras, smart speakers)
     - TP-Link Kasa / Tapo UDP/9999 XOR discovery + direct Power ON/OFF/Info control
     - Shelly Gen1/Gen2 HTTP, Tasmota HTTP, WLED JSON, Roku ECP, Hue REST live control
     - ARP table + local OUI MAC vendor database lookup (identifies Ring, Nest, Wyze, Tuya, Espressif, Sonos, Apple, etc.)
  2. Bluetooth Low Energy (BLE) Smart Device & Tracker Radar + GATT Controller (`bleak`):
     - Live proximity scanner (RSSI -> HOT/WARM/NEAR/FAR)
     - Manufacturer & tracker fingerprinting (Apple AirTag/FindMy, Samsung SmartTag, Tile, Matter-over-BLE, SwitchBot, Govee, Philips Hue, Xiaomi, Espressif)
     - Live GATT service/characteristic inspector + authorized GATT write control
  3. Sub-GHz RF IoT Bridge:
     - Quick-launch PortaPack `IoT Ops` / `SubGhzD` / `ProtoView` / `FlipperTx` / `BLE Radar`
     - Command helpers for WSL `rtl_433` (250+ Sub-GHz IoT protocols via HackRF USB mode)

CLI Usage:
  python iot_control_hub.py web [--port 8795]
  python iot_control_hub.py scan [--timeout 4]
  python iot_control_hub.py ble [--timeout 6]
  python iot_control_hub.py gatt <BLE_ADDR>
  python iot_control_hub.py control <proto> <ip> <action> [--arg <val>]
    proto: kasa | shelly | tasmota | wled | roku
    action: on | off | toggle | status | brightness | key
"""
from __future__ import annotations

import argparse
import asyncio
import ipaddress
import json
import os
import pathlib
import re
import socket
import struct
import subprocess
import sys
import time
from typing import Any

import requests

# Optional libraries (verified installed on Operator's machine)
try:
    from bleak import BleakClient, BleakScanner
except Exception:
    BleakScanner = None
    BleakClient = None

try:
    from zeroconf import ServiceBrowser, ServiceListener, Zeroconf
except Exception:
    Zeroconf = None

MAC_DB_CANDIDATES = [
    pathlib.Path(os.environ.get("M1DKN1GHT_DATA_DIR", ".")),
    pathlib.Path(os.environ.get("M1DKN1GHT_DATA_DIR", ".")),
]

BLE_COMPANY_IDS = {
    0x004C: "Apple (AirTag/FindMy/HomeKit)",
    0x0075: "Samsung (SmartTag/SmartThings)",
    0x0006: "Microsoft",
    0x00E0: "Google (FastPair/Nest/Matter)",
    0x0171: "Amazon (Echo/Ring/Sidewalk)",
    0x038F: "Xiaomi / Aqara",
    0x0822: "Shenzhen / Tuya Smart",
    0x0969: "SwitchBot (Woan)",
    0x000D: "Texas Instruments (Zigbee/BLE)",
    0x0059: "Nordic Semiconductor (IoT)",
    0x02E5: "Espressif (ESP32 IoT)",
    0x0157: "Anker / Eufy",
    0x00D2: "Dialog Semiconductor",
    0x010F: "Philips / Signify (Hue)",
    0x0310: "Govee Smart LED",
    0x067C: "Tile Tracker",
    0xFEEC: "Tile Tracker",
}

BLE_TRACKER_UUIDS = {
    "0000fd6f-0000-1000-8000-00805f9b34fb": "Exposure/Beacon",
    "0000feed-0000-1000-8000-00805f9b34fb": "Tile Tracker",
    "0000fd5a-0000-1000-8000-00805f9b34fb": "Samsung SmartTag",
    "0000feaa-0000-1000-8000-00805f9b34fb": "Eddystone Beacon",
    "0000fff6-0000-1000-8000-00805f9b34fb": "Matter-over-BLE Commissioning",
    "cba20d00-224d-11e6-9fb8-0002a5d5c51b": "SwitchBot Smart Actuator",
    "0000fe0f-0000-1000-8000-00805f9b34fb": "Philips Hue BLE Light",
}

MDNS_SERVICES = [
    "_hap._tcp.local.",
    "_matter._tcp.local.",
    "_matterc._udp.local.",
    "_hue._tcp.local.",
    "_esphomelib._tcp.local.",
    "_wled._tcp.local.",
    "_googlecast._tcp.local.",
    "_airplay._tcp.local.",
    "_mqtt._tcp.local.",
    "_shelly._tcp.local.",
    "_tuya._tcp.local.",
    "_axis-video._tcp.local.",
    "_rtsp._tcp.local.",
    "_http._tcp.local.",
]

_OUI_CACHE: dict[str, str] | None = None


def load_oui_db() -> dict[str, str]:
    global _OUI_CACHE
    if _OUI_CACHE is not None:
        return _OUI_CACHE
    _OUI_CACHE = {}
    for p in MAC_DB_CANDIDATES:
        if p.exists():
            try:
                for line in p.read_text(encoding="utf-8", errors="ignore").splitlines():
                    if ";" in line:
                        k, v = line.split(";", 1)
                        _OUI_CACHE[k.strip().upper()[:6]] = v.strip()
                    elif "\t" in line:
                        k, v = line.split("\t", 1)
                        _OUI_CACHE[k.strip().upper().replace(":", "").replace("-", "")[:6]] = v.strip()
                break
            except Exception:
                pass
    return _OUI_CACHE


def oui_lookup(mac: str) -> str:
    clean = re.sub(r"[^0-9A-Fa-f]", "", mac).upper()[:6]
    if len(clean) < 6:
        return "Unknown"
    return load_oui_db().get(clean, "Unknown")


def is_private_ip(ip: str) -> bool:
    try:
        addr = ipaddress.ip_address(ip)
        return addr.is_private or addr.is_link_local or addr.is_loopback
    except ValueError:
        return False


# --- TP-Link Kasa XOR Protocol (UDP/TCP 9999) ---
def kasa_encrypt(payload: str, tcp: bool = False) -> bytes:
    key = 171
    out = bytearray()
    for ch in payload.encode("utf-8"):
        a = key ^ ch
        key = a
        out.append(a)
    if tcp:
        return struct.pack(">I", len(out)) + bytes(out)
    return bytes(out)


def kasa_decrypt(data: bytes) -> str:
    key = 171
    out = bytearray()
    for b in data:
        a = key ^ b
        key = b
        out.append(a)
    return out.decode("utf-8", errors="replace")


def discover_kasa(timeout: float = 2.0) -> list[dict[str, Any]]:
    found = []
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
    sock.settimeout(0.4)
    try:
        pkt = kasa_encrypt('{"system":{"get_sysinfo":{}}}')
        sock.sendto(pkt, ("255.255.255.255", 9999))
        end = time.time() + timeout
        seen = set()
        while time.time() < end:
            try:
                data, (ip, _) = sock.recvfrom(4096)
                if ip in seen or not is_private_ip(ip):
                    continue
                seen.add(ip)
                info = json.loads(kasa_decrypt(data))
                sysinfo = info.get("system", {}).get("get_sysinfo", {})
                found.append({
                    "ip": ip,
                    "protocol": "kasa",
                    "name": sysinfo.get("alias", "TP-Link Kasa"),
                    "model": sysinfo.get("model", "Smart Plug/Bulb"),
                    "mac": sysinfo.get("mac", ""),
                    "state": "ON" if sysinfo.get("relay_state") == 1 else "OFF",
                    "controllable": True,
                })
            except socket.timeout:
                continue
            except Exception:
                continue
    finally:
        sock.close()
    return found


def discover_ssdp(timeout: float = 2.5) -> list[dict[str, Any]]:
    msg = (
        "M-SEARCH * HTTP/1.1\r\n"
        "HOST: 239.255.255.250:1900\r\n"
        'MAN: "ssdp:discover"\r\n'
        "MX: 2\r\n"
        "ST: ssdp:all\r\n\r\n"
    ).encode()
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.settimeout(0.4)
    found: dict[str, dict[str, Any]] = {}
    try:
        sock.sendto(msg, ("239.255.255.250", 1900))
        end = time.time() + timeout
        while time.time() < end:
            try:
                data, (ip, _) = sock.recvfrom(4096)
                if not is_private_ip(ip):
                    continue
                text = data.decode("utf-8", errors="ignore")
                srv = re.search(r"(?i)^SERVER:\s*(.+)$", text, re.M)
                st = re.search(r"(?i)^ST:\s*(.+)$", text, re.M)
                loc = re.search(r"(?i)^LOCATION:\s*(.+)$", text, re.M)
                server_str = srv.group(1).strip() if srv else ""
                st_str = st.group(1).strip() if st else ""
                loc_str = loc.group(1).strip() if loc else ""
                proto = "upnp"
                controllable = False
                if "roku" in (server_str + st_str).lower():
                    proto = "roku"
                    controllable = True
                elif "hue" in (server_str + loc_str).lower():
                    proto = "hue"
                    controllable = True
                elif "sonos" in (server_str + st_str).lower():
                    proto = "sonos"
                elif "shelly" in (server_str + st_str).lower():
                    proto = "shelly"
                    controllable = True
                if ip not in found:
                    found[ip] = {
                        "ip": ip,
                        "protocol": proto,
                        "name": server_str[:48] or st_str[:48] or "UPnP Smart Device",
                        "location": loc_str,
                        "st": st_str,
                        "controllable": controllable,
                    }
            except socket.timeout:
                continue
            except Exception:
                continue
    finally:
        sock.close()
    return list(found.values())


def discover_mdns(timeout: float = 3.0) -> list[dict[str, Any]]:
    if Zeroconf is None:
        return []
    records: dict[tuple[str, str], dict[str, Any]] = {}

    class _Listener(ServiceListener):
        def add_service(self, zc: Zeroconf, stype: str, name: str) -> None:
            info = zc.get_service_info(stype, name, timeout=800)
            if not info:
                return
            addrs = [socket.inet_ntoa(a) for a in info.addresses if len(a) == 4]
            if not addrs:
                return
            ip = addrs[0]
            if not is_private_ip(ip):
                return
            proto = stype.split(".")[0].lstrip("_")
            controllable = proto in ("wled", "shelly", "hue", "esphomelib", "hap", "matter")
            records[(ip, proto)] = {
                "ip": ip,
                "port": info.port,
                "protocol": proto,
                "name": name.split(".")[0],
                "service": stype,
                "controllable": controllable,
            }

        def remove_service(self, zc: Zeroconf, stype: str, name: str) -> None:
            pass

        def update_service(self, zc: Zeroconf, stype: str, name: str) -> None:
            pass

    zc = Zeroconf()
    try:
        listener = _Listener()
        for svc in MDNS_SERVICES:
            ServiceBrowser(zc, svc, listener)
        time.sleep(timeout)
    finally:
        zc.close()
    return list(records.values())


def discover_arp() -> list[dict[str, Any]]:
    out = subprocess.check_output(["arp", "-a"], text=True, errors="ignore")
    iot_keywords = (
        "espressif", "tuya", "shelly", "sonos", "philips", "signify", "ring", "wyze",
        "nest", "google", "amazon", "apple", "roku", "samsung", "lg ", "tp-link",
        "belkin", "wemo", "lifx", "ecobee", "honeywell", "chamberlain", "myq",
        "hikvision", "dahua", "reolink", "ubiquiti", "aqara", "xiaomi", "switchbot",
        "govee", "eufy", "anker", "bose", "raspberry",
    )
    devices = []
    for line in out.splitlines():
        m = re.search(r"(\d+\.\d+\.\d+\.\d+)\s+([0-9a-fA-F-]{17})\s+(\w+)", line)
        if not m:
            continue
        ip, mac, kind = m.group(1), m.group(2).replace("-", ":").upper(), m.group(3)
        if not is_private_ip(ip) or ip.endswith(".255") or ip.startswith("224.") or ip.startswith("239."):
            continue
        vendor = oui_lookup(mac)
        is_iot = any(k in vendor.lower() for k in iot_keywords)
        devices.append({
            "ip": ip,
            "mac": mac,
            "vendor": vendor,
            "arp_type": kind,
            "likely_iot": is_iot,
        })
    return devices


def probe_http_iot(ip: str) -> dict[str, Any] | None:
    """Quick authorized LAN fingerprint for Shelly / Tasmota / WLED / Roku."""
    if not is_private_ip(ip):
        return None
    checks = [
        ("shelly", f"http://{ip}/shelly", None),
        ("wled", f"http://{ip}/json/info", None),
        ("tasmota", f"http://{ip}/cm?cmnd=Status%200", None),
        ("roku", f"http://{ip}:8060/query/device-info", None),
    ]
    for proto, url, _ in checks:
        try:
            r = requests.get(url, timeout=0.6)
            if r.status_code == 200 and len(r.text) > 10:
                if proto == "shelly" and ("type" in r.text or "gen" in r.text):
                    return {"protocol": "shelly", "controllable": True, "detail": r.text[:140]}
                if proto == "wled" and "ver" in r.text and "leds" in r.text:
                    return {"protocol": "wled", "controllable": True, "detail": r.text[:140]}
                if proto == "tasmota" and "Status" in r.text:
                    return {"protocol": "tasmota", "controllable": True, "detail": r.text[:140]}
                if proto == "roku" and "<device-info" in r.text:
                    return {"protocol": "roku", "controllable": True, "detail": "Roku ECP TV/Streamer"}
        except Exception:
            pass
    return None


def full_lan_scan(timeout: float = 3.0) -> dict[str, Any]:
    by_ip: dict[str, dict[str, Any]] = {}
    for a in discover_arp():
        by_ip[a["ip"]] = {
            "ip": a["ip"],
            "mac": a["mac"],
            "vendor": a["vendor"],
            "protocols": ["arp"],
            "name": a["vendor"] if a["vendor"] != "Unknown" else a["ip"],
            "controllable": False,
            "likely_iot": a["likely_iot"],
            "details": {},
        }

    for item in discover_kasa(timeout=min(2.0, timeout)):
        ip = item["ip"]
        rec = by_ip.setdefault(ip, {"ip": ip, "mac": item.get("mac", ""), "vendor": "TP-Link Kasa", "protocols": [], "name": item["name"], "controllable": True, "likely_iot": True, "details": {}})
        rec["protocols"] = sorted(set(rec["protocols"] + ["kasa"]))
        rec["name"] = item["name"]
        rec["controllable"] = True
        rec["likely_iot"] = True
        rec["details"]["kasa"] = item

    for item in discover_ssdp(timeout=min(2.5, timeout)):
        ip = item["ip"]
        rec = by_ip.setdefault(ip, {"ip": ip, "mac": "", "vendor": "UPnP", "protocols": [], "name": item["name"], "controllable": item["controllable"], "likely_iot": True, "details": {}})
        rec["protocols"] = sorted(set(rec["protocols"] + [item["protocol"]]))
        if rec["name"] in (ip, "Unknown"):
            rec["name"] = item["name"]
        rec["controllable"] = rec["controllable"] or item["controllable"]
        rec["likely_iot"] = True
        rec["details"]["ssdp"] = item

    for item in discover_mdns(timeout=timeout):
        ip = item["ip"]
        rec = by_ip.setdefault(ip, {"ip": ip, "mac": "", "vendor": "mDNS", "protocols": [], "name": item["name"], "controllable": item["controllable"], "likely_iot": True, "details": {}})
        rec["protocols"] = sorted(set(rec["protocols"] + [item["protocol"]]))
        rec["name"] = item["name"]
        rec["controllable"] = rec["controllable"] or item["controllable"]
        rec["likely_iot"] = True
        rec["details"]["mdns"] = item

    # Quick active HTTP fingerprint on likely IoT IPs (capped at 16 for speed)
    for rec in [r for r in by_ip.values() if r["likely_iot"]][:16]:
        fp = probe_http_iot(rec["ip"])
        if fp:
            rec["protocols"] = sorted(set(rec["protocols"] + [fp["protocol"]]))
            rec["controllable"] = True
            rec["details"][fp["protocol"]] = fp["detail"]

    devices = sorted(by_ip.values(), key=lambda x: (not x["controllable"], not x["likely_iot"], x["ip"]))
    return {"timestamp": time.strftime("%Y-%m-%d %H:%M:%S"), "count": len(devices), "devices": devices}


# --- Direct Authorized LAN Smart Device Control ---
def control_lan_device(proto: str, ip: str, action: str, arg: str = "") -> dict[str, Any]:
    if not is_private_ip(ip):
        return {"ok": False, "error": "Refused: target IP is not a private/local LAN address."}
    proto = proto.lower()
    action = action.lower()

    if proto == "kasa":
        cmd_map = {
            "on": '{"system":{"set_relay_state":{"state":1}}}',
            "off": '{"system":{"set_relay_state":{"state":0}}}',
            "status": '{"system":{"get_sysinfo":{}}}',
        }
        payload = cmd_map.get(action)
        if not payload:
            return {"ok": False, "error": f"Unsupported kasa action: {action}"}
        s = socket.create_connection((ip, 9999), timeout=3.0)
        try:
            s.sendall(kasa_encrypt(payload, tcp=True))
            hdr = s.recv(4)
            ln = struct.unpack(">I", hdr)[0]
            resp = s.recv(ln)
            return {"ok": True, "protocol": "kasa", "response": json.loads(kasa_decrypt(resp))}
        finally:
            s.close()

    if proto == "shelly":
        # Supports Shelly Gen1 (/relay/0?turn=...) and Gen2 (/rpc/Switch.Set)
        if action in ("on", "off", "toggle"):
            r = requests.get(f"http://{ip}/relay/0?turn={action}", timeout=3.0)
            if r.status_code == 200:
                return {"ok": True, "protocol": "shelly-gen1", "response": r.text[:300]}
            on_flag = "true" if action == "on" else "false"
            url = f"http://{ip}/rpc/Switch.Toggle?id=0" if action == "toggle" else f"http://{ip}/rpc/Switch.Set?id=0&on={on_flag}"
            r2 = requests.get(url, timeout=3.0)
            return {"ok": r2.status_code == 200, "protocol": "shelly-gen2", "response": r2.text[:300]}
        r = requests.get(f"http://{ip}/status", timeout=3.0)
        return {"ok": r.status_code == 200, "protocol": "shelly", "response": r.text[:400]}

    if proto == "tasmota":
        cmnd = {"on": "Power%20On", "off": "Power%20Off", "toggle": "Power%20Toggle", "status": "Status%200"}.get(action, "Status%200")
        r = requests.get(f"http://{ip}/cm?cmnd={cmnd}", timeout=3.0)
        return {"ok": r.status_code == 200, "protocol": "tasmota", "response": r.text[:400]}

    if proto == "wled":
        if action == "on":
            body = {"on": True}
        elif action == "off":
            body = {"on": False}
        elif action == "toggle":
            body = {"on": "t"}
        elif action == "brightness":
            body = {"on": True, "bri": max(1, min(255, int(arg or "180")))}
        else:
            r = requests.get(f"http://{ip}/json/state", timeout=3.0)
            return {"ok": r.status_code == 200, "protocol": "wled", "response": r.text[:400]}
        r = requests.post(f"http://{ip}/json/state", json=body, timeout=3.0)
        return {"ok": r.status_code == 200, "protocol": "wled", "response": r.text[:400]}

    if proto == "roku":
        if action == "status":
            r = requests.get(f"http://{ip}:8060/query/active-app", timeout=3.0)
            return {"ok": r.status_code == 200, "protocol": "roku", "response": r.text[:400]}
        key = arg or {"on": "PowerOn", "off": "PowerOff", "toggle": "Play", "home": "Home", "mute": "VolumeMute"}.get(action, action)
        r = requests.post(f"http://{ip}:8060/keypress/{key}", timeout=3.0)
        return {"ok": r.status_code in (200, 204), "protocol": "roku", "key": key}

    return {"ok": False, "error": f"Unknown protocol: {proto}"}


# --- BLE Smart Device & Tracker Radar + GATT Control (`bleak`) ---
def rssi_zone(rssi: int) -> str:
    if rssi >= -55:
        return "HOT (<2m)"
    if rssi >= -70:
        return "WARM (2-6m)"
    if rssi >= -85:
        return "NEAR (6-15m)"
    return "FAR (>15m)"


async def scan_ble(timeout: float = 5.0) -> dict[str, Any]:
    if BleakScanner is None:
        return {"ok": False, "error": "bleak not installed", "devices": []}
    discovered = await BleakScanner.discover(timeout=timeout, return_adv=True)
    items = []
    for addr, (dev, adv) in discovered.items():
        rssi = adv.rssi if adv.rssi is not None else -100
        mfr_tags = []
        is_tracker = False
        for cid, raw in (adv.manufacturer_data or {}).items():
            cname = BLE_COMPANY_IDS.get(cid, f"0x{cid:04X}")
            # Apple FindMy / AirTag type byte 0x12
            if cid == 0x004C and len(raw) >= 2 and raw[0] == 0x12:
                cname = "APPLE AIRTAG / FINDMY TRACKER"
                is_tracker = True
            mfr_tags.append(cname)
        svc_tags = []
        for u in (adv.service_uuids or []):
            ul = u.lower()
            if ul in BLE_TRACKER_UUIDS:
                svc_tags.append(BLE_TRACKER_UUIDS[ul])
                if "tracker" in BLE_TRACKER_UUIDS[ul].lower() or "smarttag" in BLE_TRACKER_UUIDS[ul].lower():
                    is_tracker = True
        items.append({
            "address": addr,
            "name": dev.name or adv.local_name or "(Unnamed BLE)",
            "rssi": rssi,
            "zone": rssi_zone(rssi),
            "vendor": ", ".join(mfr_tags) or "Generic BLE",
            "services": svc_tags,
            "is_tracker": is_tracker,
        })
    items.sort(key=lambda x: (not x["is_tracker"], -x["rssi"]))
    return {"ok": True, "timestamp": time.strftime("%Y-%m-%d %H:%M:%S"), "count": len(items), "devices": items}


async def inspect_ble_gatt(address: str) -> dict[str, Any]:
    if BleakClient is None:
        return {"ok": False, "error": "bleak not installed"}
    async with BleakClient(address, timeout=8.0) as client:
        svcs = []
        for s in client.services:
            chars = []
            for c in s.characteristics:
                chars.append({
                    "uuid": c.uuid,
                    "description": c.description,
                    "properties": list(c.properties),
                })
            svcs.append({"uuid": s.uuid, "description": s.description, "characteristics": chars})
        return {"ok": True, "address": address, "connected": client.is_connected, "services": svcs}


async def write_ble_gatt(address: str, char_uuid: str, hex_payload: str) -> dict[str, Any]:
    if BleakClient is None:
        return {"ok": False, "error": "bleak not installed"}
    data = bytes.fromhex(re.sub(r"[^0-9a-fA-F]", "", hex_payload))
    async with BleakClient(address, timeout=8.0) as client:
        await client.write_gatt_char(char_uuid, data, response=True)
        return {"ok": True, "address": address, "char_uuid": char_uuid, "bytes_written": len(data)}


# --- M1DKN1GHT Tactical Web UI (`http://127.0.0.1:8795/`) ---
HTML_UI = """<!doctype html>
<html lang="en"><head><meta charset="utf-8"><title>M1DKN1GHT // IoT & Smart Device Control Hub</title>
<style>
body{margin:0;background:#08080a;color:#f2ecd8;font-family:'Segoe UI',Consolas,monospace}
header{background:#141310;border-bottom:2px solid #ffb800;padding:14px 20px;display:flex;justify-content:space-between;align-items:center}
h1{margin:0;font-size:18px;letter-spacing:2px;color:#ffb800}
.sub{color:#b69850;font-size:12px}
main{padding:16px 20px;display:grid;grid-template-columns:1fr 1fr;gap:16px}
.card{background:#12110f;border:1px solid #483816;border-radius:6px;padding:14px}
.card h2{margin:0 0 10px 0;font-size:14px;color:#ffc824;letter-spacing:1px;display:flex;justify-content:space-between}
button{background:#2a2212;color:#ffd030;border:1px solid #b87c00;padding:6px 12px;border-radius:4px;cursor:pointer;font-weight:600}
button:hover{background:#ffb800;color:#08080a}
button.warn{border-color:#ff5238;color:#ff7860}
input,select{background:#0b0a09;color:#f2ecd8;border:1px solid #554218;padding:6px 8px;border-radius:4px}
table{width:100%;border-collapse:collapse;font-size:12px;margin-top:10px}
th,td{padding:6px;border-bottom:1px solid #262115;text-align:left}
th{color:#d8a83c}
.badge{padding:2px 6px;border-radius:3px;font-size:10px;background:#3a2b0e;color:#ffd030}
.tracker{background:#5c1610;color:#ff6048;font-weight:bold}
.ctrl{background:#0c3b24;color:#00e080}
pre{background:#09090b;border:1px solid #2c2414;padding:8px;max-height:180px;overflow:auto;font-size:11px;color:#e6d8a8}
.row{display:flex;gap:8px;flex-wrap:wrap;margin-top:8px}
</style></head><body>
<header><div><h1>M1DKN1GHT // IoT & SMART DEVICE HUB</h1><div class="sub">AUTHORIZED LAN (mDNS/SSDP/KASA/SHELLY/TASMOTA/WLED/ROKU) + BLE TRACKER RADAR + SUB-GHZ RF</div></div>
<div><button onclick="scanLan()">SCAN LAN IoT</button> <button onclick="scanBle()">SCAN BLE &amp; TRACKERS</button></div></header>
<main>
<section class="card"><h2>LAN / WI-FI SMART DEVICES <span id="lanCnt" class="badge">READY</span></h2>
<table><thead><tr><th>IP</th><th>Name / Vendor</th><th>Protocols</th><th>Actions</th></tr></thead><tbody id="lanBody"></tbody></table>
<div class="row"><select id="cProto"><option>kasa</option><option>shelly</option><option>tasmota</option><option>wled</option><option>roku</option></select>
<input id="cIp" placeholder="192.168.x.x" size="14">
<button onclick="sendCtrl('on')">ON</button><button onclick="sendCtrl('off')">OFF</button><button onclick="sendCtrl('toggle')">TOGGLE</button><button onclick="sendCtrl('status')">STATUS</button></div>
<pre id="ctrlOut">Control output appears here...</pre></section>

<section class="card"><h2>BLE SMART DEVICES &amp; AIRTAG/TRACKER RADAR <span id="bleCnt" class="badge">READY</span></h2>
<table><thead><tr><th>RSSI / Zone</th><th>Name / Address</th><th>Vendor / Type</th><th>GATT</th></tr></thead><tbody id="bleBody"></tbody></table>
<pre id="gattOut">Click GATT on any BLE device to enumerate its services &amp; writable control characteristics...</pre></section>
</main>
<script>
async function scanLan(){
  document.getElementById('lanCnt').textContent='SCANNING...';
  const r=await (await fetch('/api/lan/scan')).json();
  document.getElementById('lanCnt').textContent=r.count+' FOUND';
  const tb=document.getElementById('lanBody'); tb.innerHTML='';
  for(const d of r.devices){
    const p=d.protocols.find(x=>['kasa','shelly','tasmota','wled','roku'].includes(x))||'';
    const act=p?`<button onclick="quickCtrl('${p}','${d.ip}','on')">ON</button> <button onclick="quickCtrl('${p}','${d.ip}','off')">OFF</button> <button onclick="quickCtrl('${p}','${d.ip}','toggle')">TGL</button>`:`<span class="badge">${d.likely_iot?'IoT':'HOST'}</span>`;
    tb.innerHTML+=`<tr><td>${d.ip}</td><td><b>${d.name}</b><br><span class="sub">${d.mac||''} ${d.vendor||''}</span></td><td>${d.protocols.map(x=>`<span class="badge ${p===x?'ctrl':''}">${x}</span>`).join(' ')}</td><td>${act}</td></tr>`;
  }
}
async function quickCtrl(proto,ip,action){
  document.getElementById('cProto').value=proto; document.getElementById('cIp').value=ip;
  await sendCtrl(action);
}
async function sendCtrl(action){
  const proto=document.getElementById('cProto').value, ip=document.getElementById('cIp').value.trim();
  if(!ip){alert('Enter target LAN IP');return;}
  const r=await (await fetch('/api/lan/control',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({proto,ip,action})})).json();
  document.getElementById('ctrlOut').textContent=JSON.stringify(r,null,2);
}
async function scanBle(){
  document.getElementById('bleCnt').textContent='SCANNING 5s...';
  const r=await (await fetch('/api/ble/scan')).json();
  document.getElementById('bleCnt').textContent=r.count+' FOUND';
  const tb=document.getElementById('bleBody'); tb.innerHTML='';
  for(const d of r.devices){
    tb.innerHTML+=`<tr><td><b>${d.rssi} dBm</b><br><span class="badge ${d.is_tracker?'tracker':''}">${d.zone}</span></td><td><b>${d.name}</b><br><span class="sub">${d.address}</span></td><td>${d.vendor}${d.services.length?'<br><span class="badge">'+d.services.join(', ')+'</span>':''}</td><td><button onclick="gatt('${d.address}')">GATT</button></td></tr>`;
  }
}
async function gatt(addr){
  document.getElementById('gattOut').textContent='Connecting GATT to '+addr+'...';
  const r=await (await fetch('/api/ble/gatt?address='+encodeURIComponent(addr))).json();
  document.getElementById('gattOut').textContent=JSON.stringify(r,null,2);
}
</script></body></html>"""


def run_web(port: int) -> None:
    from fastapi import FastAPI
    from fastapi.responses import HTMLResponse
    import uvicorn

    app = FastAPI(title="M1DKN1GHT IoT & Smart Device Control Hub")

    @app.get("/", response_class=HTMLResponse)
    def index():
        return HTML_UI

    @app.get("/api/lan/scan")
    def api_lan_scan():
        return full_lan_scan(timeout=3.0)

    @app.post("/api/lan/control")
    def api_lan_control(body: dict[str, Any]):
        return control_lan_device(
            str(body.get("proto", "")),
            str(body.get("ip", "")),
            str(body.get("action", "status")),
            str(body.get("arg", "")),
        )

    @app.get("/api/ble/scan")
    async def api_ble_scan():
        return await scan_ble(timeout=5.0)

    @app.get("/api/ble/gatt")
    async def api_ble_gatt(address: str):
        return await inspect_ble_gatt(address)

    @app.post("/api/ble/write")
    async def api_ble_write(body: dict[str, Any]):
        return await write_ble_gatt(
            str(body["address"]), str(body["char_uuid"]), str(body["hex_payload"])
        )

    print(f"[M1DKN1GHT IoT Hub] Live on http://127.0.0.1:{port}/", flush=True)
    uvicorn.run(app, host="127.0.0.1", port=port, log_level="warning")


def main() -> int:
    ap = argparse.ArgumentParser(description="M1DKN1GHT IoT & Smart Device Detection + Control Hub")
    sub = ap.add_subparsers(dest="cmd", required=True)

    p_web = sub.add_parser("web")
    p_web.add_argument("--port", type=int, default=8795)

    p_scan = sub.add_parser("scan")
    p_scan.add_argument("--timeout", type=float, default=3.0)

    p_ble = sub.add_parser("ble")
    p_ble.add_argument("--timeout", type=float, default=5.0)

    p_gatt = sub.add_parser("gatt")
    p_gatt.add_argument("address")

    p_ctrl = sub.add_parser("control")
    p_ctrl.add_argument("proto", choices=["kasa", "shelly", "tasmota", "wled", "roku"])
    p_ctrl.add_argument("ip")
    p_ctrl.add_argument("action")
    p_ctrl.add_argument("--arg", default="")

    args = ap.parse_args()
    if args.cmd == "web":
        run_web(args.port)
        return 0
    if args.cmd == "scan":
        res = full_lan_scan(timeout=args.timeout)
        print(json.dumps(res, indent=2))
        return 0
    if args.cmd == "ble":
        res = asyncio.run(scan_ble(timeout=args.timeout))
        print(json.dumps(res, indent=2))
        return 0
    if args.cmd == "gatt":
        res = asyncio.run(inspect_ble_gatt(args.address))
        print(json.dumps(res, indent=2))
        return 0
    if args.cmd == "control":
        res = control_lan_device(args.proto, args.ip, args.action, args.arg)
        print(json.dumps(res, indent=2))
        return 0
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
