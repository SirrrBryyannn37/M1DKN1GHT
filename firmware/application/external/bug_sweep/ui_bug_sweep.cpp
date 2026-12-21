/*
 * ARMED-GHOST-v7 BugSweep TSCM Counter-Surveillance Implementation
 */
#include "ui_bug_sweep.hpp"
#include "portapack.hpp"
#include "audio.hpp"
#include "file.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

using namespace portapack;

namespace ui::external_app::bug_sweep {

static std::string fmt_deg(float v, int dec) {
    float scale = (dec == 5) ? 100000.0f : 1000.0f;
    int32_t sc = static_cast<int32_t>(v * scale + (v >= 0.0f ? 0.5f : -0.5f));
    const char* sgn = (sc < 0) ? "-" : "";
    uint32_t u = (sc < 0) ? static_cast<uint32_t>(-sc) : static_cast<uint32_t>(sc);
    uint32_t mod = (dec == 5) ? 100000u : 1000u;
    char buf[20];
    if (dec == 5) {
        std::snprintf(buf, sizeof(buf), "%s%lu.%05lu", sgn,
                      static_cast<unsigned long>(u / mod),
                      static_cast<unsigned long>(u % mod));
    } else {
        std::snprintf(buf, sizeof(buf), "%s%lu.%03lu", sgn,
                      static_cast<unsigned long>(u / mod),
                      static_cast<unsigned long>(u % mod));
    }
    return buf;
}

static std::string i64_to_str(int64_t v) {
    if (v == 0) return "0";
    bool neg = v < 0;
    uint64_t u = neg ? static_cast<uint64_t>(-v) : static_cast<uint64_t>(v);
    char buf[24];
    size_t n = 0;
    while (u > 0 && n < sizeof(buf)) {
        buf[n++] = static_cast<char>('0' + (u % 10ULL));
        u /= 10ULL;
    }
    std::string out;
    if (neg) out.push_back('-');
    while (n > 0) out.push_back(buf[--n]);
    return out;
}

static std::string fmt_mhz(int64_t hz) {
    int64_t m = hz / 1000000LL;
    int64_t k = (hz % 1000000LL) / 10000LL;  // 2 decimals
    std::string ks = i64_to_str(k);
    if (ks.size() < 2) ks = "0" + ks;
    return i64_to_str(m) + "." + ks + "M";
}

// Curated TSCM sweep profiles (US & worldwide covert transmitters)
static constexpr SweepChan PROF_ALL[] = {
    {88500000LL,   "FM Bug Low"},    {107500000LL,  "FM Bug High"},
    {139000000LL,  "VHF Bug 139"},   {148500000LL,  "VHF Bug 148"},
    {166500000LL,  "VHF Mic 166"},   {173200000LL,  "VHF Bug 173"},
    {315000000LL,  "315M SubGHz"},   {403500000LL,  "UHF Bug 403"},
    {418000000LL,  "UHF Bug 418"},   {433920000LL,  "433M ISM Bug"},
    {450500000LL,  "UHF Bug 450"},   {467850000LL,  "UHF Mic 467"},
    {706000000LL,  "LTE B12 Trk"},   {782000000LL,  "LTE B13 Trk"},
    {826000000LL,  "Cell B5 Trk"},   {845000000LL,  "Cell 850 Trk"},
    {905000000LL,  "900M Bug/ISM"},  {915000000LL,  "915M Tracker"},
    {925000000LL,  "925M Bug/ISM"},  {1200000000LL, "1.2G SpyCam"},
    {1280000000LL, "1.28G VidBug"},  {1720000000LL, "AWS Cell Trk"},
    {1855000000LL, "PCS Cell Trk"},  {1905000000LL, "DECT/PCS Bug"},
    {2402000000LL, "AirTag/BLE37"},  {2412000000LL, "2.4G Cam Ch1"},
    {2426000000LL, "AirTag/BLE38"},  {2437000000LL, "2.4G Cam Ch6"},
    {2462000000LL, "2.4G Cam C11"},  {2480000000LL, "AirTag/BLE39"},
    {5740000000LL, "5.8G Vid Low"},  {5845000000LL, "5.8G Vid High"},
};

static constexpr SweepChan PROF_CAMS[] = {
    {1080000000LL, "1.08G Cam"},     {1160000000LL, "1.16G Cam"},
    {1200000000LL, "1.20G Cam"},     {1240000000LL, "1.24G Cam"},
    {1280000000LL, "1.28G Cam"},     {2412000000LL, "2.4G WiFi C1"},
    {2422000000LL, "2.4G Cam C3"},   {2437000000LL, "2.4G WiFi C6"},
    {2452000000LL, "2.4G Cam C9"},   {2462000000LL, "2.4G WiFi11"},
    {2472000000LL, "2.4G Vid C13"},  {5705000000LL, "5.8G E-Band"},
    {5740000000LL, "5.8G F-Band"},   {5780000000LL, "5.8G Race 4"},
    {5820000000LL, "5.8G Cam Mid"},  {5865000000LL, "5.8G Cam Hi"},
};

static constexpr SweepChan PROF_TRACKERS[] = {
    {701000000LL,  "LTE B12 UL1"},   {708000000LL,  "LTE B12 UL2"},
    {714000000LL,  "LTE B12 UL3"},   {779000000LL,  "LTE B13 UL1"},
    {785000000LL,  "LTE B13 UL2"},   {825000000LL,  "Cell B5 UL1"},
    {835000000LL,  "Cell B5 UL2"},   {847000000LL,  "Cell B5 UL3"},
    {904000000LL,  "LoRa/ISM Trk"},  {915000000LL,  "915M Beacon"},
    {1715000000LL, "AWS B4 UL1"},    {1735000000LL, "AWS B4 UL2"},
    {1855000000LL, "PCS B2 UL1"},    {1880000000LL, "PCS B2 UL2"},
    {2402000000LL, "AirTag BLE37"},  {2480000000LL, "AirTag BLE39"},
};

static constexpr SweepChan PROF_AUDIO[] = {
    {88300000LL,   "FM Bug 88.3"},   {91500000LL,   "FM Bug 91.5"},
    {107700000LL,  "FM Bug 107.7"},  {138500000LL,  "VHF Bug 138"},
    {144200000LL,  "VHF Bug 144"},   {151500000LL,  "VHF Bug 151"},
    {166500000LL,  "VHF Mic 166"},   {173250000LL,  "VHF Bug 173"},
    {399500000LL,  "UHF Bug 399"},   {403500000LL,  "UHF Bug 403"},
    {418000000LL,  "UHF Bug 418"},   {433920000LL,  "433M Mic"},
    {450500000LL,  "UHF Bug 450"},   {467850000LL,  "UHF Mic 467"},
    {905000000LL,  "900M Wireless"}, {922000000LL,  "922M RoomMic"},
};

static constexpr SweepChan PROF_BLE[] = {
    {2402000000LL, "BLE Adv Ch37"},  {2404000000LL, "BLE Data 0"},
    {2412000000LL, "WiFi Ch1"},      {2426000000LL, "BLE Adv Ch38"},
    {2437000000LL, "WiFi Ch6"},      {2462000000LL, "WiFi Ch11"},
    {2478000000LL, "BLE Data 36"},   {2480000000LL, "BLE Adv Ch39"},
};

static constexpr SweepChan PROF_SUBGHZ[] = {
    {303875000LL,  "303.8M Fob"},    {310000000LL,  "310M Remote"},
    {315000000LL,  "315M US ISM"},   {318000000LL,  "318M Linear"},
    {390000000LL,  "390M Garage"},   {418000000LL,  "418M Sensor"},
    {433420000LL,  "433.4M Somfy"},  {433920000LL,  "433.92M ISM"},
    {868350000LL,  "868M EU ISM"},   {903000000LL,  "903M US ISM"},
    {915000000LL,  "915M LoRa/ISM"}, {925000000LL,  "925M US ISM"},
};

static constexpr SweepChan PROF_STINGRAY[] = {
    {706000000LL,  "B12 CarUL1"},    {739000000LL,  "LTE B12 DL"},
    {751000000LL,  "VZW B13 DL"},    {782000000LL,  "B13 CarUL2"},
    {826000000LL,  "B5 CarUL1"},     {836000000LL,  "B5 CarUL2"},
    {875000000LL,  "2G/850 Low"},    {880000000LL,  "2G STINGRAY"},
    {885000000LL,  "2G/850 Hi"},     {1575420000LL, "GPS L1 Spf"},
    {1602000000LL, "GLONASS Jam"},   {1720000000LL, "AWS CarUL"},
    {1860000000LL, "PCS CarUL"},     {1940000000LL, "PCS 2G Low"},
    {1960000000LL, "PCS 2G Mid"},    {2135000000LL, "AWS B4 DL"},
};

void BugMeterCanvas::set_data(
    size_t count, size_t cur_idx, int16_t thresh_db,
    const std::array<int16_t, MAX_SWEEP_CH>& live,
    const std::array<int16_t, MAX_SWEEP_CH>& base,
    bool has_base) {
    count_ = count;
    cur_idx_ = cur_idx;
    thresh_db_ = thresh_db;
    live_ = live;
    base_ = base;
    has_base_ = has_base;
    set_dirty();
}

void BugMeterCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    painter.fill_rectangle(r, ui::Color(6, 9, 16));
    painter.draw_rectangle(r, ui::Color(28, 136, 255));

