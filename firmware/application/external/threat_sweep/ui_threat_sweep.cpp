/*
 * M1DKN1GHT Threat Sweep - 1-Tap Automated Hotel / Airbnb / Car Counter-Surveillance Sweep
 */
#include "ui_threat_sweep.hpp"

#include "baseband_api.hpp"
#include "file.hpp"
#include "file_path.hpp"
#include "portapack.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <cstdio>
#include <cstring>

using namespace portapack;

namespace ui::external_app::threat_sweep {

static void load_home_gps(float& lat_io, float& lon_io, bool& ok_io) {
    File f;
    if (f.open(gps_dir / u"HOME.TXT", true, false).is_valid()) return;
    char buf[64]{};
    auto res = f.read(buf, sizeof(buf) - 1);
    if (!res.is_ok() || res.value() < 5) return;
    const char* p = buf;
    auto parse_f = [](const char*& s, float& out) -> bool {
        bool neg = false;
        while (*s == ' ' || *s == '\t') ++s;
        if (*s == '-') { neg = true; ++s; }
        else if (*s == '+') ++s;
        if (*s < '0' || *s > '9') return false;
        float v = 0.0f;
        while (*s >= '0' && *s <= '9') { v = v * 10.0f + static_cast<float>(*s - '0'); ++s; }
        if (*s == '.') {
            ++s;
            float mul = 0.1f;
            while (*s >= '0' && *s <= '9') { v += static_cast<float>(*s - '0') * mul; mul *= 0.1f; ++s; }
        }
        out = neg ? -v : v;
        return true;
    };
    float la = 0.0f, lo = 0.0f;
    if (parse_f(p, la) && *p == ',') {
        ++p;
        if (parse_f(p, lo) && la >= -85.0f && la <= 85.0f && lo >= -180.0f && lo <= 180.0f) {
            lat_io = la;
            lon_io = lo;
            ok_io = true;
        }
    }
}

static std::string fmt_deg5(float v) {
    int32_t sc = static_cast<int32_t>(v * 100000.0f);
    bool neg = sc < 0;
    if (neg) sc = -sc;
    char buf[20];
    std::snprintf(buf, sizeof(buf), "%s%ld.%05ld",
                  neg ? "-" : "", static_cast<long>(sc / 100000), static_cast<long>(sc % 100000));
    return std::string(buf);
}

static std::string fmt_deg3(float v) {
    int32_t sc = static_cast<int32_t>(v * 1000.0f);
    bool neg = sc < 0;
    if (neg) sc = -sc;
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%s%ld.%03ld",
                  neg ? "-" : "", static_cast<long>(sc / 1000), static_cast<long>(sc % 1000));
    return std::string(buf);
}

static constexpr uint8_t kBleCh[3] = {37, 38, 39};
static constexpr int64_t kBleFreq[3] = {2402000000LL, 2426000000LL, 2480000000LL};
static constexpr uint8_t kWifiCh[3] = {1, 6, 11};
static constexpr int64_t kWifiFreq[3] = {2412000000LL, 2437000000LL, 2462000000LL};
static constexpr uint16_t kBugMhz[4] = {315, 434, 915, 1200};
static constexpr int64_t kBugFreq[4] = {315000000LL, 433920000LL, 915000000LL, 1200000000LL};

static bool is_tracker_ad(const uint8_t* data, uint8_t len) {
    size_t i = 0;
    while (i + 1 < len) {
        uint8_t fl = data[i];
        if (fl == 0 || i + 1 + fl > len) break;
        uint8_t ft = data[i + 1];
        const uint8_t* fv = &data[i + 2];
        uint8_t vl = static_cast<uint8_t>(fl - 1);
        if (ft == 0xFF && vl >= 3) {
            uint16_t cid = static_cast<uint16_t>(fv[0]) | (static_cast<uint16_t>(fv[1]) << 8);
            if (cid == 0x004C && fv[2] == 0x12) return true;  // Apple AirTag / FindMy
        } else if ((ft == 0x02 || ft == 0x03 || ft == 0x16) && vl >= 2) {
            uint16_t u = static_cast<uint16_t>(fv[0]) | (static_cast<uint16_t>(fv[1]) << 8);
            if (u == 0xFEED || u == 0xFEEC || u == 0xFD5A || u == 0xFEAA || u == 0xFD44) return true;
        }
        i += 1 + fl;
    }
    return false;
}

