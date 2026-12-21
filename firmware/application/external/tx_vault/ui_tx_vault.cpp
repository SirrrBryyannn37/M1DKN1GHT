/*
 * M1DKN1GHT All-RF Arsenal Hub - 1-Tap Master Launcher for ALL 135 RX, TX & RTX Tools
 */
#include "ui_tx_vault.hpp"
#include "radio.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <cstdio>

namespace ui::external_app::tx_vault {

static constexpr uint8_t kNumCats = 12;

static const char* cat_name(uint8_t c) {
    if (c == 0) return "2-WAY LISTEN + TX";
    if (c == 1) return "REMOTES & SUBG TX";
    if (c == 2) return "BLE & BENCH NOISE";
    if (c == 3) return "PAGERS & MORSE TX";
    if (c == 4) return "AIR & GPS SIM TX";
    if (c == 5) return "MEDIA & REPLAY TX";
    if (c == 6) return "BUG/CAM/TAG HUNT";
    if (c == 7) return "BLE & GPS MAPS";
    if (c == 8) return "SENSORS & SUBG RX";
    if (c == 9) return "PLANES & SHIPS RX";
    if (c == 10) return "SPECTRUM & VOICE";
    return "SAT & DIGITAL RX";
}

static const char* cat_btn(uint8_t c) {
    if (c == 0) return "RTX";
    if (c == 1) return "SUBT";
    if (c == 2) return "JAM";
    if (c == 3) return "PKTT";
    if (c == 4) return "GPST";
    if (c == 5) return "MEDT";
    if (c == 6) return "TSCM";
    if (c == 7) return "BLER";
    if (c == 8) return "SUBR";
    if (c == 9) return "AIRR";
    if (c == 10) return "SPEC";
    return "DIGI";
}

static constexpr VaultTool kTools[] = {
    // Cat 0: ALL 2-Way RTX Transceivers (18)
    {"NL TX Forge",   "tx_forge",       "CW/FM/AM/Noise/OOK Lab TX+RX Mon",  0, 2},
    {"SigFinger RTX", "rf_finger",      "256-Bin FFT ID + Matched ISM TX",   0, 2},
    {"IoT MatrixRTX", "smart_audit",    "16-Ch Zigbee+LoRa+ZWave+OOK RTX",   0, 2},
    {"RFID Copy->TX", "rfid_ops",       "Copy Badge IQ->Vault->TX/Loop RTX", 0, 2},
    {"Keyfob CopyTX", "auto_guard",     "Copy Keyfob IQ->TX + RollJam Grd",  0, 2},
    {"NL SubG RTX",   "subghz_rtx",     "SubGHz Sniff+GPS->Clone/Fuzz RTX",  0, 2},
    {"NL Pkt RTX",    "pkt_rtx",        "POCSAG/Tone/CW/AFSK 2-Way RTX",     0, 2},
    {"NL FSK/TPMS",   "fsk_rtx",        "TPMS Clone+RTTY+CC1101 2-FSK RTX",  0, 2},
    {"AutoSnatch",    "auto_snatch",    "Close-Call Auto-Snatch IQ->TX RTX", 0, 2},
    {"NL Bench TRX",  "lab_trx",        "ISM CW/FM/AM/OOK Loopback TRX",     0, 2},
    {"NL BLE Lab",    "ble_lab",        "BLE RX+GPS + Clone/Beacon TRX",     0, 2},
    {"SnapReplay IQ", "snap_replay",    "1-Screen IQ Capture + Replay RTX",  0, 2},
    {"SubGHz Chat",   "subghz_chat",    "Encrypted 2-Way SubGHz Text Chat",  0, 2},
    {"2-Way EMG",     "emg_comms",      "PTT Voice + APRS 2-Way Comms",      0, 2},
    {"KISS TNC",      "kiss_tnc",       "AX.25 / APRS USB Packet Modem",     0, 2},
    {"IoT Ops TRX",   "iot_ops",        "Smart Device Scan + OOK Control",   0, 2},
    {"BLE Radar",     "ble_radar",      "2D BLE Proximity + Lab Beacon",     0, 2},
    {"Mic Voice TRX", "microphone",     "FM/AM/SSB 2-Way Voice Radio",       0, 2},

    // Cat 1: Sub-GHz TX (11)
    {"Flipper .SUB",  "flippertx",      "Replay Flipper Zero .sub Captures", 1, 1},
    {"PulseForge",    "pulse_forge",    "Visual OOK Waveform Editor + TX",   1, 1},
    {"OOK Editor",    "ook_editor",     "Create & Edit .OOK Key Payloads",   1, 1},
    {"OOK Brute",     "ookbrute",       "De Bruijn / Fixed-Code Sweeper",    1, 1},
    {"OOK Encoders",  "ooktx",          "Built-in Sub-GHz Key Encoders",     1, 1},
    {"KeeLoq TX",     "keeloqtx",       "KeeLoq Rolling-Code Lab TX",        1, 1},
    {"SecPlus TX",    "secplustx",      "Security+ Garage Protocol Lab TX",  1, 1},
    {"Keyfob TX",     "keyfob",         "Automotive Keyfob Bench TX",        1, 1},
    {"Univ Remote",   "remote",         "Universal Sub-GHz Remote TX",       1, 1},
    {"BHT Gate TX",   "bht_tx",         "BHT Barrier / Gate Control TX",     1, 1},
    {"TPMS Sim TX",   "tpmstx",         "Tire Pressure Sensor Bench Sim",    1, 1},

    // Cat 2: BLE / Jammer / Sweeper TX (9)
    {"BLE Adv TX",    "bletx",          "Custom BLE Packet Advertiser",      2, 1},
    {"BLE Spam Lab",  "blespam",        "BLE Pair Popup Stress Tester",      2, 1},
    {"Multi Jammer",  "jammer",         "Multi-Band Lab Noise Sweeper",      2, 1},
    {"Jam Scope",     "jam_scope",      "Visual Band Sweeper & Noise Gen",   2, 1},
    {"SweepGen",      "sweep_gen",      "Visual RF Sweep Signal Generator",  2, 1},
    {"SigGen CW/FM",  "siggen",         "Bench CW/Sine/Noise Generator",     2, 1},
    {"Freq Hopper",   "hopper",         "Multi-Freq Carrier Hopper TX",      2, 1},
    {"TouchTunes",    "touchtune",      "TouchTunes Remote Protocol TX",     2, 1},
    {"OOK Alert TX",  "cvs_spam",       "ISM OOK Button/Pager Bench TX",     2, 1},

    // Cat 3: Packet / Pager / Morse TX (12)
    {"POCSAG TX",     "pocsag_tx",      "512/1200/2400 Pager Bench TX",      3, 1},
    {"FLEX Pager TX", "flex_tx",        "FLEX Paging Protocol Bench TX",     3, 1},
    {"APRS Packet",   "aprs_tx",        "AX.25 APRS Position/Message TX",    3, 1},
    {"P25 Digital",   "p25_tx",         "P25 Trunked Digital Frame TX",      3, 1},
    {"RTTY Baudot",   "rtty_tx",        "Radioteletype FSK Text TX",         3, 1},
    {"Morse CW TX",   "morseradiotx",   "CW/FM/AM Morse Keyer & Beacon",     3, 1},
    {"RF Calculator", "rf_calc",        "Wavelength/FSPL/dBm/Ant RF Calc",   3, 0},
    {"2-Tone Pager",  "two_tone_pager", "Quick-Call II Two-Tone Alert TX",   3, 1},
    {"MDC-1200 TX",   "mdc_tx",         "MDC-1200 PTT ID Packet TX",         3, 1},
    {"SAME/EAS Lab",  "same_tx",        "NOAA SAME Header Shielded Sim",     3, 1},
    {"Coaster Pgr",   "coasterp",       "Restaurant Coaster Pager Lab TX",   3, 1},
    {"LGE RFM69",     "lge",            "RFM69 / LGE Sub-GHz Packet TX",     3, 1},

    // Cat 4: Aviation / GPS Sim TX (6)
    {"GPS L1 Sim",    "gpssim",         "GPS C/A Constellation Bench Sim",   4, 1},
    {"ADS-B 1090",    "adsbtx",         "Mode-S ADS-B Bench Frame Sim",      4, 1},
    {"Phantom Sky",   "phantom_sky",    "2D Flight Path ADS-B Lab Sim",      4, 1},
    {"EPIRB Bench",   "epirb_tx",       "406MHz Beacon Shielded Sim",        4, 1},
    {"VOR Nav Sim",   "vor_tx",         "Aviation VOR Radial Bench Sim",     4, 1},
    {"LCR Sign TX",   "lcr",            "AFSK Sign Protocol Bench TX",       4, 1},

    // Cat 5: Media / Waterfall / Replay TX (6)
    {"SSTV Cast",     "sstv_cast",      "Color Test-Card & BMP SSTV TX",     5, 1},
    {"SpecPainter",   "spainter",       "Draw Text/Images on Waterfall",     5, 1},
    {"TouchPaint",    "touch_paint",    "Live Finger-Draw RF Waterfall",     5, 1},
    {"RDS FM TX",     "rdstx",          "FM Broadcast RDS Text Lab TX",      5, 1},
    {"Soundboard",    "soundboard",     "WAV Audio Clip FM/AM Lab TX",       5, 1},
    {"IQ Replay",     "replay",         "Replay Saved C16/C8 IQ Files",      5, 1},

    // Cat 6: TSCM / Anti-Sniff / Cam RX (15)
    {"Spec Watch",    "spec_watch",     "24/7 Baseline RF Anomaly Sentinel", 6, 0},
    {"Cell/GNSS Wat", "cell_watch",     "IMSI/2G Anomaly + GPS L1 Spoof RX", 6, 0},
    {"Convoy Tail",   "convoy_watch",   "BLE+TPMS Follower >150m Alert RX",  6, 0},
    {"RF Geiger",     "rf_geiger",      "Hot/Cold Sonar & BLE MAC Locator",  6, 0},
    {"Threat Sweep",  "threat_sweep",   "1-Tap Hotel/Car Bug+GPS Sweep",     6, 0},
    {"BugSweep TSCM", "bug_sweep",      "6-Profile Covert Bug+GPS Finder",   6, 0},
    {"OpsecGuard",    "opsec_guard",    "6-Band TSCM + BLE Tail+GPS Shield", 6, 0},
    {"Wi-Fi / Cams",  "wifi_audit",     "Hidden WiFi Cam + Jammer + GPS",    6, 0},
    {"CCTV Vision",   "cam_vision",     "Analog 1.2/2.4/5.8G CCTV Receiver", 6, 0},
    {"FPV Detect",    "fpv_detect",     "5.8GHz FPV Video Bug Detector",     6, 0},
    {"RF Sentry",     "rf_sentry",      "Unattended RF Tripwire Logger",     6, 0},
    {"Fox Hunt",      "foxhunt_rx",     "Directional Transmitter Finder",    6, 0},
    {"RF Radar",      "rf_radar",       "360-Deg Directional Bearing Radar", 6, 0},
    {"Drone Watch",   "drone_watch",    "UAV / Drone Telemetry Detector",    6, 0},
    {"Panic Wipe",    "panic_wipe",     "OPSEC Clean-Room SD Sanitizer",     6, 0},

    // Cat 7: BLE / Wardrive / GPS Map RX (10)
    {"Wardrive HUD",  "wardrive_hud",   "BLE MAC + Peak-RSSI GPS Logger",    7, 0},
    {"Sensor Map",    "sensor_map",     "BLE/TPMS/SubG GeoMap + Peak GPS",   7, 0},
    {"BLE Rx",        "blerx",          "Built-in BLE Advertising Scanner",  7, 0},
    {"NRF24 Sniff",   "nrf_rx",         "2.4GHz NRF24 Wireless Sniffer",     7, 0},
    {"MouseScope",    "mouse_scope",    "2.4GHz HID & Drone Heatmap",        7, 0},
    {"WardriveMap",   "wardrivemap",    "Offline Map View of Wardrive CSV",  7, 0},
    {"GPS Live",      "gps_live",       "Live Own-GPS + APRS Target Map",    7, 0},
    {"FoxMap",        "rf_map",         "DF Bearing & RF Triangulation Map", 7, 0},
    {"AutoState",     "auto_state",     "US State Auto-Frequency Loader",    7, 0},
    {"GeoTune",       "geo_profile",    "US State/County/Town Geo Profile",  7, 0},

    // Cat 8: Sub-GHz / IoT / Sensor RX (13)
    {"SubGhzD",       "subghzd",        "Live Sub-GHz Protocol Decoder",     8, 0},
    {"ProtoView",     "protoview",      "Raw Bitstream Protocol Analyzer",   8, 0},
    {"WaveLab Scope", "wave_lab",       "Sub-GHz Digital Oscilloscope",      8, 0},
    {"Signal ID",     "signal_id",      "Auto Signal Modulation Identifier", 8, 0},
    {"SigHunter",     "signal_hunter",  "Auto Peak Signal Trigger Hunter",   8, 0},
    {"TPMS RX",       "tpmsrx",         "Vehicle Tire Sensor Decoder",       8, 0},
    {"Tire Watch",    "tire_watch",     "2D Vehicle Arrival TPMS Radar",     8, 0},
    {"Weather RX",    "weather",        "433MHz Weather Station Decoder",    8, 0},
    {"ERT Utility",   "ert",            "900MHz Smart Utility Meter RX",     8, 0},
    {"WMBus RX",      "wmbus_rx",       "Wireless M-Bus Utility Decoder",    8, 0},
    {"Detector RX",   "detector_rx",    "General RF Activity Detector",      8, 0},
    {"SubCar RX",     "subcarrx",       "FM SCA Subcarrier Receiver",        8, 0},
    {"Capture IQ",    "capture",        "Wideband Raw C16/C8 IQ Recorder",   8, 0},

    // Cat 9: Aviation / Maritime / Sonde RX (11)
    {"SkyRadar ADSB", "sky_radar",      "Live 2D ADS-B Aircraft Radar Map",  9, 0},
    {"ADS-B RX",      "adsbrx",         "1090MHz Mode-S Flight Decoder",     9, 0},
    {"ACARS RX",      "acars_rx",       "VHF Aviation ACARS Text Decoder",   9, 0},
    {"VDL2 Air",      "vdl2_rx",        "VHF Digital Link 2 Air Decoder",    9, 0},
    {"VOR RX",        "vor_rx",         "Aviation VOR Navigation Receiver",  9, 0},
    {"SeaRadar AIS",  "sea_radar",      "Live 2D Maritime AIS Ship Radar",   9, 0},
    {"AIS Boats",     "ais_rx",         "162MHz Marine AIS Vessel Decoder",  9, 0},
    {"EPIRB RX",      "epirb_rx",       "406MHz Distress Beacon Decoder",    9, 0},
    {"Radiosonde",    "radiosonde",     "400MHz Weather Balloon Tracker",    9, 0},
    {"Horus Sonde",   "horus_rx",       "Horus 4FSK Balloon Decoder",        9, 0},
    {"SatImage",      "sat_image",      "Weather Satellite False-Color RX",  9, 0},

    // Cat 10: Spectrum / Scanner / Voice RX (14)
    {"M1dSpec",    "ghost_spec",     "2D Color Waterfall + Audio RX",     10, 0},
    {"Looking Glass", "lookingglass",   "Ultra-Wideband 6GHz Sweeper",       10, 0},
    {"Spec Analyzer", "spec_an",        "Calibrated Spectrum Analyzer",      10, 0},
    {"Recon Scanner", "recon",          "Multi-List High-Speed RF Recon",    10, 0},
    {"Scanner",       "scanner",        "Frequency Manager Bank Scanner",    10, 0},
    {"Search RX",     "search",         "Close-Call Instant Freq Finder",    10, 0},
    {"VoiceScan",     "voice_scan",     "Analog Voice Bank Scanner",         10, 0},
    {"Analog Audio",  "audio",          "AM/NFM/WFM/SSB Audio Receiver",     10, 0},
    {"FM Radio",      "fmradio",        "Broadcast FM Stereo/RDS Radio",     10, 0},
    {"Level Meter",   "level",          "High-Speed RSSI S-Meter / DF",      10, 0},
    {"Time Sink",     "time_sink",      "Baseband Time-Domain Oscilloscope", 10, 0},
    {"Emergency Hub", "emg_hub",        "All-50-States Emergency RF Hub",    10, 0},
    {"SAME WX Alert", "same_rx",        "NOAA SAME / EAS Weather Alerts",    10, 0},
    {"2-Tone RX",     "two_tone_rx",    "Fire/EMS Quick-Call Tone Decoder",  10, 0},

    // Cat 11: Digital Modes / Sat / Ops Utils (18)
    {"PageFeed",      "page_feed",      "Color-Coded POCSAG Dispatch Feed",  11, 0},
    {"POCSAG RX",     "pocsag",         "Built-in POCSAG Pager Decoder",     11, 0},
    {"FLEX RX",       "flex_rx",        "900MHz FLEX Pager Decoder",         11, 0},
    {"APRS RX",       "aprs_rx",        "144.39MHz APRS Packet Decoder",     11, 0},
    {"AFSK RX",       "afsk_rx",        "Bell-202 AFSK Digital Decoder",     11, 0},
    {"RTTY RX",       "rtty_rx",        "Baudot RTTY Radioteletype RX",      11, 0},
    {"TETRA RX",      "tetra_rx",       "TETRA Digital Trunked Receiver",    11, 0},
    {"Morse RX",      "morse_radio",    "CW Morse Radio Audio Decoder",      11, 0},
    {"FT8 RX",        "ft8_rx",         "HF/VHF Weak-Signal FT8 Decoder",    11, 0},
    {"WSPR RX",       "wspr_rx",        "Weak-Signal Propagation Decoder",   11, 0},
    {"RDS RX",        "rds_rx",         "FM Broadcast RDS Data Decoder",     11, 0},
    {"NOAA APT",      "noaaapt_rx",     "137MHz Weather Satellite Imager",   11, 0},
    {"WeFax RX",      "wefax_rx",       "HF Weather Fax Chart Receiver",     11, 0},
    {"SSTV View",     "sstv_view",      "Live Color SSTV Picture Receiver",  11, 0},
    {"M1dDeck",    "ops_profile",    "1-Tap Stealth/Field/TSCM Presets",  11, 0},
    {"EntropyGen",    "entropy_gen",    "RF-Noise Hardware TRNG Key/MAC",    11, 0},
    {"AntGuide",      "ant_guide",      "Antenna Length & Gain Calculator",  11, 0},
    {"SD Over USB",   "sdusb",          "Mount PortaPack SD on PC USB",      11, 0},
};

static constexpr size_t kTotalTools = sizeof(kTools) / sizeof(kTools[0]);

static size_t count_in_cat(uint8_t cat) {
    size_t n = 0;
    for (size_t i = 0; i < kTotalTools; ++i) {
        if (kTools[i].cat == cat) ++n;
    }
    return n;
}

static const VaultTool* get_in_cat(uint8_t cat, size_t idx) {
    size_t n = 0;
    for (size_t i = 0; i < kTotalTools; ++i) {
        if (kTools[i].cat == cat) {
            if (n == idx) return &kTools[i];
            ++n;
        }
    }
    return nullptr;
}

void TxVaultCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{6, 9, 16};
    const ui::Color hdr_bg{10, 24, 54};
    const ui::Color card{10, 16, 30};
    const ui::Color gold{92, 212, 255};
    const ui::Color amber{28, 136, 255};
    const ui::Color red{255, 58, 68};
    const ui::Color grn{0, 232, 136};
    const ui::Color cyan{80, 224, 255};
    const ui::Color dim{112, 148, 204};

