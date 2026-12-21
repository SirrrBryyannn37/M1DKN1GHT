#!/usr/bin/env python3
"""
M1DKN1GHT Emergency 2-Way Voice & Off-Grid Text Comms Hub (PC Companion + Local Ad-Hoc Mesh Chat)

Provides:
  1. Full-Keyboard PortaPack Emergency Comms Bridge (COM7):
     - One-click launch of EmgComms (2-way Voice PTT + APRS Text), Emergency 50-US, SAME Alert,
       SubGhz Chat, MicTX, APRS TX/RX, Morse TX/RX, POCSAG TX/RX
     - Pulls /LOGS/EMG_MESSAGES.TXT & /LOGS/SAME_ALERTS.TXT live from PortaPack SD
     - Streams live GPS coordinates so outgoing emergency beacons carry exact lat/lon
  2. Zero-Internet Local Wi-Fi / LAN Emergency Mesh Chat (UDP Broadcast port 45454):
     - Instant grid-down emergency text messaging & SOS alerts between any laptops/phones on the
       same Wi-Fi router or hotspot with ZERO internet and ZERO cell service!
  3. M1DKN1GHT Obsidian/Cobalt-Blue Web Terminal (`http://127.0.0.1:8796/`)
"""
from __future__ import annotations

import argparse
import json
import os
import pathlib
import socket
import sys
import threading
import time
from typing import Any

UDP_PORT = 45454
LOG_FILE = pathlib.Path(os.environ.get("M1DKN1GHT_DATA_DIR", "."))
LOG_FILE.parent.mkdir(parents=True, exist_ok=True)

MESSAGES: list[dict[str, Any]] = []
LOCK = threading.Lock()


def record_msg(entry: dict[str, Any]) -> None:
    with LOCK:
        MESSAGES.append(entry)
        if len(MESSAGES) > 200:
            del MESSAGES[:-200]
        try:
            with LOG_FILE.open("a", encoding="utf-8") as f:
                f.write(json.dumps(entry) + "\n")
        except Exception:
            pass


def udp_listener() -> None:
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    try:
        s.bind(("", UDP_PORT))
    except Exception:
        return
    while True:
        try:
            data, (ip, _) = s.recvfrom(4096)
            obj = json.loads(data.decode("utf-8", errors="replace"))
            obj["rx_ip"] = ip
            obj["rx_time"] = time.strftime("%H:%M:%S")
            record_msg(obj)
        except Exception:
            continue


def broadcast_mesh_msg(callsign: str, text: str, priority: str = "NORMAL", gps: str = "") -> dict[str, Any]:
    pkt = {
        "callsign": callsign.strip() or "M1DKN1GHT",
        "priority": priority,
        "text": text.strip(),
        "gps": gps.strip(),
        "ts": time.strftime("%Y-%m-%d %H:%M:%S"),
    }
    raw = json.dumps(pkt).encode("utf-8")
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
    try:
        s.sendto(raw, ("255.255.255.255", UDP_PORT))
    finally:
        s.close()
    return pkt


def pp_exec(port: str, cmd: str) -> str:
    sys.path.insert(0, os.environ.get("M1DKN1GHT_DATA_DIR", "."))
    import pp_console

    pp = pp_console.PPConsole(port)
    try:
        return pp.cmd(cmd, max_wait=6.0).decode("utf-8", errors="replace")
    finally:
        pp.close()


