<p align="center">
  <img src="docs/hornet1/hornet1_emblem.png" alt="HORNET-1 Tactical RF" width="240"/>
</p>

<h1 align="center">HORNET-1 — Tactical Open-Source PortaPack Mayhem Firmware</h1>

<p align="center">
  <b>50-State Emergency RF Suite · Multi-Band IoT Detection &amp; Control · 48-ch CCTV Vision · Live Moving GPS · Hardware Fail-Closed [SAFE] Interlock</b><br/>
  Built on <a href="https://github.com/portapack-mayhem/mayhem-firmware">PortaPack Mayhem</a> (GPLv2) for HackRF One / PortaPack H1/H2.
</p>

---

## Verified On-Hardware Screenshots (`HackRF R9 + PortaPack H1`)

| Boot Splash | Tactical Home (`[SAFE]`) | 50-State Emergency RX | Visual SOS Beacon (Zero TX) |
|:---:|:---:|:---:|:---:|
| ![Splash](docs/hornet1/screen_splash.png) | ![Home](docs/hornet1/screen_home.png) | ![Emergency](docs/hornet1/screen_emergency.png) | ![SOS](docs/hornet1/screen_sos_beacon.png) |

| 50-State SAME/EAS Monitor | 48-ch CCTV Vision | Live Moving GPS + APRS | 14-Band IoT Ops Matrix |
|:---:|:---:|:---:|:---:|
| ![SAME](docs/hornet1/screen_same_alert.png) | ![CCTV](docs/hornet1/screen_cctv_vision.png) | ![GPS Live](docs/hornet1/screen_gps_live.png) | ![IoT Ops](docs/hornet1/screen_iot_ops.png) |

---

## Key Capabilities

### 1. Tactical HORNET-1 Visual Identity
- **Obsidian & Amber-Gold Instrument Theme (`ThemeMsi` / `HORNET-1 Tactical`):** High-contrast matte obsidian (`#08080A`), tungsten text, molten amber, and strike gold (`#FFB800`) optimized for daylight & night-vision readability.
- **Hornet Thermal Waterfall (`gradient.cpp` + `/WATERFALLS/HORNET1.TXT`):** Obsidian -> Charcoal Ember -> Burning Amber -> Strike Gold -> White-Gold RF waterfall.
- **15 FPS Dual Animated Lightbars & Pixel Hornet Titlebar:** Top & bottom 54-step cosine-eased amber-gold lightbars + `80×16` Hornet silhouette titlebar (`HORNET-1 / TACTICAL RF`) + `240×304` custom boot splash (`HORNET1_SPLASH.BMP`).
- **Symmetrical 5×2 Tactical Home Menu:** Stripped 15 arcade games, novelty toys, and duplicate apps (`sstvrx`/`sstvtx`/`analogtv`/`antenna_length`) while keeping all **125 tactical RF apps** cleanly categorized across `Receive`, `Transmit`, `Transceiver`, and `Utilities`.

### 2. Hardware Fail-Closed `[SAFE]` TX Interlock & Expanded `BandGuard` (`radio.cpp`)
- **Boots into `[SAFE]` (`DISARMED`) every time:** Hard-gated at the lowest RF hardware layer (`radio.cpp`), refusing PA, TX VGA, and `radio::enable()` unless explicitly armed (`txarm`) for authorized lab testing or genuine life-safety emergencies.
- **Expanded `BandGuard` Hard-Block Shield (blocks TX even when armed):**
  - Aviation VHF & Air Guard (`108–137 MHz`, `121.5 MHz`)
  - Military Aviation & SAR Guard (`225–300 MHz`, `243.0 MHz`)
  - VHF/UHF Police, Fire, EMS & DHS NIFOG Mutual Aid (`150.775–156.0 MHz`, `450.0–462.525 MHz`, `462.75–470.0 MHz`)
  - Marine VHF Ch 16, NOAA Weather Radio WX1–WX7 & NIFC Federal Fire (`156–174 MHz`)
  - EPIRB / COSPAS-SARSAT 406 MHz (`406.0–406.1 MHz`)
  - 700/800 MHz P25 Public Safety, FirstNet & Cellular (`758–869 MHz`)
  - Aviation DME/ADS-B (`960–1215 MHz`), GPS L1/L2 & GLONASS (`1215–1610 MHz`)
- **60-Second Continuous-TX Watchdog & Quiet TX LED.**