    painter.fill_rectangle(r, bg);

    // Header (y=0..22)
    painter.fill_rectangle({r.left(), r.top(), r.width(), 22}, hdr_bg);
    painter.draw_hline({r.left(), r.top() + 22}, r.width(), armed_ ? red : amber);
    char hbuf[38];
    const size_t cnt = count_in_cat(cat_);
    std::snprintf(hbuf, sizeof(hbuf), "%s (%u/%u)", cat_name(cat_),
                  static_cast<unsigned>(cnt), static_cast<unsigned>(kTotalTools));
    painter.draw_string({r.left() + 6, r.top() + 7}, ui::font::fixed_5x8, gold, hdr_bg, hbuf);

    const char* badge = armed_ ? "[ARMED]" : (has_flag_ ? "[SAFE]" : "[NOFLG]");
    const ui::Color bcol = armed_ ? red : (has_flag_ ? grn : amber);
    painter.draw_string({r.left() + 186, r.top() + 7}, ui::font::fixed_5x8, bcol, hdr_bg, badge);

    // 2-Row Compact Tab Strip (Row 1: RTX + 5 TX tabs, Row 2: 6 RX tabs) y=24..54
    for (uint8_t c = 0; c < kNumCats; ++c) {
        const uint8_t row_i = c / 6u;
        const uint8_t col_i = c % 6u;
        const int16_t tx = static_cast<int16_t>(r.left() + 2 + col_i * 39);
        const int16_t ty = static_cast<int16_t>(r.top() + 25 + row_i * 15);
        const ui::Color tbg = (c == cat_) ? ui::Color{16, 48, 108} : ui::Color{10, 16, 30};
        const ui::Color tc = (c == cat_) ? gold : ((c == 0) ? cyan : ((c < 6) ? amber : grn));
        painter.fill_rectangle({tx, ty, 37, 13}, tbg);
        painter.draw_rectangle({tx, ty, 37, 13}, (c == cat_) ? gold : ui::Color{24, 62, 136});
        painter.draw_string({static_cast<ui::Coord>(tx + 3), static_cast<ui::Coord>(ty + 3)},
                            ui::font::fixed_5x8, tc, tbg, cat_btn(c));
    }

