# M1DKN1GHT (`v1.8.1`) — Cobalt Blue Operator Field Guide &amp; Counter-Surveillance Playbook

> **Built-In On-Device Help:** Tap **`Quick Guide`** (top-right of **`HOME`**) anytime for the 4-page cheat sheet, or tap **`Missions`** for plain-English 1-tap launching across `[L]` Legal Passive and `[NL]` Bench RTX tools.
> **Fail-Closed Safety:** Your PortaPack **always boots in `[SAFE]` (`DISARMED`)** = 100% passive receive-only (legal in all 50 US states). Active TX requires explicit arming AND stays hard-blocked on Aviation, Police/Fire/EMS, Marine Ch 16, NOAA, Cellular, and GPS by **`BandGuard`**.

---

## 1. The 30-Second Quick-Read Cheat Sheet

### Plain-English Signal Strength (`%` and `-dBm`)
| Bar `%` | Calibrated `-dBm` | Real-World Distance |
|---|---|---|
| **`0–25%`** | `-98` to `-78 dBm` | Empty air / distant noise floor |
| **`25–55%`** | `-78` to `-65 dBm` | Neighbor / outside / street level |
| **`55–80%`** | `-65` to `-50 dBm` | **Same room or adjacent vehicle** |
| **`80–100%`** | `-50` to `-28 dBm` | **Inches away — right next to your antenna!** |