### 3. All-50-States Emergency & Grid-Down Suite
- **`Emergency` (`emg_hub`, `Receive` pos 0 — 100% RX-ONLY):** 32 nationwide presets across `NOAA WX` (all 7 NWS channels with 1-tap auto-lock), `GUARD` (`121.5`/`243.0 AM`, Marine Ch 16/22A, CAP SAR, NASAR, 406 EPIRB), `INTEROP` (DHS NIFOG VCALL/VTAC/UCALL/UTAC/7CALL/8CALL + NIFC Wildfire Air Guard), and `OFFGRID` (FRS/GMRS/MURS/CB/Ham) + live rolling dB bargraph + zero-TX visual Morse `SOS LED` strobe.
- **`SAME Alert` (`same_rx`, `Receive` pos 1 — 100% RX-ONLY):** 50-state NWS Weather Radio SAME/EAS monitor with 1-tap strongest-tower `AUTO NWS` lock, audio FFT detector for 1050 Hz Warning Alarm Tones & 1562/2083 Hz SAME bursts, `/LOGS/SAME_ALERTS.TXT`, and 14-code NWS event reference (`TOR`, `FFW`, `HUW`, `EVI`, `CEM`, `CAE`, `TSW`, etc.).
- **`EmgComms` (`emg_comms`, `Transceiver` pos 0):** Unified 2-way emergency voice PTT (FRS/GMRS Ch1/3/20, MURS Ch1, 2m/70cm Simplex, CB Ch9) + 2-way US `144.390 MHz` APRS text inbox & GPS-tagged emergency message presets (strictly locked behind `[SAFE]` interlock).
- **`GeoTune` (`geo_profile`, `Utilities` pos 0):** Offline 50-state + DC county RF auto-tuner.

### 4. Multi-Band IoT & Smart Device Detection + Control
- **`IoT Ops` (`iot_ops`, `Transceiver` pos 1):** 14-band US IoT RF matrix & auto-sweep (`303.8M` fans, `315M` gates/plugs, `318M` Linear, `345M` Honeywell/2GIG/Vivint alarms, `390M` garages, `418M` blinds, `433.92M` smart plugs/Sonoff/doorbells, `908.42M` US Z-Wave, `915M` ISM/meters/LoRa, `2.4G` BLE/Matter + Zigbee/Thread Ch 11/15/20/25) + CSV logging + interlock-gated EV1527/PT2262 OOK smart-plug controller.
- **`hornet1_companion/iot_control_hub.py`:** Authorized LAN (mDNS/Zeroconf, SSDP/UPnP, TP-Link Kasa, Shelly, Tasmota, WLED, Roku, ARP/OUI) + BLE Smart Device & AirTag/Tracker proximity radar + GATT inspector Web UI (`:8795`).

### 5. Reconnaissance, Video, Satellites & Live Moving GPS
- **`CCTV Vision` (`cam_vision`, `Receive` pos 2):** 48-channel wireless analog CCTV & FPV receiver (`2.4G`, `1.2G` LawMate, `900M`, `TV/Coax`, `5.8G`) with smart signal-lock auto-scan, `BW`/`NVG`/`FLIR`/`INV` palettes, HSync tune, and BMP frame capture.
- **`GPS Live` (`gps_live`, `Receive` pos 3):** Live moving own-GPS heading arrow, Auto-Follow, 12-point breadcrumb trail, `/GPS/LIVE_TRACK.CSV` logging, and built-in live RF APRS target tracker (`144.390` US / `144.800` EU / `145.825` ISS) with distance & bearing.
- **Deduplicated SSTV:** Clean single `SSTV RX` (`sstv_view`) and `SSTV TX` (`sstv_cast`).

---

## Quick Flash (Prebuilt Release)

1. Download **`HORNET1_OCI.ppfw.tar`** and **`HORNET1_SPLASH.BMP`** from [Releases](../../releases/latest) and verify against `SHA256SUMS.txt`.
2. Copy `HORNET1_SPLASH.BMP` to `/splash.bmp` on your PortaPack microSD card and `HORNET1_OCI.ppfw.tar` to `/FIRMWARE/HORNET1_OCI.ppfw.tar`.
3. Copy the 50-state banks from `hornet1_sd_presets/` onto your microSD card.
4. On your PortaPack: **Utilities -> Flash Utility -> `HORNET1_OCI.ppfw.tar`**.

## Building From Source

Requires ARM GCC **9.2.1** (`arm-none-eabi-gcc 9.2.1`):

```bash
export PATH="/path/to/gcc-arm-none-eabi-9-2019-q4-major/bin:$PATH"
./mbt build --device hackrf
```

Outputs are generated in `build/firmware/portapack-mayhem_OCI.ppfw.tar` and `build/firmware/portapack-mayhem-firmware.bin`.

---

## Legal Notice & Responsible Use

> **Strictly comply with all applicable RF laws (FCC Part 15/95/97 or local equivalents).**
> Passive RF reception is legal in most jurisdictions; transmitting without authorization or on protected/emergency frequencies is illegal. Keep the device in `[SAFE]` (`DISARMED`) mode at all times except during authorized laboratory testing (e.g., into a 50-ohm dummy load or on your own license-free equipment) or genuine life-safety emergencies where normal communications are unavailable.

## License

Released under the **GNU General Public License v2.0 (GPLv2)**, matching upstream [PortaPack Mayhem](https://github.com/portapack-mayhem/mayhem-firmware).