    if (count_ == 0) return;
    int16_t inner_w = r.width() - 6;
    int16_t inner_h = r.height() - 6;
    int16_t step_w = inner_w / static_cast<int16_t>(count_);
    if (step_w < 3) step_w = 3;
    int16_t bar_w = step_w > 2 ? (step_w - 2) : 2;
    int16_t bottom_y = r.bottom() - 3;

    for (size_t i = 0; i < count_; ++i) {
        int16_t x = r.left() + 3 + static_cast<int16_t>(i) * step_w;
        int16_t val = live_[i];
        int32_t norm = val;
        if (norm < 0) norm = 0;
        if (norm > 255) norm = 255;
        int16_t bh = static_cast<int16_t>((norm * inner_h) / 255);
        if (bh < 2) bh = 2;

        ui::Color col = ui::Color(92, 212, 255);
        if (has_base_) {
            int16_t delta = static_cast<int16_t>(val - base_[i]);
            if (delta >= thresh_db_) col = ui::Color::red();
            else if (delta >= (thresh_db_ / 2)) col = ui::Color(92, 212, 255);
        }
        if (i == cur_idx_) {
            painter.fill_rectangle({x, r.top() + 2, bar_w, 3}, ui::Color::cyan());
        }
        painter.fill_rectangle({x, static_cast<int16_t>(bottom_y - bh), bar_w, bh}, col);

        // Draw white baseline marker tick on each bar when calibrated
        if (has_base_) {
            int32_t bn = base_[i];
            if (bn < 0) bn = 0;
            if (bn > 255) bn = 255;
            int16_t by = bottom_y - static_cast<int16_t>((bn * inner_h) / 255);
            painter.fill_rectangle({x, by, bar_w, 2}, ui::Color::white());
        }
    }
}

