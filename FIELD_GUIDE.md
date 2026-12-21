# HORNET-1 (`v1.3.0`) — Easy Tactical Operator Guide

> [!IMPORTANT]
> **Built-In Help Right on Your PortaPack:** You NEVER have to memorize this! Tap **`Quick Guide`** (top-right of **`HOME`**) for a 4-page cheat sheet anytime, or tap **`HELP`** inside `RFID / NFC` and `Wi-Fi / Cams`.
> Your PortaPack **always boots in `[SAFE]` (`DISARMED`)** = **100% passive listen-only** (legal everywhere in the US; zero radio transmit).

---

## 1. The 30-Second Cheat Sheet

### How to Read Signal Strength (No Math Required)
| `STRENGTH %` (New Easy Scale) | If You See Negative `dB` | What It Means in Real Life |
|---|---|---|
| **`0–25%`** | `-90` to `-70 dB` | Empty air / background noise |
| **`25–55%`** | `-70` to `-50 dB` | Neighbor / outside / far away |
| **`55–80%`** | `-50` to `-30 dB` | **Same room / close** |
| **`80–100%`** | `-30` to `-5 dB` | **Right next to your antenna (inches away!)** |

- **`BEST` / `PEAK`:** Highest signal seen since you tapped **`CLR`**.
- **Top Gain Numbers (`32  32  0` = `LNA  VGA  AMP`):** Think of them as radio volume. Leave **`LNA 24–32`**, **`VGA 24–32`**, **`AMP 0` (OFF)**. Only turn **`AMP` to `1`** when hunting weak/far signals like airplanes (`Air Radar`) or weather stations.

### Which Antenna Length to Use (Telescopic Whip)
- **Fully Extended (Longest):** `NFC 13.56M`, Weather (`162M`), Air Traffic AM, Marine, CB, Walkie-Talkies.
- **Half Extended (~6 inches):** Smart Plugs, Garages, Gates, Car Keyfobs (`315 / 433 MHz`).
- **Short (~3 inches):** Store UHF RFID, E-ZPass Toll (`915 MHz`), Airplanes (`1090 MHz`).
- **Shortest / Tiny Stub:** Wi-Fi (`2.4 / 5 GHz`), Bluetooth, AirTags, Hidden Wi-Fi Cameras.

---

## 2. Start Here: `HOME -> Missions` (All 16 Core Tools in Plain English)

Turn on the PortaPack -> tap **`Missions`** (top-left gold tile on **`HOME`**). Every tool is one tap away:

### 0A. `Threat Sweep` *(NEW — 1-Tap Hotel / Airbnb / Car Privacy Sweep)*
- **How to use:** Tap **`SWEEP`** and wait ~20 seconds. HORNET-1 automatically runs 3 passive scans back-to-back:
  1. **BLE Trackers:** Scans for AirTags, Tiles, Samsung SmartTags, and close FindMy beacons.
  2. **Hidden Wi-Fi Cameras (`2.4 GHz`):** Flags sustained streaming video duty-cycle spikes.
  3. **Covert RF Bugs (`315–1200 MHz`):** Sweeps common wireless spy mic/bug frequencies.
- **How to read:** Outputs a plain **`0–100` RISK SCORE** (`ALL CLEAR` / `LOW` / `SUSPICIOUS` / `HIGH RISK`) and saves a timestamped report to `/LOGS/SWEEP_*.TXT`.

### 0B. `Sensor Map` *(NEW — Nearby Device Identifier + TPMS/BLE/APRS Live GPS Map & Follow Alert)*
- **What it does:** Passively sniffs devices around you and identifies **what they are in plain English**, then pins them onto a live moving **`GeoMap`** when GPS is connected (USB `ops rf gps-bridge` or I2C GPS):
  - **`BLE 2.4` (default):** Identifies nearby devices (`IPHONE`, `AIRTAG`, `AIRPOD`, `MAC/PC`, `APPLTV`, `SAMSNG`, `SMRTAG`, `ANDRD`, `WIN-PC`, `AMAZON`, `TESLA`, `META`, `SONY`, `BOSE`, `GARMIN`, `CAMERA`, `DRONE!`, `TILE!`, `FLIPPR`, `ESP32`, `WATCH`, `SMRTV`, `LOCK`, `KB/MSE`) + signal `%` + `CLS / RM / FAR` distance.
  - **`TPMS315` / `TPMS433` (tap `MODE`):** Captures passing vehicle tire pressure sensors (`FORD`, `GM/CHV`, `TOYOTA`, `SCHRAD`, `NISSAN`, `KIA`, `HYUNDA`, etc.) with Sensor Hex ID, **PSI**, and **°F**.
  - **`APRS144` (tap `MODE`):** Plots `144.39 MHz` vehicle/ham/balloon GPS beacons directly onto the map (even without your own GPS attached).
