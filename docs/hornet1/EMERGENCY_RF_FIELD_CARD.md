# HORNET-1 — All-50-States Emergency & Grid-Down RF Field Card

> **Strictly RX-ONLY unless licensed/lawfully authorized.** Keep PortaPack in `[SAFE]` (`DISARMED`) mode so accidental RF transmit on distress frequencies is physically impossible.

## 1. Fastest On-Device Launch (`HORNET-1`)
- **Utilities -> `Emergency`** (`appstart emg_hub` / `ops rf emg`):
  - Tap **`NOAA WX`** -> auto-scans all 7 US National Weather Service channels (`162.400–162.550 MHz`) and auto-locks on the strongest local NWS weather/alert tower in **any of the 50 US states**.
  - Category filter (`ALL 50` / `NOAA WX` / `GUARD` / `INTEROP` / `OFFGRID`) -> live NFM & AM voice demodulation + rolling dB bargraph + carrier-hold `SCAN`.
  - Tap **`SOS LED`** -> full-screen high-visibility **Visual Morse `... --- ...` Strobe Beacon** (ZERO RF transmit).
- **Utilities -> `GeoTune`** (`appstart geo_profile`):
  - Offline **All 50 US States + DC** county/city RF database (**150 counties, 1,427 channels** on SD `/GEO_RF/`). Select your current state & county anywhere in the US for local Police/Fire/EMS/NOAA/Air/Marine presets with zero internet!
- **Receive -> `GPS Live`** (`appstart gps_live`):
  - Live moving own-GPS position + course-over-ground heading + breadcrumb trail + `/GPS/LIVE_TRACK.CSV` logging + live RF APRS (`144.390 MHz` nationwide US) tracking with distance & bearing.
- **Receive -> `CCTV Vision`** (`appstart cam_vision`):
  - 48 wireless analog CCTV & FPV channels (`2.4G`, `1.2G`, `900M`, `TV/Coax`, `5.8G`) with smart signal-lock auto-scan.

## 2. Nationwide All-50-States Emergency Frequencies (Always Active Coast-to-Coast)
| Band / Service | Frequency | Mode | Purpose |
|---|---|---|---|
| **NOAA Weather Radio** | `162.400, .425, .450, .475, .500, .525, .550 MHz` | NFM | All 7 NWS alert towers nationwide |
| **Civil Air Guard** | `121.500 MHz` | AM | International aviation distress / ELT |
| **Military SAR Guard** | `243.000 MHz` | AM | Military aviation / SAR distress |
| **Marine Ch 16 / 22A** | `156.800 / 157.100 MHz` | NFM | USCG maritime distress & safety broadcasts |
| **CAP / NASAR** | `148.150 / 155.160 MHz` | NFM | Civil Air Patrol & National Search and Rescue |
| **EPIRB / PLB** | `406.025 MHz` | NFM | Cospas-Sarsat 406 MHz satellite beacon burst |
| **DHS NIFOG VHF** | `155.7525` (`VCALL10`), `151.1375`, `154.4525`, `158.7375`, `159.4725` | NFM | Nationwide mutual-aid police/fire/EMS |
| **DHS NIFOG UHF** | `453.2125` (`UCALL40`), `453.4625`, `453.7125`, `453.8625` | NFM | Nationwide UHF mutual-aid |
| **DHS NIFOG 700/800** | `769.24375` (`7CALL50`), `851.0125` (`8CALL90`) | NFM | Nationwide 700/800 MHz mutual-aid |
| **NIFC Wildfire** | `168.625 MHz` (Air Guard), `168.050 / 168.200 / 168.600` | NFM | National wildfire air-ground & federal fire tac |
| **FRS / GMRS** | `462.5625` (Ch1), `462.6125` (Ch3 3-3-3), `462.6750` (Ch20) | NFM | Nationwide grid-down civilian comms |
| **MURS** | `151.820, 151.880, 151.940, 154.570, 154.600 MHz` | NFM | License-free VHF off-grid simplex |
| **CB Radio** | `27.065 MHz` (Ch9), `27.185 MHz` (Ch19) | AM | Nationwide highway emergency & trucker traffic |
| **Ham National Call** | `146.520 MHz` (2m), `446.000 MHz` (70cm), `144.390 MHz` (APRS) | NFM | Amateur radio nationwide simplex & GPS packet |
| **Meshtastic US** | `906.875 MHz` (LoRa LongFast) | LoRa | Off-grid US mesh text network |
| **Hurricane Watch HF** | `7.268 MHz` (LSB), `14.325 MHz` (USB), `14.300 MHz` (USB) | SSB | Nationwide / maritime HF disaster nets |

## 3. Pre-Loaded SD Banks (All 50 States)
- `/FREQMAN/NOAA_WEATHER_50STATES.TXT`
- `/FREQMAN/EMERGENCY_US_ALL.TXT`
- `/FREQMAN/GRID_DOWN_COMMS.TXT`
- `/FREQMAN/SATELLITES.TXT`
- `/FREQMAN/CCTV_WIRELESS.TXT`
- `/FREQMAN/GPS_TRACKERS.TXT`
- `/HOPPER/EMERGENCY_SCAN.PHOP`
- `/GEO_RF/` (150 US Counties across all 50 States + DC)