BugSweepView::BugSweepView(ui::NavigationView& nav) : nav_{nav} {
    add_children({
        &field_profile,
        &field_delta,
        &field_amp,
        &field_lna,
        &field_vga,
        &text_mode_banner,
        &canvas_bars,
        &text_alert,
        &text_scan,
        &text_hot,
        &text_hot_tag,
        &text_hits,
        &btn_cal,
        &btn_run,
        &btn_log,
        &btn_hunt,
        &btn_beep,
    });

    text_mode_banner.set_style(ui::Theme::getInstance()->fg_yellow);
    text_scan.set_style(ui::Theme::getInstance()->fg_cyan);
    text_hot.set_style(ui::Theme::getInstance()->fg_yellow);
    text_hits.set_style(ui::Theme::getInstance()->fg_light);

    field_profile.on_change = [this](size_t, ui::OptionsField::value_t v) {
        load_profile(static_cast<uint8_t>(v));
    };
    field_delta.on_change = [this](size_t, ui::OptionsField::value_t v) {
        alert_delta_ = static_cast<int16_t>(v);
    };
    btn_cal.on_select = [this](ui::Button&) {
        start_calibration();
    };
    btn_run.on_select = [this](ui::Button&) {
        running_ = !running_;
        btn_run.set_text(running_ ? "PAUSE SWEEP" : "RESUME SWEEP");
    };
    btn_log.on_select = [this](ui::Button&) {
        log_hot_hit();
    };
    btn_hunt.on_select = [this](ui::Button&) {
        handoff_geiger();
    };
    btn_beep.on_select = [this](ui::Button&) {
        beep_on_ = !beep_on_;
        btn_beep.set_text(beep_on_ ? "BEEP:1" : "BEEP:0");
        if (!beep_on_) baseband::request_beep_stop();
    };

    field_delta.set_selected_index(1, false);  // +14 RSSI default
    if (!settings_.loaded()) {
        field_lna.set_value(32);
        field_vga.set_value(24);
        field_amp.set_value(0);
    }
    load_home_gps();
    start_rx_engine();
    load_profile(0);
}