- **Buttons:** **`MODE`** (switch BLE / TPMS315 / TPMS433 / APRS144), **`MAP` / `LIST`** (flip between plain-English identified device table and live moving color map), **`LOG`** (record `/LOGS/SENSOR_MAP.CSV`), **`PIN`** (center map on selected sensor), **`CLR`** (reset).
- **Anti-Follow Check (`FLW`):** While driving with GPS active, if the same vehicle TPMS sensor or BLE tracker stays with you for **>150 meters**, HORNET-1 turns that row red and alerts **`!! FOLLOWING YOU !!`**.

### 0C. `Drone Watch` *(NEW — FAA Remote ID + 3-Band Drone Detector)*
- **How to use:** Open near an outdoor area or event. Automatically decodes **FAA Remote ID (`BLE 0xFFFA` OpenDroneID)** broadcasts AND monitors **`915 MHz`** (ELRS/Crossfire), **`2.4 GHz`** (DJI/RC), and **`5.8 GHz`** (FPV/OcuSync) link activity (`0–100%`).

### 0D. `Auto Guard` *(NEW — Parking-Lot RollJam / Keyfob-Jammer Detector)*
- **How to use:** Leave running on **`315 MHz`** (US vehicles) or **`433.92 MHz`** (EU/aftermarket) when parking. Short spikes = normal keyfob button press; sustained carrier jamming = red **`!! ROLLJAM / JAMMER DETECTED !!`** alarm so you know to lock your doors manually with the metal key blade.

### 1. `RFID / NFC` *(Tap Cards, Hotel Locks, Store Gates, E-ZPass, Badge Maker)*
- **How to use:**
  - Tap **`NFC`** (tap cards / hotel locks / payment pads), **`UHF`** (store/warehouse gates `915M`), or **`AUTO`** (auto-scans all 12 RFID/NFC/toll bands).
  - Tap **`MUTE` -> `AUD*`** so you **hear** the rapid clicking of an NFC badge pad!
  - Hold the antenna **1–3 inches** from a card pad, phone with NFC on, or store gate.
- **How to read:**
  - Watch **`STRENGTH %`** + plain-English verdict: `QUIET` -> `WEAK SIGNAL NEARBY` -> **`READER / TAG DETECTED!`** -> **`RIGHT NEXT TO ANTENNA!`**.
  - Red spike above the dotted line = active reader/tag detected!
- **Built-in Badge Maker (`BADGE` tab):**
  - Tap **`SCAN`** once -> switches to **`BADGE`**.
  - Tap **`TYPE`** to pick **HID 26-bit Office Badge**, **EM4100 Keyfob**, or **NFC Tap Card**.
  - Tap **`FIELD`** and spin the **wheel** to dial Building (`FC`) & User ID (`CN`) -> tap **`SAVE`** to export a real `.RFID` or `.NFC` file to `/RFID/` on SD!
  - Tap **`BADGE` -> `TEST` -> `HELP`** for built-in on-screen instructions.