void SweepDashboardWidget::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{6, 9, 16};
    const ui::Color gold{92, 212, 255};
    const ui::Color amber{28, 136, 255};
    const ui::Color bright{236, 244, 255};
    const ui::Color dim{108, 146, 204};
    const ui::Color green{0, 224, 128};
    const ui::Color red{255, 58, 48};
    const ui::Color cyan{80, 224, 255};
    const ui::Color card{10, 16, 30};

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle({r.left() + 2, r.top() + 2, r.width() - 4, r.height() - 4}, amber);

    // Header Verdict Banner
    ui::Color hbg{10, 24, 54};
    ui::Color hfg = gold;
    const char* htxt = "M1DKN1GHT // PRIVACY SWEEP";
    if (rep_.stage == SweepStage::DONE) {
        if (rep_.risk_score >= 60) {
            hbg = ui::Color(96, 16, 12); hfg = red; htxt = "!! THREAT FOUND - CHECK ROOM !!";
        } else if (rep_.risk_score >= 25) {
            hbg = ui::Color(24, 62, 136); hfg = gold; htxt = "CAUTION: NEARBY SIGNAL FOUND";
        } else {
            hbg = ui::Color(12, 56, 30); hfg = green; htxt = "ROOM / CAR CLEAR (SAFE)";
        }
    } else if (rep_.stage != SweepStage::IDLE) {
        htxt = "SWEEPING ROOM... WALK SLOWLY";
    }
    painter.fill_rectangle({r.left() + 3, r.top() + 3, r.width() - 6, 18}, hbg);
    painter.draw_string({r.left() + 8, r.top() + 7}, ui::font::fixed_5x8, hfg, hbg, htxt);

    // Risk Score & Progress Bar (y+26..y+64)
    ui::Color scol = (rep_.risk_score >= 60) ? red : ((rep_.risk_score >= 25) ? gold : green);
    std::string score_s = (rep_.stage == SweepStage::IDLE)
                              ? "READY TO SWEEP"
                              : ("RISK SCORE: " + to_string_dec_uint(rep_.risk_score) + " / 100");
    painter.draw_string({r.left() + 10, r.top() + 26}, ui::Style{ui::font::fixed_8x16, bg, scol}, score_s);

    const ui::Rect pbar{r.left() + 8, r.top() + 46, r.width() - 16, 12};
    painter.fill_rectangle(pbar, card);
    painter.draw_rectangle(pbar, ui::Color(24, 62, 136));
    int16_t pw = static_cast<int16_t>((static_cast<int32_t>(rep_.progress_pct) * (pbar.width() - 4)) / 100);
    if (pw > 0) painter.fill_rectangle({pbar.left() + 2, pbar.top() + 2, pw, 8},
                                       (rep_.stage == SweepStage::DONE) ? scol : gold);

    // 3 Plain-English Stage Cards (y+66..y+210, 46px each)
    auto draw_card = [&](int16_t y, bool active, const char* title, const std::string& l1, const std::string& l2, ui::Color col) {
        ui::Rect c{r.left() + 8, y, r.width() - 16, 42};
        painter.fill_rectangle(c, card);
        painter.draw_rectangle(c, active ? gold : ui::Color(24, 62, 136));
        painter.draw_string({c.left() + 6, c.top() + 5}, ui::font::fixed_5x8, active ? gold : cyan, card, title);
        painter.draw_string({c.left() + 6, c.top() + 17}, ui::font::fixed_5x8, col, card, l1);
        painter.draw_string({c.left() + 6, c.top() + 29}, ui::font::fixed_5x8, dim, card, l2);
    };

    // Card 1: Hidden Trackers (AirTag / Tile / SmartTag)
    std::string c1 = (rep_.trackers_close > 0)
                         ? ("ALERT: " + to_string_dec_uint(rep_.trackers_close) + " CLOSE TRACKER(S)!")
                         : (rep_.trackers_any > 0
                                ? ("FAR: " + to_string_dec_uint(rep_.trackers_any) + " outside tracker(s)")
                                : "NONE DETECTED (AirTag/Tile/Tag)");
    draw_card(r.top() + 66, rep_.stage == SweepStage::STAGE1_TRACKERS,
              "1. HIDDEN TRACKERS (BLE)", c1,
              "Checks AirTag, Tile, SmartTag, FindMy",
              rep_.trackers_close > 0 ? red : green);

    // Card 2: Hidden Wi-Fi Cameras
    std::string c2 = (rep_.wifi_cam_flags > 0)
                         ? ("ALERT: STREAMING CAM ON CH " + to_string_dec_uint(rep_.wifi_hot_ch) + "!")
                         : ("CLEAN (Max Ch" + to_string_dec_uint(rep_.wifi_hot_ch) + " " + to_string_dec_uint(rep_.wifi_peak_pct) + "%)");
    draw_card(r.top() + 112, rep_.stage == SweepStage::STAGE2_WIFI_CAM,
              "2. HIDDEN WI-FI CAMERAS (2.4G)", c2,
              "Checks continuous video streams Ch1/6/11",
              rep_.wifi_cam_flags > 0 ? red : green);

    // Card 3: Covert RF Microphones / Bugs
    std::string c3 = (rep_.rf_bug_flags > 0)
                         ? ("ALERT: STRONG BUG NEAR " + to_string_dec_uint(rep_.rf_hot_mhz) + "MHz!")
                         : ("CLEAN (Max " + to_string_dec_uint(rep_.rf_hot_mhz) + "MHz " + to_string_dec_uint(rep_.rf_peak_pct) + "%)");
    draw_card(r.top() + 158, rep_.stage == SweepStage::STAGE3_RF_BUGS,
              "3. COVERT RF BUGS (315-1200M)", c3,
              "Checks hidden mics/transmitters nearby",
              rep_.rf_bug_flags > 0 ? red : green);

    // Footer status
    painter.draw_string({r.left() + 8, r.top() + 208}, ui::font::fixed_5x8,
                        rep_.saved_ok ? green : gold, bg, rep_.status_msg);
    std::string gps_ln = (rep_.gps_live || rep_.gps_home)
                             ? ((rep_.gps_live ? "GPS LIVE: " : "GPS HOME: ") + fmt_deg3(rep_.gps_lat) + "," + fmt_deg3(rep_.gps_lon))
                             : "[SAFE] PASSIVE AUDIT (NO GPS FIX)";
    painter.draw_string({r.left() + 8, r.top() + 224}, ui::font::fixed_5x8,
                        rep_.gps_live ? cyan : green, bg, gps_ln);
    painter.draw_string({r.left() + 8, r.top() + 238}, ui::font::fixed_5x8, dim, bg,
                        "SAVE -> MAC+GPS IN /LOGS/THREAT_MAC");
}