void BugSweepView::load_home_gps() {
    auto f = std::make_unique<File>();
    if (!f->open(u"GPS/HOME.TXT").is_valid()) {
        char buf[64]{};
        auto res = f->read(buf, sizeof(buf) - 1);
        if (res.is_ok() && res.value() > 3) {
            buf[res.value()] = '\0';
            char* comma = nullptr;
            for (size_t i = 0; buf[i]; ++i) {
                if (buf[i] == ',') { comma = &buf[i]; break; }
            }
            if (comma) {
                *comma = '\0';
                float la = std::strtof(buf, nullptr);
                float lo = std::strtof(comma + 1, nullptr);
                if (la != 0.0f || lo != 0.0f) {
                    my_lat_ = la;
                    my_lon_ = lo;
                    has_home_gps_ = true;
                }
            }
        }
    }
}

void BugSweepView::on_gps(const GPSPosDataMessage& msg) {
    if (msg.lat != 0.0f || msg.lon != 0.0f) {
        my_lat_ = msg.lat;
        my_lon_ = msg.lon;
        has_live_gps_ = true;
    }
}

BugSweepView::~BugSweepView() {
    baseband::request_beep_stop();
    receiver_model.disable();
    audio::output::stop();
    baseband::shutdown();
}

void BugSweepView::focus() {
    btn_cal.focus();
}

void BugSweepView::start_rx_engine() {
    receiver_model.disable();
    audio::output::stop();
    baseband::shutdown();
    baseband::run_image(portapack::spi_flash::image_tag_capture);
    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(4000000);
    receiver_model.set_baseband_bandwidth(1750000);
    audio::set_rate(audio::Rate::Hz_24000);
    audio::output::start();
    receiver_model.enable();
}

void BugSweepView::load_profile(uint8_t pid) {
    profile_id_ = pid;
    const SweepChan* src = PROF_ALL;
    size_t n = sizeof(PROF_ALL) / sizeof(PROF_ALL[0]);
    if (pid == 1) { src = PROF_CAMS; n = sizeof(PROF_CAMS) / sizeof(PROF_CAMS[0]); }
    else if (pid == 2) { src = PROF_TRACKERS; n = sizeof(PROF_TRACKERS) / sizeof(PROF_TRACKERS[0]); }
    else if (pid == 3) { src = PROF_AUDIO; n = sizeof(PROF_AUDIO) / sizeof(PROF_AUDIO[0]); }
    else if (pid == 4) { src = PROF_BLE; n = sizeof(PROF_BLE) / sizeof(PROF_BLE[0]); }
    else if (pid == 5) { src = PROF_SUBGHZ; n = sizeof(PROF_SUBGHZ) / sizeof(PROF_SUBGHZ[0]); }
    else if (pid == 6) { src = PROF_STINGRAY; n = sizeof(PROF_STINGRAY) / sizeof(PROF_STINGRAY[0]); }

    if (n > MAX_SWEEP_CH) n = MAX_SWEEP_CH;
    chan_count_ = n;
    for (size_t i = 0; i < n; ++i) chans_[i] = src[i];
    start_calibration();
}