    // Tool List (7 visible rows, y=58..184)
    constexpr size_t kVis = 7;
    size_t start = 0;
    if (sel_ >= kVis) start = sel_ - (kVis - 1);

    for (size_t row = 0; row < kVis; ++row) {
        const size_t idx = start + row;
        if (idx >= cnt) break;
        const VaultTool* t = get_in_cat(cat_, idx);
        if (!t) break;
        const int16_t ry = static_cast<int16_t>(r.top() + 58 + row * 18);
        const bool is_sel = (idx == sel_);
        const ui::Color rbg = is_sel ? ui::Color{14, 38, 86} : bg;
        painter.fill_rectangle({r.left() + 4, ry, 232, 17}, rbg);
        if (is_sel) painter.draw_rectangle({r.left() + 4, ry, 232, 17}, gold);

        const char* ktag = (t->kind == 2) ? "[RTX]" : ((t->kind == 1) ? "[TX] " : "[RX] ");
        const ui::Color kcol = (t->kind == 2) ? cyan : ((t->kind == 1) ? red : grn);
        painter.draw_string({r.left() + 8, static_cast<ui::Coord>(ry + 4)}, ui::font::fixed_5x8,
                            kcol, rbg, ktag);
        painter.draw_string({r.left() + 44, static_cast<ui::Coord>(ry + 4)}, ui::font::fixed_5x8,
                            is_sel ? gold : ui::Color::white(), rbg, t->name);
        painter.draw_string({r.left() + 146, static_cast<ui::Coord>(ry + 4)}, ui::font::fixed_5x8,
                            dim, rbg, t->id);
    }