ThreatSweepView::ThreatSweepView(ui::NavigationView& nav)
    : nav_{nav} {
    add_children({&dash, &btn_start, &btn_save});
    btn_start.on_select = [this](ui::Button&) { begin_sweep(); };
    btn_save.on_select = [this](ui::Button&) { save_report(); };
    load_home_gps(my_lat_, my_lon_, has_home_gps_);
    rep_.gps_lat = my_lat_;
    rep_.gps_lon = my_lon_;
    rep_.gps_home = has_home_gps_;
    dash.set_report(rep_);
}

ThreatSweepView::~ThreatSweepView() { stop_radio(); }

void ThreatSweepView::focus() { btn_start.focus(); }

void ThreatSweepView::stop_radio() {
    receiver_model.disable();
    baseband::shutdown();
}

void ThreatSweepView::begin_sweep() {
    rep_ = SweepReport{};
    rep_.gps_lat = my_lat_;
    rep_.gps_lon = my_lon_;
    rep_.gps_live = has_live_gps_;
    rep_.gps_home = has_home_gps_;
    seen_cnt_ = 0;
    stage_ticks_ = 0;
    sub_idx_ = 0;
    btn_start.set_text("SWEEPING...");
    enter_stage1_ble();
}

void ThreatSweepView::enter_stage1_ble() {
    stop_radio();
    rep_.stage = SweepStage::STAGE1_TRACKERS;
    rep_.progress_pct = 5;
    rep_.status_msg = "STAGE 1/3: CHECKING AIRTAGS & TRACKERS";
    stage_ticks_ = 0;
    sub_idx_ = 0;
    baseband::run_image(portapack::spi_flash::image_tag_btle_rx);
    receiver_model.set_sampling_rate(4000000);
    receiver_model.set_baseband_bandwidth(1750000);
    receiver_model.set_target_frequency(kBleFreq[0]);
    receiver_model.enable();
    baseband::set_btlerx(kBleCh[0]);
    dash.set_report(rep_);
}