### 2. `Wi-Fi / Cams` *(Hidden Wi-Fi Cameras, Rogue Routers, Best Channel, Jammer Alarm)*
- **Opens straight into `FIND` mode (Hidden Camera / Router Finder):**
  - Spin the **wheel** to pick a channel (try `1`, `6`, `11` on `2.4G`, or tap **`2.4G`** to switch to `5G-L` / `5G-H`).
  - Walk slowly around the room: the **red target box expands** and the **Geiger beep pitches higher** as you get closer!
  - **How to read the plain-English verdict:**
    - **`POSSIBLE HIDDEN CAM!`** *(red)* = constant high-activity stream (classic signature of a hidden Wi-Fi video camera!).
    - **`ACTIVE WI-FI ROUTER`** = normal busy router/laptop.
    - **`IDLE ROUTER / BEACON`** = router sitting idle.
    - **`DIST: RIGHT HERE (<6ft)`** = check smoke detectors, outlets, clocks, vents!
- **Other 3 Modes (tap **`FIND`** button to cycle):**
  - **`SCAN`:** Shows a heat-map across all channels and prints **`STRONGEST: Ch X`** & **`BEST FREE: Ch Y`** (quietest channel for your own router).
  - **`ALRM`:** Watches for Wi-Fi jammers/flood attacks — green **`WI-FI SAFE - NO JAMMING`** or red **`ALERT: JAM/FLOOD ON CH X!`**.
  - **`HELP`:** Built-in instructions right on screen.

### 3. `IoT / AirTag` *(Smart-Home Remotes + Hidden Bluetooth Trackers)*
- **Two Modes (tap **`REMOTES`** <-> **`AIRTAGS`**):**
  - **`REMOTES` (Sub-GHz, 44 protocols):** Press any smart plug, ceiling fan, garage, gate, doorbell, or alarm remote (or tap **`AUTO`** to hop all 8 US bands). A readable table prints the **Protocol Name** (`Princeton`, `KeeLoq`, `CAME`, `Linear`, `Chamberlain`, `Honeywell`, etc.), **Hex Key**, **Bits**, and **Hits**.
    - Bottom box tells you **`FIXED CODE (Simple)`** (same code every press; `SAVE` writes a real `.SUB` file to SD; `REPLAY` works only if armed for your own devices) vs **`ROLLING CODE (Encrypted)`** (changes every press).
  - **`AIRTAGS` (Bluetooth 2.4 GHz):** Scans for **AirTags (`AIRTAG!`), Tiles (`TILE!`), Samsung SmartTags (`SMRTTAG!`), Apple/Google FindMy (`FINDMY!`), Hue, SwitchBot, Wyze, and smart locks**.
    - **How to read distance:** Look at the **`DIST`** column: **`CLOS`** = very close (in your car/bag/room!), **`ROOM`** = same room, **`FAR`** = outside/neighbor.

### 4. `Analog CCTV` *(Wireless Spy Cameras, Baby Monitors, FPV Drones)*
- **How to use:** Tap **`BAND`** (`ALL / 2.4G / 1.2G / 900M / 5.8G`), then tap **`SCAN`**.
- **How to read:** Pure snow = empty channel. Clear moving grayscale shapes or stable horizontal bars = **live analog wireless camera or FPV drone video!** Tap **`SNAP`** to save a picture to SD.

### 5. `Bug Sweep` *(Hidden Listening Microphones & Covert RF Transmitters)*
- **How to use:** Walk slowly along walls, power strips, lamps, and vents.
- **How to read:** Watch for **sudden tall spikes** that grow dramatically stronger as you move the antenna near a specific object.

### 6. `Live GPS` *(Moving Map + Live `144.39 MHz` Radio Trackers)*
- **How to use:** D-Pad arrows pan the map; wheel zooms in/out. Tap **`US`** to switch `144.39` (US APRS), `144.80` (EU), `145.82` (ISS), or Own-GPS only.
- **How to read:**
  - `Plug USB/I2C GPS for own dot` = normal when no GPS puck is attached (HackRF H1 has no built-in GPS chip; run `ops rf gps-bridge` on PC over USB to stream your live moving yellow arrow!).
  - Even standalone, `Radio Trackers: ON` passively plots nearby `144.39 MHz` ham/vehicle/weather-balloon GPS beacons right onto the map!