    // Selected Tool Detail Card (y=190..240)
    painter.fill_rectangle({r.left() + 4, r.top() + 190, 232, 50}, card);
    painter.draw_rectangle({r.left() + 4, r.top() + 190, 232, 50}, amber);
    const VaultTool* sel_t = get_in_cat(cat_, sel_);
    if (sel_t) {
        char tbuf[40];
        const char* kl = (sel_t->kind == 2) ? "2-WAY RTX" : ((sel_t->kind == 1) ? "TX TOOL" : "PASSIVE RX");
        std::snprintf(tbuf, sizeof(tbuf), "%s  [%s]", sel_t->name, kl);
        painter.draw_string({r.left() + 10, r.top() + 196}, ui::font::fixed_5x8, gold, card, tbuf);
        painter.draw_string({r.left() + 10, r.top() + 211}, ui::font::fixed_5x8, ui::Color::white(), card, sel_t->desc);
        painter.draw_string({r.left() + 10, r.top() + 226}, ui::font::fixed_5x8,
                            (sel_t->kind == 0) ? grn : (armed_ ? red : cyan), card,
                            (sel_t->kind == 0) ? "100% PASSIVE RX - TAP [OPEN]"
                                               : (armed_ ? "TX ARMED - TAP [OPEN] TO RUN"
                                                         : "SAFE LOCKED - TAP [ARM?] FOR TX"));
    }

