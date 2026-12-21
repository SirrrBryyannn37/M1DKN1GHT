# HORNET-1 (`v1.1.0`) — Plain-English Operator Field Guide

> [!IMPORTANT]
> **Golden Rule:** Your PortaPack ALWAYS boots in **`[SAFE]` (`DISARMED`)** mode. In `[SAFE]` mode, **nothing can transmit RF** — every Receive, Scanner, Radar, Map, RFID Scope, IoT Decoder, and Wi-Fi app is **100% passive listening** (legal everywhere in the US). `BandGuard` also hard-blocks transmitting on Aviation, Police/Fire/EMS, Marine Ch16, NOAA Weather, Military, EPIRB, Cellular/700-800 MHz, ADS-B, and GPS even if armed.

---

## 1. The 60-Second Basics (How to Read Any Screen on HORNET-1)

### A. Understanding the Numbers You See Everywhere
You don't need an RF engineering degree — just memorize these **4 plain-English translations**:

| On-Screen Label | What It Actually Means | How to Read It |
|---|---|---|
| **dB / dBm / RSSI** (e.g. `-85 dB` vs `-30 dB` or `R: 40` vs `R: 180`) | **Signal Strength (Closer = Stronger)** | **Negative dB:** closer to `0` is stronger (`-90 dB` = empty air / noise, `-65 dB` = across the street, `-45 dB` = same room, `-25 dB` = inches away!). **0–255 RSSI:** `0–55` = quiet, `60–110` = nearby room, `115–160` = close (2–8 m), `165+` = right next to the antenna (< 2 m). |
| **FLR (Floor)** | **Background Noise Level** | What the room normally sounds like with nothing transmitting. |
| **PK (Peak)** | **Strongest Signal Seen Since Last Clear** | Stays frozen at the highest spike so you don't miss a quick 1-second click from a remote or sensor. Tap **`CLR`** to reset it. |
| **SNR (`+12 dB`)** | **How Much Louder the Signal Is Than Noise** | `+0 dB` = just static. `+10 dB` or higher = real device transmitting. |
| **LNA / VGA / AMP** (top row, e.g. `32  32  0`) | **Receiver Volume Knobs** | **LNA (`0–40`)**: first-stage amp (keep `24–32`). **VGA (`0–62`)**: fine gain (keep `24–36`). **AMP (`0` or `1`)**: `+14 dB` booster — leave **OFF (`0`)** unless hunting weak distant signals (like `1090 MHz` airplanes or satellites); turning AMP ON near a strong Wi-Fi router or badge reader overloads the screen! |

### B. Which Antenna Length to Use (Telescopic Whip)
- **Fully Extended (longest):** VHF `13.56 MHz` NFC, `27 MHz` CB, `108–174 MHz` Aviation / NOAA Weather / Police-Fire RX / Marine / `144.39 MHz` APRS.
- **Half Extended (~6–7 inches):** `315 MHz` & `433.92 MHz` Smart Home / Garage / Gate / Car Keyfobs / `462 MHz` FRS-GMRS.
- **Short (~3 inches):** `902–928 MHz` UHF RFID / E-ZPass / Z-Wave / LoRa / `1090 MHz` Aircraft ADS-B.
- **Shortest Stub / 2.4 GHz Rubber Duck:** `2.4 GHz` Wi-Fi / Bluetooth / AirTags / Analog CCTV and `5 GHz` Wi-Fi / FPV.

---

## 2. Your Core HORNET-1 Tactical Apps (Step-by-Step)

### 2.1 `RFID Ops` *(Menu: `Transceiver` -> `RFID Ops`)*
**What it's for:** Detecting active **NFC (`13.56 MHz`)**, **US UHF Gen2 RFID (`902–928 MHz`)**, **Highway Toll Gantries (`E-ZPass`, `SunPass`, `FasTrak`)**, and **near-field `125 kHz` wall badge reader harmonics**, PLUS an on-device **Access Card Calculator & `.RFID`/`.NFC` File Generator**.

````carousel
![RFID Ops — Live RF Scope](/C:/Users/Bryan/.gemini/antigravity/brain/a2d9f8fe-56da-49e6-969c-97831ec53745/v11_rfid_scope.png)
<!-- slide -->
![RFID Ops — On-Device Wiegand/EM4100/NFC Card Calculator](/C:/Users/Bryan/.gemini/antigravity/brain/a2d9f8fe-56da-49e6-969c-97831ec53745/v11_rfid_card_ok.png)
````

