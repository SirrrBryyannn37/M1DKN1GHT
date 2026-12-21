<p align="center">
  <img src="docs/m1dkn1ght/m1dkn1ght_emblem.png" alt="M1DKN1GHT Cobalt Tactical RF Suite" width="240"/>
</p>

<h1 align="center">M1DKN1GHT (`v1.8.1`) — Cobalt Blue Tactical Open-Source RF &amp; Counter-Surveillance Suite</h1>

<p align="center">
  <b>147 Tactical RF Apps · Stingray / 2G IMSI-Catcher &amp; GPS Spoof Defense · Anti-Tail BLE + Car TPMS Convoy Guard · Zero-Crash Hot/Cold RF Geiger Locator · 24/7 Room/Car RF Sentinel · TSCM Bug &amp; Hidden-Cam Sweep · FAA Drone Remote ID · RollJam Detector · Wardrive BLE + HD Street GPS Map · Cross-Session Forensic Evidence Analyzer · Hardware Fail-Closed [SAFE] BandGuard</b><br/>
  Built on <a href="https://github.com/portapack-mayhem/mayhem-firmware">PortaPack Mayhem</a> (GPLv2) for HackRF One (R9) / PortaPack H1 / H2 / H4M.
</p>

---

## Verified Real Hardware Screenshots (`HackRF One + PortaPack`)

| Boot Splash | Cobalt Tactical `HOME` | 1-Tap `Missions` (`[L]` / `[NL]`) | `Cell/GNSS` Stingray &amp; GPS Defense |
|:---:|:---:|:---:|:---:|
| ![Splash](docs/m1dkn1ght/m1dkn1ght_boot_live.png) | ![Home](docs/m1dkn1ght/m1dkn1ght_home.png) | ![Missions](docs/m1dkn1ght/m1dkn1ght_missions.png) | ![Cell/GNSS](docs/m1dkn1ght/m1dkn1ght_cell_watch.png) |

| `ConvoyTail` Anti-Tail Guard | `RF Geiger` Hot/Cold Locator | `Spec Watch` 24/7 Sentinel | `Wardrive BLE` Deep Recon |
|:---:|:---:|:---:|:---:|
| ![ConvoyTail](docs/m1dkn1ght/m1dkn1ght_convoy_tail.png) | ![RF Geiger](docs/m1dkn1ght/m1dkn1ght_rf_geiger.png) | ![Spec Watch](docs/m1dkn1ght/m1dkn1ght_spec_watch.png) | ![Wardrive BLE](docs/m1dkn1ght/m1dkn1ght_wardrive.png) |

---

## What Makes M1DKN1GHT Different from Stock Mayhem

Stock PortaPack Mayhem assumes you memorize 120+ RF acronyms, raw negative decibel scales, and deeply nested menus. **M1DKN1GHT** transforms HackRF + PortaPack into a **plain-English, mission-first Cobalt Blue personal counter-surveillance &amp; RF engineering instrument**:

### Personal Protection &amp; Counter-Surveillance Suite (`[L]` 100% Passive Listen-Only)
- **`Cell/GNSS` (`cell_watch`) — Stingray / IMSI-Catcher &amp; GPS Spoof Defense:** Real 2 MHz FFT narrowband 2G/GSM-850 (`880 MHz`) &amp; PCS-1900 (`1960 MHz`) Peak-to-Average Ratio (PAR) anomaly monitor across US cellular bands (`B12 739M`, `B13 751M`, `2G 880M`, `PCS 1960M`, `AWS 2135M`, `5G 2595M`) + **GPS L1 (`1575.42 MHz`) &amp; GLONASS (`1602 MHz`)** terrestrial spoofing/jamming detector. Supports persistent neighborhood baseline saving, CSV+GPS logging (`/LOGS/CELL_GNSS.CSV`), and **1-tap `[HUNT]` -> `RF Geiger`** handoff.
- **`ConvoyTail` (`convoy_watch`) — Standalone Anti-Tail BLE + Car TPMS Guard:** Tracks nearby **AirTags, Tiles, SmartTags, Flippers, phones, and passing car TPMS tire sensors (`315 / 433.92 MHz`)** simultaneously. Includes calibrated `-dBm` proximity, persistent **`[MINE]`** own-device whitelist (`/SETTINGS/MY_DEVICES.TXT`), GPS-free multi-stop **`[LEG+]`** tail detection AND GPS `>150 m` follow alarms, `/LOGS/CONVOY_TAIL.CSV` logging, and **zero-crash 1-tap `[HUNT]` -> `RF Geiger`** target lock.
- **`RF Geiger` (`rf_geiger`) — Hot/Cold Physical Bug, AirTag &amp; Tracker Pinpointer:** Sonar bullseye (`COLD -> WARM -> HOT! -> FOUND!`), `HOTTER ^ / COLDER v` directional trend, 3-step **`FAR / MED / CLS`** close-range attenuator so you can walk right down to inches away without saturating the receiver, `10 MHz–5.9 GHz` RF hunt + **Single-MAC BLE Lock-On**, optional audio clicks, and 1-tap GPS pin (`/LOGS/GEIGER_FINDS.CSV`).
- **`Spec Watch` (`spec_watch`) — 24/7 Room / Car / Hotel RF Sentinel:** Auto-learns your ambient 6-band baseline (`315M`, `433.9M`, `915M`, `1.28G`, `2.44G`, `5.80G`), watches unattended 24/7, flashes crimson on new transmissions, logs `/LOGS/SENTINEL.CSV`, and supports **1-tap `[HUNT]` -> `RF Geiger`**.
- **`BugSweep TSCM` (`bug_sweep`) — 7-Profile Hidden Bug, Camera &amp; Cellular Tracker Sweep:** Sweeps `ALL BUGS`, `HIDDEN CAMS`, `GPS TRACKER` (hidden cellular car tracker uplinks!), `AUDIO BUGS`, `AIRTAG/BLE`, `SUB-GHZ`, and **`STINGRAY/CELL`** with baseline calibration, `/LOGS/BUGSWEEP_GPS.CSV`, and **1-tap `[HUNT]` -> `RF Geiger`**.
- **`Drone Watch` (`drone_watch`) — FAA Remote ID + 3-Band Drone Link Radar:** Decodes real ASTM F3411 **OpenDroneID (`BLE 0xFFFA`)** serials with calibrated `-dBm` proximity, monitors `915M ELRS / 2.4G DJI / 5.8G FPV`, logs GPS-stamped `/LOGS/DRONE_WATCH.CSV`, and hands off straight to **`RF Geiger`** via **`[HUNT]`**.
- **`RF Sentry` (`rf_sentry`) — Single-Frequency RF Tripwire:** Dedicated burst-timeline tripwire with quick presets for `315M`, `433.92M`, **`836M Cell Car-Tracker UL`**, **`880M 2G Stingray`**, `915M`, `1280M Video`, **`1575.4M GPS L1`**, `2437M`, and `5800M` + **`[HUNT]` -> `RF Geiger`**.
- **`Threat Sweep` (`threat_sweep`) &amp; `OpsecGuard` (`opsec_guard`):** 1-tap automated hotel/car privacy sweeps producing a `0–100` Risk Score and plain-English verdict.
- **`Auto Guard` (`auto_guard`):** Parking-lot **RollJam / Keyfob-Jammer** alarm (`315 / 433.92 MHz`) + authorized bench copy/replay.
- **`Wi-Fi / Cams` (`wifi_audit`) &amp; `Analog CCTV` (`cam_vision`):** All 38 US Wi-Fi channels (`2.4G / 5G-L / 5G-H`) with Cobalt Blue thermal waterfall + hidden Wi-Fi camera finder, plus 48 wireless analog CCTV/FPV video channels.
- **`Wardrive BLE` (`wardrive_hud`) &amp; `Sensor Map` (`sensor_map`):** Deep BLE metadata (Full 6-byte MAC, Address Type, Manufacturer CID, Security Posture, PDU, UUID, calibrated `-dBm`, Peak-RSSI GPS) + HD Street-Level `/OSM/` GeoMap.
- **`50-State Emergency Suite`:** `Auto State` (50-state auto-config), `Emergency` (`emg_hub`), `SAME Alert` (`same_rx`), `EmgComms` (`emg_comms`), `GPS Live` (`gps_live`), `Signal ID` (`signal_id`), `Voice Scan` (`voice_scan`).