### Telescopic Whip Antenna Lengths
- **Fully Extended (Longest):** `13.56M NFC`, NOAA Weather (`162M`), Air Traffic, Marine AIS, `144.39M APRS`, MURS/CB.
- **Half Extended (~6 inches):** Car Keyfobs, Garages, Vehicle TPMS Tires (`315 / 433.92 MHz`), FRS/GMRS (`462 MHz`).
- **Short (~3 inches):** Cellular / Stingray (`700–894 MHz`), LoRa/Meshtastic (`906.875 MHz`), Z-Wave (`908.42 MHz`), ADS-B (`1090 MHz`).
- **Shortest (1–2" stub):** GPS L1 (`1575.42 MHz`), Cellular PCS/AWS (`1900–2150 MHz`), Wi-Fi (`2.4 / 5 GHz`), Bluetooth / AirTags, Drones (`2.4 / 5.8 GHz`), Hidden Cameras.

---

## 2. Counter-Surveillance &amp; Stingray Defense Playbook

### Playbook A: Detecting a Neighborhood Stingray / IMSI-Catcher or GPS Spoofer
1. **Baseline Your Normal Neighborhood (`Cell/GNSS` -> `SAVE BASE`):**
   - Open **`[L] Cell/GNSS`** (`cell_watch`) at home during a calm time and let it sweep all 8 bands (`739 LTE`, `751 VZW`, `880 2G!`, `1.9 PCS`, `2.1 AWS`, `2.6 5G`, `GPS L1`, `GLONASS`) for ~20 seconds, then tap **`BASE`** to save your neighborhood baseline to SD.
2. **What Real Stingray Signatures Look Like:**
   - **2G Downgrade Beacon Surge:** US carriers shut down most macro 2G GSM-850 (`869–894 MHz`) towers. A sudden narrowband, high Peak-to-Average Ratio (PAR) carrier appearing on **`880 2G!`** or **`1.9 PCS`** well above your saved baseline is a high-priority IMSI-catcher indicator.
   - **GPS L1 Spoofing / Jamming (`1575.42 MHz`):** Real orbital GPS satellites arrive at `-130 dBm` (below the HackRF noise floor, so `GPS L1` should stay **LOW**). Any strong spike on `GPS L1` or `GLONASS` indicates a nearby terrestrial GPS jammer or spoofer.
   - **Verify with the Drive-Away Test:** Tap **`[HUNT]`** to lock `RF Geiger` on the suspicious frequency, switch attenuator from `FAR -> MED -> CLS`, and walk/drive 2 blocks away. A real macro cell tower changes smoothly over half a mile; a vehicle-mounted or neighbor-operated Stingray drops rapidly within 1–2 blocks and peaks sharply outside a specific house or parked van.
3. **Hardening Your Phone Against Stingrays (Do This Today):**
   - **Android 12+:** `Settings -> Network & Internet -> SIMs -> Allow 2G` -> **TURN OFF** (blocks classic 2G downgrade IMSI-catchers at the baseband modem!). Also disable `Null Ciphers` if available on Android 14+.
   - **iPhone (iOS 16+):** Turn on **Lockdown Mode** (`Settings -> Privacy & Security -> Lockdown Mode`) — Apple explicitly disables 2G cellular fallback in Lockdown Mode.
   - **High-Sensitivity Travel:** Place phones inside a tested **RF Faraday pouch** (verify it actually blocks `880M / 1.9G / 2.4G` using `M1DKN1GHT RF Geiger`!) whenever moving between sensitive locations.
   - **Comms:** Never rely on SMS or standard cellular voice (unencrypted over 2G/downgraded links); use end-to-end encrypted messaging (Signal) over trusted VPN/Wi-Fi.

### Playbook B: Detecting Someone Tailing You or a Planted Tracker on Your Car
1. **Whitelist Your Own Devices First (Zero False Alarms):**
   - At home with your phone, watch, laptop, earbuds, and car keys nearby, open **`[L] ConvoyTail`** (`convoy_watch`), highlight each of your own devices, and tap **`[MINE]`** to save them permanently to `/SETTINGS/MY_DEVICES.TXT`.
   - Or run a 60-second scan and run `python m1dkn1ght_companion/counter_surv_analyzer.py --logs ./LOGS --learn-home ./MY_DEVICES.TXT`, then copy `MY_DEVICES.TXT` to `/SETTINGS/MY_DEVICES.TXT` on SD.
2. **Active Driving Anti-Tail Check (`ConvoyTail`):**
   - Run **`ConvoyTail`** in **`DUAL`** mode (cycles BLE AirTags/Tiles/SmartTags/phones + `315 / 433.92 MHz` Vehicle TPMS tire sensors).
   - **With GPS:** Any non-whitelisted BLE device or car tire ID staying with you for **`>150 meters`** flashes crimson **`!! TAIL ALERT !!`**.
   - **Without GPS (100% Standalone):** Tap **`[LEG+]`** every time you turn onto a new street or make a stop (3+ legs). Any device or tire sensor still present across **3+ distinct stops/legs** triggers **`!! TAIL ALERT !!`** automatically!
3. **Physical Hunt for a Planted Tracker Under Your Car:**
   - **Bluetooth/AirTag Tracker:** Select the flagged target in `ConvoyTail` and tap **`[HUNT]`** -> jumps directly into **`RF Geiger`** locked onto that exact MAC! Step down `FAR -> MED -> CLS` and sweep bumpers, wheel wells, undercarriage, and trunk.
   - **Hidden Cellular GPS Tracker (OBD-II / Magnetic):** Drive to a quiet parking lot, turn off your own phones (or put them in Airplane Mode), open **`[L] BugSweep TSCM`**, select profile **`GPS TRACKER`** (or **`STINGRAY/CELL`**), tap **`CAL BASELINE`**, then walk around your car. Cellular GPS trackers transmit bursty **uplink** packets on `706 / 782 / 826 / 836 / 1720 / 1860 MHz` when the car starts/stops. Tap **`[HUNT]`** to pinpoint it in `RF Geiger`!

### Playbook C: Hotel / Room / Office Bug &amp; Hidden-Camera Sweep
1. **20-Second Quick Check:** Run **`[L] Threat Sweep`** (`threat_sweep`) for automated BLE tracker + 2.4 GHz Wi-Fi camera + Sub-GHz bug scoring.
2. **Deep TSCM Sweep:** Open **`[L] BugSweep TSCM`** -> run **`HIDDEN CAMS`** (`1.08–1.28G`, `2.4G`, `5.8G`) and **`AUDIO BUGS`** (`88–922M`), then tap **`[HUNT]`** on any spike above baseline.
3. **Check Wireless Video Directly:** Open **`[L] Wi-Fi / Cams`** (`wifi_audit`, `FIND` mode) for IP/Wi-Fi spy cams and **`[L] Analog CCTV`** (`cam_vision`) to visually view unencrypted analog `900M / 1.2G / 2.4G / 5.8G` video feeds.
4. **Leave Unattended 24/7 Watch:** Open **`[L] Spec Watch`** (`spec_watch`) or **`[L] RF Sentry`** (`rf_sentry`), lock baseline, and leave it recording bursts to `/LOGS/SENTINEL.CSV` or `/LOGS/RF_SENTRY.TXT`.

### Playbook D: Overhead Surveillance Drones
- Open **`[L] Drone Watch`** (`drone_watch`):
  - **`REMOTE ID`** mode decodes live **FAA OpenDroneID (`BLE 0xFFFA`)** serial numbers with calibrated `-dBm` proximity and GPS logging (`/LOGS/DRONE_WATCH.CSV`).
  - **`RF BANDS`** mode monitors `915M ELRS`, `2.4G DJI/RC`, and `5.8G FPV` video links.
  - Tap **`[HUNT]`** to hand off a detected drone or pilot controller straight into **`RF Geiger`**.

---

## 3. Cross-Session Forensic Evidence Correlation (`m1dkn1ght_companion/counter_surv_analyzer.py`)

Because handheld RAM resets every reboot, periodically pull `/LOGS/` from your PortaPack SD card and run:

```bash
python m1dkn1ght_companion/counter_surv_analyzer.py \
  --logs /path/to/SD/LOGS \
  --whitelist /path/to/SD/SETTINGS/MY_DEVICES.TXT \
  --out ./m1dkn1ght_evidence
```

This generates:
- **`M1DKN1GHT_FORENSIC_REPORT.html`** — Cobalt Blue printable forensic report correlating persistent followers across **multiple days &amp; locations**, plus all Stingray/IMSI, GPS spoof, Sentinel, BugSweep, and Drone anomalies.
- **`M1DKN1GHT_EVIDENCE_MAP.kml`** — Drop straight into Google Earth or ATAK to visualize GPS clusters and follower trails.
- **`EVIDENCE_MANIFEST.json`** — Tamper-evident **SHA-256** cryptographic hash of every raw PortaPack CSV log file ingested.

---

## 4. Complete App Reference (147 Apps)
- **Counter-Surveillance &amp; Defense (`[L]`):** `Cell/GNSS`, `ConvoyTail`, `RF Geiger`, `Spec Watch`, `BugSweep TSCM`, `Threat Sweep`, `OpsecGuard`, `Drone Watch`, `RF Sentry`, `Auto Guard`, `Wi-Fi / Cams`, `Analog CCTV`, `Wardrive BLE`, `Sensor Map`, `Signal ID`, `Voice Scan`, `Auto State`, `GPS Live`.
- **Emergency &amp; Situational Awareness (`[L]`):** `Emergency` (50-State Hub + Visual Morse SOS), `SAME Alert`, `Air Radar` (ADS-B), `Ship Radar` (AIS), `Satellites`, `Weather`.
- **Authorized Bench RTX &amp; Lab (`[NL]` — `[SAFE]` + `BandGuard` Gated):** `ALL 147 RF Hub` (`tx_vault`), `TX Forge`, `SigFinger RTX`, `IoT Matrix RTX`, `AutoSnatch RTX`, `RFID Copy RTX`, `BLE Lab`, `SubG RTX`, `Pkt RTX`, `FSK/TPMS RTX`, `Bench TRX`, `SnapReplay`, `Panic Wipe`.