#### How to Use `RFID Ops`
1. **Top Row (`13.56M NFC Rdr`):** Highlight and spin the wheel to pick any of **12 RFID/NFC/Toll bands**:
   - `13.56M NFC Rdr` — hotel locks, badge pads, tap-to-pay readers, transit gates.
   - `14.41M NFC+Sub` / `12.71M NFC-Sub` — detects when an actual **card/tag is replying** next to a reader (`±848 kHz` subcarrier).
   - `903.2M` – `926.7M UHF C1–C5` — warehouse portals, retail anti-theft/inventory RFID gates.
   - `915.7M E-ZPass` / `912.7M SeGoTol` — highway toll transponders & gantries.
   - `1.125M LF Harm` — hold antenna within ~2 inches of a `125 kHz` HID/EM4100 wall reader to spot its 9th harmonic field.
2. **Row 1 Buttons:**
   - **`SCOPE` / `CARD` / `LABTX`**: Switches between the **3 built-in tools** (Live Detector Scope -> Card Calculator -> Lab ISM Test TX).
   - **`SWP`**: Auto-sweeps through all 12 RFID/NFC/Toll bands so you don't have to tune manually.
   - **`MUTE` / `AUD*`**: Turns on audio envelope monitoring — you'll literally **hear rhythmic ticking (`~10 Hz`)** when holding the antenna near an active NFC badge reader!
3. **Row 2 Quick Buttons (in `SCOPE` mode):**
   - **`13.56M`**: Instant jump to NFC.
   - **`UHF915`**: Instant jump to US UHF Gen2 RFID.
   - **`LOG`**: Records every strong detection to `/LOGS/RFID_OPS.CSV` on SD.
   - **`CLR`**: Resets peak & burst counters.

#### How to Read `SCOPE` Results
- **Green/Amber flat line** = empty air.
- **Red spike crossing the dotted orange trigger line** + **`!! RFID READER / TAG DETECTED !!`** header = active reader/tag detected!
- Look at the **bottom cyan/red verdict line** — it tells you in plain English what triggered:
  - `DETECT: 13.56M NFC READER CARRIER!`
  - `DETECT: ISO14443 TAG SUBCARRIER!`
  - `DETECT: UHF GEN2 PORTAL/READER!`
  - `DETECT: HIGHWAY TOLL GANTRY!`
  - `DETECT: 125kHz LF READER FIELD!`

#### How to Use the `CARD` Tab (Interactive Badge Calculator)
1. Tap **`SCOPE`** once so it switches to **`CARD`**.
2. Tap **`TYPE`** to cycle between **`HID PROX 26-BIT (H10301)`**, **`EM4100 (125 kHz)`**, and **`ISO 14443A NFC UID`**.
3. Tap **`FIELD`** to move the `>` arrow between Type, **Facility Code (`FC`)**, and **Card Number (`ID`)**, then spin the **rotary wheel** (or tap **`+100`**) to dial any badge number.
4. Read the box live: exact **26-bit binary frame**, **Even/Odd parity (`EP`/`OP`)**, **hex payload**, and ready-to-paste **Proxmark3 clone command** (`PM3: lf hid clone -w H10301 --fc 42 --cn 1337`).
5. Tap **`SAVE`** -> writes a valid Flipper/Proxmark-compatible file straight to **`/RFID/HID_0001.RFID`**, **`/RFID/EM_0001.RFID`**, or **`/RFID/NFC_0001.NFC`** on your SD card!

---

### 2.2 `IoT Ops` *(Menu: `Transceiver` -> `IoT Ops`)*
**What it's for:** **Live real-packet decoding** of smart-home devices, wireless outlets, ceiling fans, gates, garage doors, doorbells, alarm sensors (**44 Sub-GHz protocols**), AND nearby **Bluetooth Low Energy smart devices & hidden trackers (AirTags, Tiles, SmartTags, Hue, SwitchBot, Wyze, smart locks)**.

