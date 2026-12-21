<p align="center">
  <img src="docs/hornet1/hornet1_emblem.png" alt="HORNET-1 Tactical RF" width="240"/>
</p>

<h1 align="center">HORNET-1 (`v1.3.0`) — Tactical Open-Source RF Tricorder Firmware</h1>

<p align="center">
  <b>130 Tactical RF Apps · Plain-English 0–100% UI · Nearby Device Identifier &amp; TPMS/BLE/APRS GPS Sensor Map · 1-Tap Privacy Sweep · FAA Drone Remote ID · RollJam Car-Jammer Alarm · RFID/NFC Scope · 38-Ch Wi-Fi Cam Finder · 44-Proto IoT &amp; AirTag Decoder · 50-State Emergency Suite · Hardware Fail-Closed [SAFE] Interlock</b><br/>
  Built on <a href="https://github.com/portapack-mayhem/mayhem-firmware">PortaPack Mayhem</a> (GPLv2) for HackRF One (R9) / PortaPack H1 / H2.
</p>

---

## Verified Real Hardware Screenshots (`HackRF R9 + PortaPack H1`)

| Boot Splash | Tactical Home (6×2 Grid + `Missions` + `Quick Guide`) | `RFID / NFC` (0–100% Live Scope) | `RFID / NFC` On-Device Badge Maker |
|:---:|:---:|:---:|:---:|
| ![Splash](docs/hornet1/screen_splash.png) | ![Home](docs/hornet1/screen_home_v12.png) | ![RFID Scope](docs/hornet1/screen_rfid_scan.png) | ![RFID Badge](docs/hornet1/screen_rfid_badge.png) |

| `Wi-Fi / Cams` Hidden Cam Finder | `IoT / AirTag` 44-Proto Decoder | `GPS Live` Moving Map + APRS | 50-State Emergency + Visual SOS |
|:---:|:---:|:---:|:---:|
| ![WiFi Hunt](docs/hornet1/screen_wifi_hunt.png) | ![IoT Ops](docs/hornet1/screen_iot_remotes.png) | ![GPS Live](docs/hornet1/screen_gps_live.png) | ![Emergency](docs/hornet1/screen_emergency.png) |

---

## What Makes HORNET-1 Different from Stock Mayhem

Stock PortaPack Mayhem assumes you already memorize 120+ RF acronyms, negative decibel scales, and which nested menu holds each tool. **HORNET-1** turns your HackRF + PortaPack into a **plain-English, mission-first pocket RF instrument**:

- **1-Tap `Missions` Hub Right on `HOME`:** Instant plain-English launch for `Threat Sweep`, `Sensor Map`, `Drone Watch`, `Auto Guard`, `RFID / NFC`, `Wi-Fi / Cams`, `IoT / AirTag`, `Analog CCTV`, `Bug Sweep`, `Live GPS`, `Air Radar`, `Ship Radar`, `BLE Radar`, `Emergency`, `WX Alerts`, and `2-Way Radio`.
- **Built-In 4-Page `Quick Guide` on `HOME`:** On-device cheat sheet explaining `0–100%` signal strength, exact telescopic antenna lengths, finding hidden cameras/AirTags/RFID pads, and `[SAFE]` legal rules — plus dedicated **`HELP`** tabs inside apps.
- **NEW `Sensor Map` (`v1.3.0`):** Passive nearby device identifier & live GPS map tracker. Identifies surrounding BLE devices in plain English (`IPHONE`, `AIRTAG`, `AIRPOD`, `SAMSNG`, `SMRTAG`, `WIN-PC`, `MAC/PC`, `AMAZON`, `TESLA`, `META`, `CAMERA`, `DRONE!`, `TILE!`, `FLIPPR`, `ESP32`, `WATCH`, `SMRTV`, `LOCK`), captures passing **TPMS tire sensors (`315 / 433.92 MHz` — make, ID, PSI, °F)** and **APRS (`144.39 MHz`)**, pins captures onto the live moving `GeoMap`, logs `/LOGS/SENSOR_MAP.CSV`, and raises **`!! FOLLOWING YOU !!`** if the same tire sensor or BLE tracker stays with your GPS route for >150 m.
- **NEW `Threat Sweep` (`v1.3.0`):** Automated 20-second 3-stage hotel/Airbnb/car counter-surveillance sweep (BLE AirTag/Tile/SmartTag trackers -> 2.4 GHz streaming Wi-Fi cameras -> 315–1200 MHz covert RF bugs) producing a `0–100` Risk Score + plain-English verdict + `/LOGS/SWEEP_*.TXT` report.
- **NEW `Drone Watch` (`v1.3.0`):** Live **FAA Remote ID (`BLE 0xFFFA` OpenDroneID UUID)** serial decoder + 3-band drone link activity (`915 MHz` ELRS/Crossfire, `2.4 GHz` DJI/RC, `5.8 GHz` FPV/OcuSync).
- **NEW `Auto Guard` (`v1.3.0`):** Parking-lot **RollJam / Keyfob-Jammer Detector** monitoring `315.0 MHz` (US vehicles) & `433.92 MHz` (EU/aftermarket) — distinguishes short keyfob presses from malicious continuous jamming carriers (`!! ROLLJAM / JAMMER DETECTED !!`).
- **`RFID / NFC` (`rfid_ops`):** 12-band RFID/NFC/Toll scope (`13.56 MHz` NFC, `±848 kHz` ISO 14443 tag subcarriers, `902–928 MHz` US UHF Gen2, `E-ZPass`, `SunPass/FasTrak`, `125 kHz` LF harmonic + audio ticks) + on-device **HID 26-bit Wiegand / EM4100 / MIFARE NFC UID Calculator** exporting `.RFID`/`.NFC` files to SD.
- **`Wi-Fi / Cams` (`wifi_audit`):** All 38 US channels (`2.4G`, `5G-L`, `5G-H`) with `FIND` (hidden Wi-Fi camera stream classifier + expanding target reticle + Geiger audio), `SCAN` (thermal heat-map + Strongest/Best Free channel), `ALRM` (jammer/flood watchdog), and `HELP`.
- **`IoT / AirTag` (`iot_ops`):** Real 44-protocol Sub-GHz smart-home decoder (`PSGD`) showing `FIXED CODE` vs `ROLLING CODE` + Flipper `.SUB` export + `[ARMED]`-gated OOK replay, plus `AIRTAGS` BLE tracker decoder with plain `CLOS / ROOM / FAR` distance labels.
- **50-State Emergency Suite:** `Emergency` (32 nationwide NOAA/Aviation/Marine/SAR/FRS/GMRS/MURS/CB/Ham channels + zero-TX visual Morse SOS), `SAME Alert` (county EAS/NWS alerts), `EmgComms` (grid-down voice + APRS text), `GeoTune` (50 states / 150 counties).
- **Unified HORNET-1 Design System:** Matte Obsidian `#0A0A0C` + Burning Amber `#E88000` + Strike Gold `#FFC000` across the entire OS, dual 15 FPS animated lightbars, custom pixel Hornet titlebar, and unified radar/sweep themes.
- **Hardware Fail-Closed `[SAFE]` & Expanded `BandGuard`:** Always boots `DISARMED` (`[SAFE]`). Even if explicitly armed for lab/ISM testing, `BandGuard` hard-blocks Aviation (`108–137 MHz`), Police/Fire/EMS/NIFOG, Marine Ch 16 & NOAA WX, Military Guard, EPIRB (`406 MHz`), 700/800 MHz P25/FirstNet/Cellular, ADS-B (`960–1215 MHz`), and GPS (`1215–1610 MHz`).

---

## Quick Install (Prebuilt Binaries)

1. Download **`HORNET1_OCI.ppfw.tar`** and **`HORNET1_SPLASH.BMP`** from the latest [GitHub Release](https://github.com/SirrrBryyannn37/HORNET-1/releases/latest) (verify with `SHA256SUMS.txt`).
2. Copy `HORNET1_OCI.ppfw.tar` -> `/FIRMWARE/HORNET1_OCI.ppfw.tar` and `HORNET1_SPLASH.BMP` -> `/splash.bmp` on your PortaPack microSD card.
3. On your PortaPack: **`Utilities -> Flash Utility -> FIRMWARE -> HORNET1_OCI.ppfw.tar`** (or via USB serial: `flash FIRMWARE/HORNET1_OCI.ppfw.tar` — no leading slash).
4. Read the complete plain-English manual in **[FIELD_GUIDE.md](FIELD_GUIDE.md)** (or tap **`Quick Guide`** right on `HOME`).

---

## Legal & License
- **License:** GNU General Public License v2.0 (GPLv2) — inherits full upstream PortaPack Mayhem & HackRF open-source attribution.
- **Compliance:** Passive RF reception (`[SAFE]` default mode) is legal in the United States. Never transmit on licensed, aviation, marine, public-safety, cellular, or GPS bands. Always obey FCC regulations.