void BugSweepView::start_calibration() {
    calibrating_ = true;
    cal_passes_ = 0;
    base_ready_ = false;
    chan_idx_ = 0;
    settle_ticks_ = 0;
    hot_freq_ = 0;
    hot_tag_ = "NONE";
    hot_delta_ = 0;
    hot_db_ = 0;
    hot_lat_ = 0.0f;
    hot_lon_ = 0.0f;
    hot_has_gps_ = false;
    base_db_.fill(0);
    live_db_.fill(0);
    running_ = true;
    btn_run.set_text("PAUSE SWEEP");
    tune_current();
    refresh_ui();
}

void BugSweepView::tune_current() {
    if (chan_count_ == 0) return;
    receiver_model.set_target_frequency(chans_[chan_idx_].freq_hz);
    settle_ticks_ = 0;
}

void BugSweepView::on_rssi_stats(const RSSIStatistics& stats) {
    if (!running_ || chan_count_ == 0) return;
    // Discard 2 settle frames after retuning so previous channel RSSI does not bleed in
    if (settle_ticks_ < 2) {
        ++settle_ticks_;
        return;
    }

    int16_t val = static_cast<int16_t>(stats.max);
    live_db_[chan_idx_] = val;

    if (calibrating_) {
        if (cal_passes_ == 0 || val > base_db_[chan_idx_]) {
            base_db_[chan_idx_] = val;
        }
    } else if (base_ready_) {
        int16_t delta = static_cast<int16_t>(val - base_db_[chan_idx_]);
        if (delta >= hot_delta_) {
            hot_delta_ = delta;
            hot_freq_ = chans_[chan_idx_].freq_hz;
            hot_tag_ = chans_[chan_idx_].tag;
            hot_db_ = val;
            if (has_live_gps_ || has_home_gps_) {
                hot_lat_ = my_lat_;
                hot_lon_ = my_lon_;
                hot_has_gps_ = true;
            }
        }
        if (delta >= alert_delta_) {
            ++hit_count_;
            if (beep_on_) {
                baseband::request_audio_beep(1800, 24000, 90);
            }
        }
    }

    // Advance to next channel
    ++chan_idx_;
    if (chan_idx_ >= chan_count_) {
        chan_idx_ = 0;
        if (calibrating_) {
            ++cal_passes_;
            if (cal_passes_ >= 2) {
                calibrating_ = false;
                base_ready_ = true;
            }
        } else {
            // Decay hot_delta gently on each full sweep so cleared bugs return to CLEAR
            if (hot_delta_ > 0) hot_delta_ = static_cast<int16_t>(hot_delta_ - 1);
        }
    }
    tune_current();
    refresh_ui();
}

void BugSweepView::log_hot_hit() {
    if (hot_freq_ == 0) return;
    f_mkdir(reinterpret_cast<const TCHAR*>(u"/LOGS"));
    const bool has_g = hot_has_gps_ || has_live_gps_ || has_home_gps_;
    const float la = hot_has_gps_ ? hot_lat_ : my_lat_;
    const float lo = hot_has_gps_ ? hot_lon_ : my_lon_;
    const char* gsrc = has_live_gps_ ? "LIVE" : (has_home_gps_ ? "HOME" : "NONE");
    std::string gs = has_g ? (fmt_deg(la, 5) + "," + fmt_deg(lo, 5)) : "0,0";
    auto f = std::make_unique<File>();
    if (!f->append(u"LOGS/BUGSWEEP.TXT").is_valid()) {
        std::string line = "f=" + i64_to_str(hot_freq_) + ",rssi=" + i64_to_str(hot_db_) +
                           ",d=+" + i64_to_str(hot_delta_) + ",tag=" + std::string(hot_tag_) +
                           ",gps=" + gs + "," + gsrc;
        f->write_line(line);
        f->sync();
        text_hits.set("LOG " + fmt_mhz(hot_freq_) + (has_g ? " +GPS" : " OK"));
    }
    auto cf = std::make_unique<File>();
    if (!cf->append(u"LOGS/BUGSWEEP_GPS.CSV").is_valid()) {
        std::string row = i64_to_str(hot_freq_) + "," + i64_to_str(hot_db_) + "," +
                          i64_to_str(hot_delta_) + "," + std::string(hot_tag_) + "," +
                          gs + "," + gsrc;
        cf->write_line(row);
        cf->sync();
    }
}