### Authorized Bench TX &amp; 2-Way RTX Suite (`[NL]` — Always Boots `[SAFE]` + `BandGuard`)
- **`ALL 147 RF Hub` (`tx_vault`):** 1-tap 12-tab launcher for every RX, TX, and RTX app with live `[SAFE]` / `[ARM?]` control.
- **`TX Forge` (`tx_forge`)**, **`SigFinger RTX` (`rf_finger`)**, **`IoT Matrix RTX` (`smart_audit`)**, **`AutoSnatch RTX` (`auto_snatch`)**, **`RFID Copy RTX` (`rfid_ops`)**, **`BLE Lab` (`ble_lab`)**, **`SubG / Pkt / FSK RTX`**, **`Bench TRX`**, **`Panic Wipe` (`panic_wipe`)**.
- **Hardware Fail-Closed `[SAFE]` &amp; `BandGuard`:** Always boots **`DISARMED`** (`rf_amp: off`, `TX: 0`). Even when explicitly armed for bench/ISM/Faraday testing, **`BandGuard`** hard-blocks Aviation (`108–137 MHz`), Police/Fire/EMS/NIFOG, Marine Ch 16 &amp; NOAA WX, Military Guard, EPIRB (`406 MHz`), 700/800 MHz P25/FirstNet/Cellular, ADS-B (`960–1215 MHz`), and GPS (`1215–1610 MHz`).

### Portable Companion Suite (`m1dkn1ght_companion/`) &amp; SD Presets (`m1dkn1ght_sd_presets/`)
- **`counter_surv_analyzer.py` (NEW in `v1.8.1`):** Cross-session forensic evidence correlator that ingests all PortaPack `/LOGS/*.CSV` files across multiple days/drives (solving handheld RAM reset on reboot), excludes your own devices (`MY_DEVICES.TXT`), flags persistent followers &amp; Stingray/GPS anomalies, and exports a **Cobalt Blue HTML Forensic Report + Google Earth `.KML` Map + SHA-256 Evidence Manifest** (plus `--learn-home` automatic own-device whitelist generator).
- **Counter-Surveillance SD Preset Pack (`m1dkn1ght_sd_presets/`):** Includes Cobalt Blue `WATERFALLS/M1DKN1GHT.TXT`, `FREQMAN/STINGRAY_CELL_GNSS.TXT`, `FREQMAN/COUNTER_SURV_BUGS.TXT`, `FREQMAN/DRONE_FPV_SURV.TXT`, `HOPPER/STINGRAY_WATCH.PHOP`, `HOPPER/BUG_SWEEP.PHOP`, `HOPPER/DRONE_WATCH.PHOP`, and wideband `LOOKINGGLASS/PRESETS.TXT`.

---

## Quick Install (Prebuilt Binaries)

1. Download **`M1DKN1GHT_v1.8.1_OCI.ppfw.tar`** and **`M1DKN1GHT_SPLASH.BMP`** from the latest [GitHub Release](https://github.com/SirrrBryyannn37/M1DKN1GHT/releases/latest) (verify with `SHA256SUMS.txt`).
2. Copy `M1DKN1GHT_v1.8.1_OCI.ppfw.tar` -> `/FIRMWARE/M1DKN1GHT_v181_OCI.ppfw.tar` and `M1DKN1GHT_SPLASH.BMP` -> `/SPLASH/SPLASH.BMP` on your PortaPack microSD card.
3. Optional: copy `m1dkn1ght_sd_presets/*` into your SD card root (`/FREQMAN`, `/HOPPER`, `/LOOKINGGLASS`, `/WATERFALLS`, `/SSID`, `/SUBGHZ`).
4. On your PortaPack: **`Utilities -> Flash Utility -> FIRMWARE -> M1DKN1GHT_v181_OCI.ppfw.tar`** (or via USB serial: `flash FIRMWARE/M1DKN1GHT_v181_OCI.ppfw.tar` — no leading slash).
5. Read the complete plain-English operator manual &amp; Stingray Defense Playbook in **[FIELD_GUIDE.md](FIELD_GUIDE.md)** (or tap **`Quick Guide`** right on `HOME`).

---

## Legal &amp; License
- **License:** GNU General Public License v2.0 (GPLv2) — inherits full upstream PortaPack Mayhem &amp; HackRF open-source attribution.
- **Compliance:** Passive RF reception (`[SAFE]` default mode) is legal nationwide in the United States. Never transmit on licensed, aviation, marine, public-safety, cellular, or GPS bands. Always obey FCC regulations.