### 7. `Air Radar` & 8. `Ship Radar` *(Live Planes & Boats + Map)*
- **`Air Radar` (`1090 MHz` ADS-B):** Extend antenna ~3 inches near a window or outside -> aircraft within 20–100 miles appear with **Callsign, Altitude (ft), Speed (kts)**. Tap **`MAP`** to see every plane plotted on the color map!
- **`Ship Radar` (`162 MHz` Marine AIS):** Works near coasts/bays/ports -> ships appear with **MMSI/Name, Speed, Heading**. Tap **`MAP`** to view on the map.

### 9. `BLE Radar` *(360° Bluetooth / AirTag Proximity Ring)*
- Plots nearby Bluetooth devices around a radar ring. Spin the wheel to inspect **Vendor, Name, MAC, and Signal**.

### 10. `Emergency`, 11. `WX Alerts` & 12. `2-Way Radio` *(50-State Emergency Suite)*
- **`Emergency`:** 32 nationwide listen-only channels (all 7 NOAA Weather channels, Aviation Guard, Marine Ch 16, NIFOG Fire/EMS/SAR, FRS/GMRS/MURS/CB/Ham). Tap **`SCAN`** to auto-lock onto your local NOAA broadcast. Tap **`SOS`** to flash bright gold Morse `... --- ...` on the screen (**zero RF transmit!**).
- **`WX Alerts`:** Decodes county-level **Tornado / Flash Flood / Hurricane / Severe Weather / AMBER** EAS headers from NOAA radio.
- **`2-Way Radio`:** Grid-down voice + APRS text — stays **`[SAFE]` Listen-Only (`TX:0`)** unless explicitly armed in a real off-grid emergency.

---

## 3. What the Other `HOME` Tiles Are For (1 Line Each)
- **`Quick Guide`:** Your 4-page on-device cheat sheet right on the screen.
- **`Receive`:** All passive receivers (`Audio` AM/FM radio, `Weather` stations, `TPMS`/`TireWatch` car tire sensors, `POCSAG`/`FLEX` pagers, `SatImage` weather satellites, `SSTV RX` ham pictures, `ERT Meter` utility meters, `RF Radar` direction finder).
- **`Transmit`:** Signal transmitters — **all locked out in `[SAFE]` mode** (requires `txarm`; `BandGuard` still hard-blocks illegal public-safety/aviation/GPS/cellular bands).
- **`Transceiver`:** Two-way / multi-mode tools (`RFID / NFC`, `IoT Ops`, `BleRadar`, `EmgComms`, `SubGhz Chat`, `Mic`).
- **`Recon`:** Automated frequency-list scanner (scans `/FREQMAN/` lists like `RFID_NFC_US.TXT`, `WIFI_24G_5G_US.TXT`, `NOAA_WEATHER_50STATES.TXT`, `EMERGENCY_US_ALL.TXT`).
- **`Capture` & `Replay`:** Record raw RF to SD (`.C16`) and play back in a lab.
- **`Looking Glass`:** Wideband spectrum waterfall — see everything transmitting across hundreds of MHz at once.
- **`Utilities`:** **`AntGuide`** (exact antenna length calculator!), **`GeoTune`** (50-state/150-county preset loader), **`FoxMap`** (2D bearing triangulation), **`SD over USB`** (mount SD card on PC), **`File Manager`**, **`Flash Utility`**.
- **`Settings`:** Theme, audio, backlight, time, touchscreen calibration.
- **`HackRF`:** Switches into raw USB HackRF SDR mode for PC apps (`SDR++`, `rtl_433`, `URH`).

---

## 4. Safety & Legal Rules (3 Lines to Remember)
1. **Passive listening (`[SAFE]`) is 100% legal everywhere in the US** — use every Receive, Radar, Map, Wi-Fi Finder, RFID Scope, IoT/AirTag Decoder, CCTV Scanner, and Emergency monitor freely.
2. **Never transmit** on Aviation, Police/Fire/EMS, Marine Ch 16, NOAA Weather, GPS, Cellular, or Jammer tools over the air (`[SAFE]` + `BandGuard` protect you automatically).
3. **Full 50-State Offline Map Pack (Optional):** Pop your microSD into your PC and run **`ops rf sync-sd`** to load all **216 50-state street-level `/OSM/` map tiles**, high-res `world_map.bin` + `world_map_2048.bin`, and the `76 MB` aircraft database.