void ThreatSweepView::enter_stage2_wifi() {
    stop_radio();
    rep_.stage = SweepStage::STAGE2_WIFI_CAM;
    rep_.progress_pct = 38;
    rep_.status_msg = "STAGE 2/3: CHECKING HIDDEN WI-FI CAMS";
    stage_ticks_ = 0;
    sub_idx_ = 0;
    cam_high_cnt_ = 0;
    cam_samples_ = 0;
    settle_ = 0;
    baseband::run_image(portapack::spi_flash::image_tag_capture);
    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(8000000);
    receiver_model.set_baseband_bandwidth(2500000);
    baseband::set_sample_rate(2000000, OversampleRate::x4);
    receiver_model.set_target_frequency(kWifiFreq[0]);
    receiver_model.enable();
    dash.set_report(rep_);
}

void ThreatSweepView::enter_stage3_bugs() {
    rep_.stage = SweepStage::STAGE3_RF_BUGS;
    rep_.progress_pct = 72;
    rep_.status_msg = "STAGE 3/3: CHECKING COVERT RF BUGS";
    stage_ticks_ = 0;
    sub_idx_ = 0;
    bug_high_cnt_ = 0;
    bug_samples_ = 0;
    settle_ = 0;
    receiver_model.set_target_frequency(kBugFreq[0]);
    dash.set_report(rep_);
}

void ThreatSweepView::finish_sweep() {
    stop_radio();
    rep_.stage = SweepStage::DONE;
    rep_.progress_pct = 100;
    uint16_t score = static_cast<uint16_t>(rep_.trackers_close * 45u +
                                           rep_.wifi_cam_flags * 40u +
                                           rep_.rf_bug_flags * 35u +
                                           (rep_.trackers_any > rep_.trackers_close ? 10u : 0u));
    if (score > 100) score = 100;
    rep_.risk_score = static_cast<uint8_t>(score);
    rep_.status_msg = (score >= 60) ? "TAP [SAVE REPORT] & INSPECT HITS!"
                      : (score >= 25) ? "LOW/MEDIUM ACTIVITY - CHECK NEARBY"
                                      : "SWEEP COMPLETE - ALL CLEAR!";
    btn_start.set_text("RUN AGAIN");
    dash.set_report(rep_);
}

void ThreatSweepView::on_ble(const BlePacketData* pkt) {
    if (rep_.stage != SweepStage::STAGE1_TRACKERS || !pkt) return;
    if (!is_tracker_ad(pkt->data, pkt->dataLen)) return;
    const bool have_gps = has_live_gps_ || has_home_gps_;
    int16_t cal_dbm = static_cast<int16_t>(pkt->max_dB) - 62;
    if (cal_dbm < -98) cal_dbm = -98;
    if (cal_dbm > -28) cal_dbm = -28;
    for (uint8_t i = 0; i < seen_cnt_; ++i) {
        if (std::memcmp(seen_macs_[i].mac, pkt->macAddress, 6) == 0) {
            if (cal_dbm >= seen_macs_[i].best_rssi) {
                seen_macs_[i].best_rssi = cal_dbm;
                if (have_gps) {
                    seen_macs_[i].lat = my_lat_;
                    seen_macs_[i].lon = my_lon_;
                    seen_macs_[i].has_gps = true;
                }
            }
            return;
        }
    }
    if (seen_cnt_ < 8) {
        auto& s = seen_macs_[seen_cnt_++];
        std::memcpy(s.mac, pkt->macAddress, 6);
        s.best_rssi = cal_dbm;
        s.lat = my_lat_;
        s.lon = my_lon_;
        s.has_gps = have_gps;
    }
    rep_.trackers_any++;
    // Close = same room / inside car (calibrated >= -62 dBm)
    if (cal_dbm >= -62) rep_.trackers_close++;
    dash.set_report(rep_);
}