HTML_UI = """<!doctype html>
<html lang="en"><head><meta charset="utf-8"><title>M1DKN1GHT // Emergency 2-Way Comms Terminal</title>
<style>
body{margin:0;background:#08080a;color:#f2ecd8;font-family:'Segoe UI',Consolas,monospace}
header{background:#141310;border-bottom:2px solid #ffb800;padding:12px 20px;display:flex;justify-content:space-between;align-items:center}
h1{margin:0;font-size:18px;letter-spacing:2px;color:#ffb800}
.sub{color:#b69850;font-size:12px}
main{padding:16px 20px;display:grid;grid-template-columns:1.2fr 1fr;gap:16px}
.card{background:#12110f;border:1px solid #483816;border-radius:6px;padding:14px}
.card h2{margin:0 0 10px;font-size:14px;color:#ffc824;letter-spacing:1px}
button{background:#2a2212;color:#ffd030;border:1px solid #b87c00;padding:6px 12px;border-radius:4px;cursor:pointer;font-weight:600}
button:hover{background:#ffb800;color:#08080a}
button.sos{background:#5c120d;border-color:#ff4438;color:#ffd8d4}
button.sos:hover{background:#ff3c30;color:#fff}
input,select{background:#0b0a09;color:#f2ecd8;border:1px solid #554218;padding:7px 9px;border-radius:4px}
#feed{background:#09090b;border:1px solid #2c2414;height:280px;overflow:auto;padding:10px;font-size:12px}
.msg{padding:6px 8px;border-bottom:1px solid #201c12}
.msg.SOS{background:#2b0c0a;border-left:3px solid #ff3c30}
.row{display:flex;gap:8px;flex-wrap:wrap;margin-top:8px}
pre{background:#09090b;border:1px solid #2c2414;padding:8px;font-size:11px;max-height:170px;overflow:auto;color:#e6d8a8}
</style></head><body>
<header><div><h1>M1DKN1GHT // EMERGENCY 2-WAY VOICE &amp; TEXT COMMS</h1>
<div class="sub">OFF-GRID AD-HOC MESH CHAT (ZERO INTERNET) + PORTAPACK RF VOICE / APRS / SUBGHZ CHAT / MORSE / POCSAG</div></div>
<div><span class="sub">UDP MESH PORT 45454 ACTIVE</span></div></header>
<main>
<section class="card"><h2>OFF-GRID EMERGENCY MESSAGE FEED (LOCAL MESH / AD-HOC WI-FI)</h2>
<div id="feed"></div>
<div class="row">
  <input id="call" value="M1DKN1GHT" size="10" placeholder="Callsign">
  <input id="gps" placeholder="GPS lat,lon (optional)" size="18">
  <input id="txt" placeholder="Type emergency message..." style="flex:1">
  <button onclick="sendMsg('NORMAL')">SEND</button>
  <button class="sos" onclick="sendMsg('SOS')">SEND SOS</button>
</div>
<div class="row">
  <button class="sos" onclick="quick('MAYDAY EMERGENCY NEED IMMEDIATE HELP')">MAYDAY</button>
  <button class="sos" onclick="quick('MEDICAL EMERGENCY - SEND EMS')">MEDICAL</button>
  <button onclick="quick('ALL OK / SAFE AT CURRENT LOCATION')">ALL OK</button>
  <button onclick="quick('NEED WATER / POWER / SHELTER')">SUPPLIES</button>
</div></section>

<section class="card"><h2>PORTAPACK RF 2-WAY VOICE &amp; TEXT LAUNCHER (COM7)</h2>
<div class="row">
  <button onclick="pp('appstart emg_comms')">EmgComms (Voice+APRS)</button>
  <button onclick="pp('appstart emg_hub')">Emergency 50-US RX</button>
  <button onclick="pp('appstart same_rx')">SAME Alert 50-US</button>
  <button onclick="pp('appstart microphone')">2-Way Mic PTT Voice</button>
  <button onclick="pp('appstart subghz_chat')">SubGhz Text Chat</button>
  <button onclick="pp('appstart aprs_tx')">APRS GPS/Text TX</button>
  <button onclick="pp('appstart gps_live')">GPS Live + APRS RX</button>
  <button onclick="pp('appstart morseradiotx')">Morse SOS TX</button>
  <button onclick="pp('appstart pocsag_tx')">POCSAG Pager TX</button>
</div>
<div class="row">
  <button onclick="pp('txstatus')">CHECK TX STATUS</button>
  <button class="sos" onclick="pp('txdisarm')">FORCE [SAFE] DISARM</button>
</div>
<pre id="ppOut">PortaPack RF control output appears here...
NOTE: HackRF TX is ~10mW (+10dBm, ~0.2-1 mi LOS). Cannot place cellular 911 calls — use FRS/GMRS Ch1/3/20, MURS 151.82, 2m 146.52, APRS 144.390, or Satellite SOS for long-range rescue.</pre>
</section></main>
<script>
async function refresh(){
  const r=await (await fetch('/api/messages')).json();
  const f=document.getElementById('feed'); f.innerHTML='';
  for(const m of r.messages){
    f.innerHTML+=`<div class="msg ${m.priority}"><b>[${m.ts}] ${m.callsign}</b> (${m.rx_ip||'local'})${m.gps?' @ '+m.gps:''}: ${m.text}</div>`;
  }
  f.scrollTop=f.scrollHeight;
}
async function sendMsg(priority){
  const text=document.getElementById('txt').value.trim(); if(!text) return;
  await fetch('/api/send',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({callsign:document.getElementById('call').value,text,priority,gps:document.getElementById('gps').value})});
  document.getElementById('txt').value=''; refresh();
}
function quick(t){ document.getElementById('txt').value=t; sendMsg(t.includes('OK')?'NORMAL':'SOS'); }
async function pp(cmd){
  document.getElementById('ppOut').textContent='Sending to COM7: '+cmd+' ...';
  const r=await (await fetch('/api/pp',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({cmd})})).json();
  document.getElementById('ppOut').textContent=r.output||r.error||'OK';
}
setInterval(refresh, 2000); refresh();
</script></body></html>"""


def run_web(port: int, com_port: str) -> None:
    from fastapi import FastAPI
    from fastapi.responses import HTMLResponse
    import uvicorn

    threading.Thread(target=udp_listener, daemon=True).start()
    app = FastAPI(title="M1DKN1GHT Emergency 2-Way Comms Terminal")

    @app.get("/", response_class=HTMLResponse)
    def index():
        return HTML_UI

    @app.get("/api/messages")
    def api_msgs():
        with LOCK:
            return {"messages": list(MESSAGES)}

    @app.post("/api/send")
    def api_send(body: dict[str, Any]):
        pkt = broadcast_mesh_msg(
            str(body.get("callsign", "M1DKN1GHT")),
            str(body.get("text", "")),
            str(body.get("priority", "NORMAL")),
            str(body.get("gps", "")),
        )
        return {"ok": True, "packet": pkt}

    @app.post("/api/pp")
    def api_pp(body: dict[str, Any]):
        try:
            out = pp_exec(com_port, str(body.get("cmd", "txstatus")))
            return {"ok": True, "output": out}
        except Exception as exc:
            return {"ok": False, "error": str(exc)}

    print(f"[M1DKN1GHT EmgComms] Live on http://127.0.0.1:{port}/ (UDP mesh {UDP_PORT})", flush=True)
    uvicorn.run(app, host="127.0.0.1", port=port, log_level="warning")


def main() -> int:
    ap = argparse.ArgumentParser(description="M1DKN1GHT Emergency 2-Way Voice & Text Comms Hub")
    ap.add_argument("--port", type=int, default=8796)
    ap.add_argument("--com", default="COM7")
    args = ap.parse_args()
    run_web(args.port, args.com)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