void BugSweepView::handoff_geiger() {
    ensure_directory(u"SETTINGS");
    File f{};
    if (!f.create(u"SETTINGS/GEIGER.TGT").is_valid()) {
        int64_t fhz = (hot_freq_ > 0) ? hot_freq_ : (chan_count_ > 0 ? chans_[chan_idx_].freq_hz : 433920000LL);
        const char* lbl = (hot_freq_ > 0 && hot_tag_) ? hot_tag_ : "BUG SWEEP";
        char line[72];
        std::snprintf(line, sizeof(line), "RF,%lld,%s\r\n", static_cast<long long>(fhz), lbl);
        f.write(line, std::strlen(line));
    }
    text_hits.set("HUNTING IN RF GEIGER...");
    ui::request_deferred_app_launch("rf_geiger");
}

void BugSweepView::refresh_ui() {
    canvas_bars.set_data(chan_count_, chan_idx_, alert_delta_, live_db_, base_db_, base_ready_);

    if (calibrating_) {
        text_mode_banner.set("CAL PASS " + i64_to_str(cal_passes_ + 1) + "/2");
        text_mode_banner.set_style(ui::Theme::getInstance()->fg_yellow);
        text_alert.set("[ LEARNING ROOM BASELINE ]");
        text_alert.set_style(ui::Theme::getInstance()->fg_yellow);
    } else {
        text_mode_banner.set(running_ ? "ARMED SWEEP" : "PAUSED");
        text_mode_banner.set_style(running_ ? ui::Theme::getInstance()->fg_green : ui::Theme::getInstance()->fg_cyan);
        if (hot_delta_ >= alert_delta_) {
            text_alert.set("[!! RF BUG ALERT +" + i64_to_str(hot_delta_) + " !!]");
            text_alert.set_style(ui::Theme::getInstance()->fg_red);
        } else if (hot_delta_ >= (alert_delta_ / 2)) {
            text_alert.set("[ ELEVATED +" + i64_to_str(hot_delta_) + " RSSI ]");
            text_alert.set_style(ui::Theme::getInstance()->fg_yellow);
        } else {
            text_alert.set("[ ROOM CLEAR - NO ANOMALY ]");
            text_alert.set_style(ui::Theme::getInstance()->fg_green);
        }
    }

    if (chan_idx_ < chan_count_) {
        text_scan.set("Scan: " + fmt_mhz(chans_[chan_idx_].freq_hz) + " " + std::string(chans_[chan_idx_].tag));
    }
    if (hot_freq_ > 0) {
        text_hot.set("Hot: " + fmt_mhz(hot_freq_) + " (R" + i64_to_str(hot_db_) + "/+" + i64_to_str(hot_delta_) + ")");
        text_hot_tag.set("Type: " + std::string(hot_tag_));
    } else {
        text_hot.set("Hot : None above baseline");
        text_hot_tag.set("Type: Standby");
    }
    if (has_live_gps_ || has_home_gps_) {
        const float la = hot_has_gps_ ? hot_lat_ : my_lat_;
        const float lo = hot_has_gps_ ? hot_lon_ : my_lon_;
        text_hits.set("H:" + i64_to_str(hit_count_) + (has_live_gps_ ? " G:" : " H:") +
                      fmt_deg(la, 3) + "," + fmt_deg(lo, 3));
    } else {
        text_hits.set("Hits: " + i64_to_str(hit_count_) + " | Ch " + i64_to_str(chan_idx_ + 1) + "/" + i64_to_str(chan_count_));
    }
}

}  // namespace ui::external_app::bug_sweep