void ThreatSweepView::on_gps(const GPSPosDataMessage* msg) {
    if (!msg) return;
    if (msg->lat < -90.0f || msg->lat > 90.0f || msg->lon < -180.0f || msg->lon > 180.0f) return;
    my_lat_ = msg->lat;
    my_lon_ = msg->lon;
    has_live_gps_ = true;
    rep_.gps_lat = my_lat_;
    rep_.gps_lon = my_lon_;
    rep_.gps_live = true;
    dash.set_report(rep_);
}

void ThreatSweepView::on_rssi(const RSSIStatistics& st) {
    if (rep_.stage != SweepStage::STAGE2_WIFI_CAM && rep_.stage != SweepStage::STAGE3_RF_BUGS) return;
    if (settle_ < 2) { settle_++; return; }
    uint8_t pct = static_cast<uint8_t>((static_cast<uint16_t>(st.max) * 100u) / 255u);
    if (rep_.stage == SweepStage::STAGE2_WIFI_CAM) {
        if (pct > rep_.wifi_peak_pct) { rep_.wifi_peak_pct = pct; rep_.wifi_hot_ch = kWifiCh[sub_idx_]; }
        cam_samples_++;
        if (pct >= 48) cam_high_cnt_++;
    } else {
        if (pct > rep_.rf_peak_pct) { rep_.rf_peak_pct = pct; rep_.rf_hot_mhz = kBugMhz[sub_idx_]; }
        bug_samples_++;
        if (pct >= 58) bug_high_cnt_++;
    }
}

void ThreatSweepView::on_tick() {
    if (rep_.stage == SweepStage::IDLE || rep_.stage == SweepStage::DONE) return;
    stage_ticks_++;

    if (rep_.stage == SweepStage::STAGE1_TRACKERS) {
        rep_.progress_pct = static_cast<uint8_t>(5 + (stage_ticks_ * 32) / 270);
        if (stage_ticks_ == 90 || stage_ticks_ == 180) {
            sub_idx_ = (sub_idx_ + 1) % 3;
            receiver_model.set_target_frequency(kBleFreq[sub_idx_]);
            baseband::set_btlerx(kBleCh[sub_idx_]);
        } else if (stage_ticks_ >= 270) {
            enter_stage2_wifi();
            return;
        }
        if ((stage_ticks_ % 15) == 0) dash.set_report(rep_);
    } else if (rep_.stage == SweepStage::STAGE2_WIFI_CAM) {
        rep_.progress_pct = static_cast<uint8_t>(38 + (stage_ticks_ * 32) / 240);
        if (stage_ticks_ == 80 || stage_ticks_ == 160 || stage_ticks_ == 240) {
            if (cam_samples_ > 5 && (cam_high_cnt_ * 100u) / cam_samples_ >= 55u) {
                rep_.wifi_cam_flags++;
            }
            cam_high_cnt_ = 0; cam_samples_ = 0; settle_ = 0;
            if (stage_ticks_ >= 240) { enter_stage3_bugs(); return; }
            sub_idx_ = (sub_idx_ + 1) % 3;
            receiver_model.set_target_frequency(kWifiFreq[sub_idx_]);
        }
        if ((stage_ticks_ % 15) == 0) dash.set_report(rep_);
    } else if (rep_.stage == SweepStage::STAGE3_RF_BUGS) {
        rep_.progress_pct = static_cast<uint8_t>(72 + (stage_ticks_ * 27) / 240);
        if (stage_ticks_ == 60 || stage_ticks_ == 120 || stage_ticks_ == 180 || stage_ticks_ == 240) {
            if (bug_samples_ > 4 && (bug_high_cnt_ * 100u) / bug_samples_ >= 65u) {
                rep_.rf_bug_flags++;
            }
            bug_high_cnt_ = 0; bug_samples_ = 0; settle_ = 0;
            if (stage_ticks_ >= 240) { finish_sweep(); return; }
            sub_idx_ = (sub_idx_ + 1) % 4;
            receiver_model.set_target_frequency(kBugFreq[sub_idx_]);
        }
        if ((stage_ticks_ % 15) == 0) dash.set_report(rep_);
    }
}