````carousel
![IoT Ops — Real Sub-GHz 44-Protocol Decoder](/C:/Users/Bryan/.gemini/antigravity/brain/a2d9f8fe-56da-49e6-969c-97831ec53745/v11_iot_subg.png)
<!-- slide -->
![IoT Ops — Live BLE Smart Device & Tracker Decoder](/C:/Users/Bryan/.gemini/antigravity/brain/a2d9f8fe-56da-49e6-969c-97831ec53745/v11_iot_ble_ok.png)
````

#### How to Use `IoT Ops`
1. **Choose Radio Mode (`SUB-GHZ` vs `BLE 2.4` button):**
   - **`SUB-GHZ` (default):** Decodes wireless remotes/sensors on 8 US smart-home bands (`303.8M` fans, `315.0M` gates/alarms, `318.0M` Linear, `345.0M` Honeywell/2GIG/Vivint, `390.0M` Chamberlain/LiftMaster, `418.0M` smart blinds, `433.9M` smart plugs/Sonoff/doorbells, `915.0M` ISM).
   - **`BLE 2.4`:** Switches to Bluetooth 2.4 GHz (Channels 37/38/39) to catch **AirTags, Samsung SmartTags, Tiles, Apple/Google FindMy trackers, Philips Hue, SwitchBot, Wyze, and smart locks**.
2. **Tap `HOP`** to automatically cycle through all 8 Sub-GHz bands (or BLE channels 37/38/39) hands-free!
3. **Scroll & Inspect:** Spin the **rotary wheel** (or tap **`NEXT`**) to highlight any captured device in the table and read its full details in the bottom **Inspector Box**.
4. **Save or Replay (Authorized Lab/Own Devices Only):**
   - Tap **`SAVE`** -> saves the selected Sub-GHz device as a **real Flipper-compatible `.SUB` file** in `/SUBGHZ/IOT_0001.SUB` (or saves BLE device to `/LOGS/IOT_BLE.CSV`).
   - Tap **`REPLAY`** -> replays the exact captured OOK hex key *(blocked in `[SAFE]` mode — only transmits if you explicitly arm via `txarm` for your own test devices)*.