    // Footer status (y=244..258)
    painter.draw_string({r.left() + 6, r.top() + 247}, ui::font::fixed_5x8, dim, bg, msg_);
}

TxVaultView::TxVaultView(ui::NavigationView& nav) : nav_{nav} {
    add_children({&canvas, &btn_cat, &btn_prev, &btn_next, &btn_open, &btn_arm});

    btn_cat.on_select = [this](ui::Button&) {
        cat_ = static_cast<uint8_t>((cat_ + 1u) % kNumCats);
        sel_ = 0;
        refresh();
    };
    btn_prev.on_select = [this](ui::Button&) {
        const size_t n = cat_count();
        if (n > 0) sel_ = (sel_ == 0) ? (n - 1) : (sel_ - 1);
        refresh();
    };
    btn_next.on_select = [this](ui::Button&) {
        const size_t n = cat_count();
        if (n > 0) sel_ = (sel_ + 1) % n;
        refresh();
    };
    btn_open.on_select = [this](ui::Button&) { launch_selected(); };
    btn_arm.on_select = [this](ui::Button&) { toggle_arm(); };

    refresh();
}

void TxVaultView::focus() { btn_open.focus(); }

size_t TxVaultView::cat_count() const { return count_in_cat(cat_); }

const VaultTool* TxVaultView::selected_tool() const { return get_in_cat(cat_, sel_); }