void ThreatSweepView::save_report() {
    ensure_directory(u"LOGS");
    const bool have_gps = has_live_gps_ || has_home_gps_;
    const char* gsrc = has_live_gps_ ? "LIVE" : (has_home_gps_ ? "HOME" : "NONE");
    auto p = next_filename_matching_pattern(std::filesystem::path(u"LOGS") / u"SWEEP_????.TXT");
    File f{};
    if (!f.create(p).is_valid()) {
        std::string txt =
            "M1DKN1GHT PRIVACY SWEEP REPORT\r\n"
            "GPS (" + std::string(gsrc) + "): " + (have_gps ? (fmt_deg5(my_lat_) + "," + fmt_deg5(my_lon_)) : "NO_FIX") + "\r\n"
            "Risk Score: " + to_string_dec_uint(rep_.risk_score) + "/100\r\n"
            "Close BLE Trackers: " + to_string_dec_uint(rep_.trackers_close) +
            " (Total: " + to_string_dec_uint(rep_.trackers_any) + ")\r\n"
            "Hidden WiFi Cam Flags: " + to_string_dec_uint(rep_.wifi_cam_flags) +
            " (Hot Ch" + to_string_dec_uint(rep_.wifi_hot_ch) + " " + to_string_dec_uint(rep_.wifi_peak_pct) + "%)\r\n"
            "Covert RF Bug Flags: " + to_string_dec_uint(rep_.rf_bug_flags) +
            " (Hot " + to_string_dec_uint(rep_.rf_hot_mhz) + "MHz " + to_string_dec_uint(rep_.rf_peak_pct) + "%)\r\n";
        for (uint8_t i = 0; i < seen_cnt_; ++i) {
            const auto& s = seen_macs_[i];
            std::string mac = to_string_hex(s.mac[0], 2) + ":" + to_string_hex(s.mac[1], 2) + ":" +
                              to_string_hex(s.mac[2], 2) + ":" + to_string_hex(s.mac[3], 2) + ":" +
                              to_string_hex(s.mac[4], 2) + ":" + to_string_hex(s.mac[5], 2);
            txt += "MAC " + mac + " RSSI=" + to_string_dec_int(s.best_rssi) + "dB GPS=" +
                   (s.has_gps ? (fmt_deg5(s.lat) + "," + fmt_deg5(s.lon)) : "0,0") + "\r\n";
        }
        f.write(txt.data(), txt.size());

        if (seen_cnt_ > 0) {
            File csv{};
            if (!csv.append(u"LOGS/THREAT_MAC_GPS.CSV").is_valid()) {
                for (uint8_t i = 0; i < seen_cnt_; ++i) {
                    const auto& s = seen_macs_[i];
                    std::string row = to_string_hex(s.mac[0], 2) + ":" + to_string_hex(s.mac[1], 2) + ":" +
                                      to_string_hex(s.mac[2], 2) + ":" + to_string_hex(s.mac[3], 2) + ":" +
                                      to_string_hex(s.mac[4], 2) + ":" + to_string_hex(s.mac[5], 2) + "," +
                                      to_string_dec_int(s.best_rssi) + "," +
                                      (s.has_gps ? (fmt_deg5(s.lat) + "," + fmt_deg5(s.lon) + "," + gsrc) : "0,0,NONE") + "\r\n";
                    csv.write(row.data(), row.size());
                }
            }
        }
        rep_.saved_ok = true;
        rep_.status_msg = "SAVED MAC+GPS -> /LOGS/SWEEP_*.TXT";
    } else {
        rep_.saved_ok = false;
        rep_.status_msg = "SD CARD WRITE FAILED";
    }
    dash.set_report(rep_);
}

}  // namespace ui::external_app::threat_sweep