#### How to Read the Device Table
- **In `SUB-GHZ` mode (`PROTO | HEX KEY | BITS | HIT`):**
  - **`Princeton` / `CAME` / `Linear` / `Holtek` / `NiceFLO` / `SMC5326` (`12b`–`24b`):** Fixed-code smart plugs, fans, gates, and doorbells — every press sends the **same hex key** (easy to save & test-replay on your own plug/relay).
  - **`KeeLoq` / `SecPlusV1` / `SecPlusV2` / `NiceFlorS` / `Somfy` (`40b`–`66b`):** Rolling-code garage/car systems — each press generates a new encrypted code (great for detecting/auditing activity; rolling codes won't unlock on simple replay).
- **In `BLE 2.4` mode (`TYPE | NAME/MAC | RSSI | HIT`):**
  - **RED row with `!`** (`AIRTAG!`, `TILE!`, `SMRTTAG!`, `FINDMY!`) = **tracking tag detected!**
  - Check **`RSSI`**: `-35` to `-55` = **very close** (inside your car/bag/room!); `-75` to `-90` = neighbor/passing outside.

---

### 2.3 `WiFi Ops` *(Menu: `Receive` -> `WiFi Ops`)*
**What it's for:** Standalone **38-channel 2.4 GHz & 5 GHz Wi-Fi analyzer**, **Hidden Wi-Fi Camera / Rogue AP physical locator**, and **Wi-Fi RF Jammer / Deauth Flood detector**.

````carousel
![WiFi Ops — 2.4/5 GHz Thermal Waterfall](/C:/Users/Bryan/.gemini/antigravity/brain/a2d9f8fe-56da-49e6-969c-97831ec53745/v11_wifi_wfall.png)
<!-- slide -->
![WiFi Ops — Hidden Wi-Fi Camera / Rogue AP Hunter](/C:/Users/Bryan/.gemini/antigravity/brain/a2d9f8fe-56da-49e6-969c-97831ec53745/v11_wifi_hunt.png)
<!-- slide -->
![WiFi Ops — Live Jammer & Deauth Flood Guard](/C:/Users/Bryan/.gemini/antigravity/brain/a2d9f8fe-56da-49e6-969c-97831ec53745/v11_wifi_guard.png)
````

#### How to Use `WiFi Ops` (Bottom 5 Buttons)
- **`2.4G` / `5G-L` / `5G-H`:** Cycles across all **38 US Wi-Fi channels** (`2.4G` Ch 1–14, `5G-L` Ch 36–112, `5G-H` Ch 116–165).
- **`WFAL` / `HUNT` / `GRD`:** Cycles the **3 tactical modes** below.
- **`SWP` / `HLD`:** Sweep all channels vs lock onto one channel (spinning the **rotary wheel** automatically locks and steps channel-by-channel!).
- **`LOG`**: Logs jammer/flood spikes to `/LOGS/WIFI_OPS.CSV`.
- **`CLR`**: Clears waterfall, peaks, and event table.

#### How to Read Each Mode in Plain English
1. **`WFAL` (Thermal Waterfall):**
   - Black = empty channel; dark amber = light traffic; bright gold = busy; **bright red = saturated/strong transmitter**.
   - Don't even have to guess — read the bottom box:
     - **`BUSIEST : CH 1 (2412M) PK:136`** (most crowded / strongest channel)
     - **`CLEANEST: CH 2 (2417M) PK:0`** (quietest channel to put your own router on)
2. **`HUNT` (Hidden Wi-Fi Camera / Rogue AP Physical Finder):**
   - Spin the wheel to the busiest channel, then slowly walk around the room holding the PortaPack:
   - **Left Target Reticle:** The inner square **expands & turns RED** as you get closer to the transmitter, and the **Geiger beep** pitches higher!
   - **Plain-English Class Verdict (right side):**
     - **`CLASS: STREAMING CAM!`** *(red — Duty Cycle ≥ 60% & strong signal)* = continuous video uploader (classic signature of a hidden Wi-Fi spy camera or live streaming device!).
     - **`CLASS: ACTIVE AP/TX`** *(Duty Cycle 25–59%)* = active Wi-Fi router, laptop, or hotspot transferring data.
     - **`CLASS: BEACON / IDLE`** = normal idle Wi-Fi router just broadcasting its name.
     - **`CLASS: QUIET CHANNEL`** = nothing active here.
   - **Plain-English Distance Estimate:**
     - **`RANGE: < 2m HOTSPOT!`** (within ~6 feet — check smoke detectors, outlets, clocks, vents!)
     - **`RANGE: 2-8m NEARBY`** (same room)
     - **`RANGE: 8-20m ROOM`** (next room / hallway)
3. **`GRD` (Jammer / Deauth Flood Guard):**
   - Normally prints green **`AIRSPACE CLEAN // NO JAM SPIKES`**.
   - If someone fires a Wi-Fi jammer, wideband blocker, or heavy flood attack, it flashes red and logs numbered rows in the table (`#001 C6 2437M  210 +85 JAM!!`).

---

### 2.4 `GPS Live` *(Menu: `Receive` -> `GPS Live`)*
**What it's for:** Live moving map showing **your own GPS position + directional arrow + cyan breadcrumb trail** AND passively plotting **nearby `144.390 MHz` APRS RF GPS trackers** (vehicles, hikers, weather balloons, emergency teams) in real time.

![GPS Live — Live Moving Map & APRS Tracker](/C:/Users/Bryan/.gemini/antigravity/brain/a2d9f8fe-56da-49e6-969c-97831ec53745/v11_gps_live.png)

#### How to Read Every Line
- **Row 0:** `NO GPS` (yellow) or `GPS OK` (green) | `S:12` (satellites locked) | `0mh` (speed in mph) | `066E` (compass heading) | `144.3M` (APRS RF frequency).
- **Row 1:** `ME: Plug USB/I2C GPS for fix` — once connected, turns green and shows your live `Lat, Lon, Altitude(m)`.
  - *Why it says that:* The HackRF/PortaPack H1 hardware does not have a GPS chip inside it. To show your own moving arrow, run **`ops rf gps-bridge`** on your PC while plugged into USB (streams live Windows Location into `COM7`), or connect a phone/I2C GPS module. Even without your own GPS fix, **`GPS Live` still plots incoming `144.390 MHz` APRS RF targets automatically!**
- **Row 2:** Shows either your trail (`TRL:4 D:3738m | RX APRS`) or distance & bearing to the tracked RF target (`TRK:N2XYZ 3.2mi 045d`).
- **Map Controls:** **D-Pad Arrows** pan the map; **Rotary Wheel** zooms in/out.
- **Bottom Buttons:**
  - **`APRS` / `EU` / `ISS` / `OWN`:** Cycles `144.390 MHz` (US APRS), `144.800 MHz` (EU APRS), `145.825 MHz` (ISS space station digipeater!), or Own-GPS only.
  - **`FLLW` / `FREE`:** Auto-follow your arrow vs free-pan around the world.
  - **`CENT`:** Snap back to your position (or cycle through tracked RF targets).
  - **`LOG`:** Saves your live GPS track to `/GPS/LIVE_TRACK.CSV`.
  - **`CLR`:** Wipes trail and targets.

---

### 2.5 `CCTV Vision` *(Menu: `Receive` -> `CCTV Vision`)*
**What it's for:** Finds and displays **live wireless analog CCTV / nanny-cam / baby-monitor / FPV drone video feeds** across **48 channels** (`900 MHz`, `1.2 GHz`, `2.4 GHz`, and `5.8 GHz` Raceband/FatShark/Boscam).
- **How to use:** Tap **`BAND`** to pick `ALL`, `900M`, `1.2G`, `2.4G`, or `5.8G`. Tap **`SCAN`** to step through channels — stop when you see **horizontal lock / moving grayscale shapes** instead of pure snow!
- **How to read:** Pure snow = empty channel. Repeating dark bars or clear moving grayscale image = **active analog wireless camera or FPV drone nearby!** *(Note: digital Wi-Fi cameras show up in `WiFi Ops -> HUNT` as `STREAMING CAM!`, not analog video.)*

---

### 2.6 50-State Emergency & Grid-Down Suite
*(Strictly **RX-ONLY** in `[SAFE]` mode — legal to listen to nationwide!)*

| App (Menu) | What It's For | How to Use & Read |
|---|---|---|
| **`Emergency`** (`RX`) | **32 Nationwide US Emergency Channels** (all 7 NOAA Weather stations, Aviation `121.5 MHz` Guard, Marine Ch 16, Coast Guard, NIFOG Fire/EMS/SAR, FRS/GMRS Ch 1/3/20, MURS, CB Ch 9/19, 2m/70cm Ham Simplex) + **Zero-TX Visual Morse `SOS` Strobe**. | Pick a category (`WX`, `SAR`, `OFFGRID`, `ALL`), tap **`SCAN`** to auto-lock onto active broadcasts (e.g. your local NOAA Weather transmitter). Tap **`SOS`** in an emergency to flash bright gold `... --- ...` on the LCD (**zero RF transmitted**). |
| **`SAME Alert`** (`RX`) | **50-State NWS Weather / EAS Emergency Decoder** (`162.400–162.550 MHz`). | Locks onto your local NOAA channel and decodes live **Tornado, Flash Flood, Hurricane, Severe Thunderstorm, Civil Danger, and AMBER Alert** county headers right on screen. |
| **`EmgComms`** (`TRX`) | **Grid-Down 2-Way Voice PTT & US `144.390 MHz` APRS Text** (FRS/GMRS/MURS/CB/Ham). | Stays **`[SAFE]` RX-ONLY** (`TX:0`) by default so you can monitor off-grid channels safely. Transmit is locked out unless explicitly armed in a genuine off-grid/life-safety emergency (and `BandGuard` still blocks illegal public-safety/aviation bands). |
| **`GeoTune`** (`UTILITIES`) | **50-State + 150-County Instant Frequency Loader**. | Pick your US State & County -> automatically tunes your scanner/emergency/weather presets to that region's local NOAA, Marine, Aviation, and local RF frequencies! |

---

### 2.7 Radar, Aviation, Marine & Direction-Finding Suite

| App (Menu) | What It's For | How to Use & Read |
|---|---|---|
| **`SkyRadar`** (`RX`) | **Live 1090 MHz Aircraft Radar Scope + World Map**. | Put antenna vertical (~3 in). Airplanes within 20–100 miles pop up as radar blips with **Callsign, Altitude (ft), Speed (kts), Heading**. Tap **`MAP`** to plot every plane on the color world map! |
| **`SeaRadar`** (`RX`) | **Live 162 MHz Marine AIS Ship Radar + World Map**. | Works near coastlines, bays, rivers, and ports. Displays **Ship MMSI/Name, Speed (kts), Heading, Nav Status**. Tap **`MAP`** to see vessels on the map. |
| **`RF Radar`** (`RX`) | **360° Directional Signal Hunter (Foxhunt Polar Scope)**. | Tune to any target frequency, spin slowly in a circle (best with a directional antenna or using your body to shield the whip). The **bright red arrow points directly toward the transmitter**! |
| **`FoxMap`** (`UTILITIES`) | **2D Triangulation Solver**. | Enter 2–6 compass bearings (`X, Y, Bearing°`) taken from different spots -> computes and plots the **red X intersection** where the hidden transmitter sits, and exports CSV/KML! |
| **`BugSweep`** (`RX`) | **Room Sweeper for Hidden RF Bugs / Microphones / Trackers**. | Sweeps common covert transmitter bands (`VHF`, `UHF`, `900M`, `2.4G`). Watch for **sudden red spikes** when moving the antenna near lamps, power strips, walls, or under vehicle bumpers. |
| **`BleRadar`** (`TRX`) | **360° Bluetooth / AirTag Proximity Scope**. | Plots nearby BLE devices on a radar ring; spin wheel to step devices and read exact **MAC, Vendor, Name, and RSSI dB**. |
| **`Wardrive`** (`RX`) & **`WardriveMap`** (`UTILITIES`) | **RF / BLE Survey Logger & Map Plotter**. | Logs discovered devices with GPS coordinates to SD card, then plots all captured points onto the map in `WardriveMap`. |
| **`RfSentry`** (`RX`) | **Unattended Spectrum Watchdog**. | Watches target bands for unexpected bursts/transmissions and logs timestamped alerts while you're away. |

---

## 3. Quick Cheat-Sheet of Remaining Built-In Tactical Apps

### Receive (`RX`)
- **`Audio`:** General-purpose radio receiver (`AM / NFM / WFM / USB / LSB / DSB`) — listen to FM radio, air traffic (`118–136 MHz AM`), FRS/GMRS (`462 MHz NFM`), ham radio, or NOAA weather (`162.4–162.55 MHz NFM`).
- **`Capture`:** Records raw RF signals to SD card (`.C16` files) so you can inspect or replay them later.
- **`Looking Glass` / `GhostSpec` / `Spectrum`:** Wideband waterfall spectrum analyzers — see **everything transmitting across hundreds of MHz at once** (bright vertical streaks = active devices).
- **`Scanner`:** Rapidly scans frequency lists from `/FREQMAN/` (including your new `RFID_NFC_US.TXT`, `WIFI_24G_5G_US.TXT`, `NOAA_WEATHER_50STATES.TXT`, `EMERGENCY_US_ALL.TXT`, `IOT_SMART_HOME_US.TXT`).
- **`SubGhzD`:** Full-screen Sub-GHz decoder log (supports 44+ keyfob/remote/gate protocols).
- **`Weather`:** Decodes wireless backyard weather stations (`433.92 / 915 MHz` — temperature, humidity, wind, rain).
- **`TPMS RX` / `TireWatch`:** Reads wireless car **tire pressure & temperature sensors** (`315 MHz` / `433.92 MHz`) from passing or parked vehicles (unique sensor ID, PSI, °F).
- **`POCSAG` / `PageFeed` / `FLEX`:** Decodes unencrypted hospital/fire/utility numeric & text pagers (`152–158 MHz` / `929–931 MHz`).
- **`ADS-B` / `AIS Boats` / `APRS` / `ACARS` / `VDL2`:** Classic aircraft, ship, ham tracker, and airline text-message decoders.
- **`SatImage` / `NOAA APT` / `WeFax` / `SSTV RX`:** Decodes live **live weather-satellite Earth images** (`137 MHz` NOAA satellites) and slow-scan ham radio pictures (`145.800 MHz` ISS SSTV!).
- **`ERT Meter` / `WMBus RX`:** Reads smart electric, gas, and water utility meter broadcasts (`915 MHz` / `433 MHz`).
- **`WaveLab` / `ProtoView`:** Deep pulse-width & raw modulation inspector for reverse-engineering unknown remotes.
- **`Detector` / `FPV Detect`:** Instant strong-signal near-field counter and `5.8 GHz` FPV drone video scanner.

### Transmit (`TX`) — *Locked in `[SAFE]` Mode Until Explicitly Armed (`txarm`)*
- **`Replay`:** Replays raw `.C16` files recorded in `Capture` (ISM/lab test only).
- **`FlipperTx` / `OOK Editor` / `PulseForge` / `KeyFob` / `KeeLoq TX` / `SecPlus TX` / `OOK Brute`:** Send Flipper `.SUB` files or craft custom OOK/Sub-GHz frames for testing **your own** gates, relays, and smart devices.
- **`SSTV TX`:** Encodes an image into Slow-Scan TV audio (licensed amateur radio / dummy load).
- **`SigGen` / `SweepGen` / `TouchPaint` / `Spectrum Painter`:** Lab test tone/carrier generators and waterfall art.
- **`Mic TX`:** Handheld radio voice transmit (licensed bands / dummy load only).
- **Restricted / Lab-Only Research Tools (kept intact under `[SAFE]` + `BandGuard`):** `Jammer`, `JamScope`, `ADSB-TX`, `EPIRB TX`, `SAME TX`, `VOR TX`, `P25 TX`, `GPS Sim`, `BLESpam`, `TPMS TX`, `POCSAG TX`, `FLEX TX` — **NEVER transmit these over the air** (`BandGuard` hard-blocks aviation/emergency/GPS/cellular frequencies automatically; use strictly in a shielded Faraday lab / dummy load if researching).

### Utilities (`UTILITIES`) & Settings (`SETTINGS`)
- **`AntGuide` / `RF Calc`:** Tells you the **exact inch/cm telescopic antenna length** for any frequency you type in!
- **`HornetDeck` (`ops_profile`):** Quick mission profile switcher.
- **`OpsecGuard`:** One-screen RF/BLE/SD OPSEC sanity check.
- **`SD over USB`:** Turns your PortaPack into a regular USB flash drive on your PC so you can drag/drop maps, logs, `.SUB`, `.RFID`, and `.NFC` files.
- **`File Manager` / `Flash Utility`:** Browse SD files, install waterfall color palettes, or flash `.ppfw.tar` firmware updates straight from `/FIRMWARE/`.
- **`PanicWipe` / `Wipe SD card`:** Emergency log/SD sanitizer — be careful before confirming!

---

## 4. Recommended First 5-Minute Hands-On Tour (100% Legal & Passive)
1. **Test `WiFi Ops -> HUNT`:** Open `Receive -> WiFi Ops`, tap **`WFAL`** once -> **`HUNT`**, spin the wheel to Channel 1, 6, or 11, and walk toward your own Wi-Fi router — watch the red reticle expand, `RANGE` drop to `< 2m HOTSPOT!`, and the Geiger pitch climb!
2. **Test `RFID Ops -> SCOPE`:** Open `Transceiver -> RFID Ops`, leave it on `13.56M NFC Rdr`, tap **`MUTE` -> `AUD*`**, and hold the antenna near a phone with NFC turned on or a tap-to-pay reader — hear the 10 Hz reader ticks and watch the red trigger spike! Then tap **`SCOPE` -> `CARD`** to play with the Wiegand/NFC calculator.
3. **Test `IoT Ops`:** Open `Transceiver -> IoT Ops`, tap **`SUB-GHZ` -> `BLE 2.4`**, and watch nearby Bluetooth smart devices / Apple / Samsung / trackers populate live. Switch back to **`SUB-GHZ`**, press any 315/433 MHz garage/fan/outlet remote you own, and watch the exact protocol name and hex key appear!
4. **Test `SkyRadar`:** Go near a window or outside, extend antenna ~3 inches, open `Receive -> SkyRadar` — within 30 seconds overhead airliners appear; tap **`MAP`** to view them on the color map.
5. **Sync the Full 50-State Offline Map Pack (Optional):** Pop your microSD card into your PC and run **`ops rf sync-sd`** (or [SYNC_PORTAPACK_SD_CARD.cmd](file:///C:/Users/Bryan/MENJIVAR/ops/SYNC_PORTAPACK_SD_CARD.cmd)) to copy the **216 50-state street-level `/OSM/` tiles**, **8.1 MB high-res `world_map.bin` + `world_map_2048.bin`**, **76 MB `icao24.db` aircraft database**, and all 50-state `/GEO_RF/` presets onto your card!