bool TxVaultView::on_encoder(const ui::EncoderEvent delta) {
    const size_t n = cat_count();
    if (n == 0) return false;
    if (delta > 0) sel_ = (sel_ + 1) % n;
    else sel_ = (sel_ == 0) ? (n - 1) : (sel_ - 1);
    refresh();
    return true;
}

bool TxVaultView::on_key(const ui::KeyEvent key) {
    const size_t n = cat_count();
    if (n == 0) return false;
    if (key == ui::KeyEvent::Up) {
        sel_ = (sel_ == 0) ? (n - 1) : (sel_ - 1);
        refresh();
        return true;
    }
    if (key == ui::KeyEvent::Down) {
        sel_ = (sel_ + 1) % n;
        refresh();
        return true;
    }
    if (key == ui::KeyEvent::Right) {
        cat_ = static_cast<uint8_t>((cat_ + 1u) % kNumCats);
        sel_ = 0;
        refresh();
        return true;
    }
    if (key == ui::KeyEvent::Left) {
        cat_ = (cat_ == 0) ? (kNumCats - 1) : static_cast<uint8_t>(cat_ - 1);
        sel_ = 0;
        refresh();
        return true;
    }
    return false;
}

void TxVaultView::launch_selected() {
    const VaultTool* t = selected_tool();
    if (!t) return;
    status_msg_ = "LAUNCHING SELECTED TOOL...";
    refresh();
    ui::request_deferred_app_launch(t->id);
}

void TxVaultView::toggle_arm() {
    if (radio::tx_armed()) {
        radio::tx_disarm();
        status_msg_ = "TX DISARMED -> [SAFE] LOCKED";
        refresh();
        return;
    }
    if (!radio::tx_flag_present()) {
        status_msg_ = "NEED SD /SETTINGS/TX_ARM.FLAG";
        refresh();
        return;
    }
    radio::tx_arm();
    status_msg_ = radio::tx_armed() ? "TX ARMED FOR LAB SESSION!" : "ARM REFUSED BY GUARD";
    refresh();
}

void TxVaultView::refresh() {
    btn_cat.set_text(cat_btn(cat_));
    btn_arm.set_text(radio::tx_armed() ? "SAFE!" : "ARM?");
    canvas.set_state(cat_, sel_, radio::tx_armed(), radio::tx_flag_present(), status_msg_);
}

}  // namespace ui::external_app::tx_vault
