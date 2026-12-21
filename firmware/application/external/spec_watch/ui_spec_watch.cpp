/*
 * M1DKN1GHT Spec Watch v1.7.1 - Calibrated 24/7 Room/Car RF Anomaly Sentinel (Plain-English UI)
 */
#include "ui_spec_watch.hpp"

#include "baseband_api.hpp"
#include "portapack.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace portapack;

namespace ui::external_app::spec_watch {

static constexpr WatchBand kBands[NUM_BANDS] = {
    {315000000LL,  "315M Fob ", "CAR KEYFOB / TPMS"},
    {433920000LL,  "433M Bug ", "SPY BUG / REMOTE "},
    {915000000LL,  "915M Trk ", "GPS TRKR / LORA  "},
    {1280000000LL, "1.2G Cam ", "WIRELESS SPY CAM "},
    {2437000000LL, "2.4G WiFi", "WIFI / BLE / CAM "},
    {5800000000LL, "5.8G FPV ", "DRONE / 5G CAM   "},
};

static void fmt_deg(float v, char* out, size_t n, int dec) {
    float s = (dec == 5) ? 100000.0f : 1000.0f;
    int32_t sc = static_cast<int32_t>(v * s + (v >= 0.0f ? 0.5f : -0.5f));
    const char* sgn = (sc < 0) ? "-" : "";
    uint32_t u = (sc < 0) ? static_cast<uint32_t>(-sc) : static_cast<uint32_t>(sc);
    if (dec == 5) {
        std::snprintf(out, n, "%s%lu.%05lu", sgn,
                      static_cast<unsigned long>(u / 100000u),
                      static_cast<unsigned long>(u % 100000u));
    } else {
        std::snprintf(out, n, "%s%lu.%03lu", sgn,
                      static_cast<unsigned long>(u / 1000u),
                      static_cast<unsigned long>(u % 1000u));
    }
}

void SpecWatchCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{6, 9, 16};
    const ui::Color cobalt{28, 136, 255};
    const ui::Color ice{92, 212, 255};
    const ui::Color navy{10, 24, 54};
    const ui::Color border{24, 62, 136};
    const ui::Color green{0, 232, 136};
    const ui::Color red{255, 52, 64};
    const ui::Color bright{236, 244, 255};
    const ui::Color dim{112, 148, 204};
    const ui::Font& f5 = ui::font::fixed_5x8;

    const ui::Color frame = alert_flash_ ? red : (learning_ ? ice : cobalt);
    const ui::Color hbg = alert_flash_ ? ui::Color(92, 14, 18) : navy;

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle({r.left() + 2, r.top() + 2, r.width() - 4, r.height() - 4}, frame);
    painter.fill_rectangle({r.left() + 3, r.top() + 3, r.width() - 6, 17}, hbg);

    char hdr[48];
    if (learning_) {
        std::snprintf(hdr, sizeof(hdr), "LEARNING ROOM RF BASELINE (%us)...", static_cast<unsigned>(learn_left_));
    } else if (alert_flash_) {
        std::snprintf(hdr, sizeof(hdr), "!! NEW TRANSMITTER ALERT !! (%lu)", static_cast<unsigned long>(total_alerts_));
    } else {
        std::snprintf(hdr, sizeof(hdr), "24/7 ROOM GUARD +%u%% | ALERTS:%lu",
                      static_cast<unsigned>(thresh_),
                      static_cast<unsigned long>(total_alerts_));
    }
    painter.draw_string({r.left() + 7, r.top() + 7}, f5, alert_flash_ ? red : ice, hbg, hdr);

    // Legend strip (y=22..32)
    painter.draw_string({r.left() + 7, r.top() + 22}, f5, dim, bg,
                        "BAND       LIVE BAR (GRN=NORMAL)  NOW/DELTA");

    // 6-Band Live vs Learned Baseline Bars (y=34..136)
    for (size_t i = 0; i < NUM_BANDS; ++i) {
        const ui::Coord y = static_cast<ui::Coord>(r.top() + 34 + i * 17);
        const bool sel = (i == sel_idx_);
        const bool cur = (i == scan_idx_);
        const uint8_t lv = live_ ? (*live_)[i] : 0;
        const uint8_t bv = base_ ? (*base_)[i] : 0;
        const uint16_t hc = hits_ ? (*hits_)[i] : 0;
        const int16_t delta = static_cast<int16_t>(lv) - static_cast<int16_t>(bv);
        const bool hot = (!learning_ && delta >= static_cast<int16_t>(thresh_));

        const ui::Color rbg = sel ? ui::Color(14, 34, 74) : bg;
        painter.fill_rectangle({r.left() + 4, y, r.width() - 8, 16}, rbg);
        if (cur) painter.fill_rectangle({r.left() + 4, y + 2, 2, 12}, ice);

        painter.draw_string({r.left() + 8, y + 4}, f5, hot ? red : (sel ? ice : bright), rbg, kBands[i].name);

        // Bar track x=58..164 (width 106)
        const ui::Coord bx = static_cast<ui::Coord>(r.left() + 58);
        const ui::Dim bw = 104;
        painter.fill_rectangle({bx, y + 3, bw, 10}, ui::Color(10, 16, 30));
        painter.draw_rectangle({bx, y + 3, bw, 10}, border);

        const ui::Dim lpix = static_cast<ui::Dim>((static_cast<uint32_t>(lv) * (bw - 2)) / 100u);
        const ui::Dim bpix = static_cast<ui::Dim>((static_cast<uint32_t>(bv) * (bw - 2)) / 100u);
        if (lpix > 0) {
            ui::Color bc = hot ? red : ((delta > 5) ? ice : cobalt);
            painter.fill_rectangle({bx + 1, y + 4, lpix, 8}, bc);
        }
        // Green learned-baseline tick mark
        if (bpix > 1 && bpix < bw - 2) {
            painter.fill_rectangle({static_cast<ui::Coord>(bx + 1 + bpix), y + 2, 2, 12}, green);
        }

        char rlbl[24];
        if (hc > 0) {
            std::snprintf(rlbl, sizeof(rlbl), "%2u%% !%uHIT", static_cast<unsigned>(lv),
                          static_cast<unsigned>(hc > 99 ? 99 : hc));
        } else if (delta > 0 && !learning_) {
            std::snprintf(rlbl, sizeof(rlbl), "%2u%% +%2d", static_cast<unsigned>(lv), static_cast<int>(delta));
        } else {
            std::snprintf(rlbl, sizeof(rlbl), "%2u%%  OK", static_cast<unsigned>(lv));
        }
        painter.draw_string({r.left() + 166, y + 4}, f5, hot ? red : (hc > 0 ? ice : green), rbg, rlbl);
    }

    // Spike History Label + Timeline Strip (y=139..176)
    painter.draw_string({r.left() + 7, r.top() + 139}, f5, dim, bg,
                        "NEW-SIGNAL SPIKE HISTORY (RED = NEW TX!)");
    const ui::Rect tbox{r.left() + 6, r.top() + 149, r.width() - 12, 27};
    painter.fill_rectangle(tbox, ui::Color(10, 16, 30));
    painter.draw_rectangle(tbox, border);
    if (timeline_) {
        for (size_t i = 0; i < HIST_LEN; ++i) {
            uint8_t d = (*timeline_)[i];
            int16_t bh = static_cast<int16_t>((static_cast<int32_t>(d) * 22) / 40);
            if (bh > 22) bh = 22;
            if (bh < 2 && d > 0) bh = 2;
            if (bh > 0) {
                ui::Color tc = (d >= thresh_) ? red : ((d >= 5) ? ice : cobalt);
                painter.fill_rectangle({static_cast<ui::Coord>(tbox.left() + 3 + i * 5),
                                        static_cast<ui::Coord>(tbox.bottom() - 2 - bh), 4, bh}, tc);
            }
        }
    }

    // Plain-English Verdict & Recent Burst Card (y=180..222)
    const ui::Rect vbox{r.left() + 6, r.top() + 180, r.width() - 12, 42};
    painter.fill_rectangle(vbox, navy);
    painter.draw_rectangle(vbox, alert_flash_ ? red : border);
    if (!alerts_ || alert_cnt_ == 0) {
        painter.draw_string({vbox.left() + 6, vbox.top() + 5}, f5, learning_ ? ice : green, navy,
                            learning_ ? "STEP 1: MEASURING NORMAL ROOM RF..."
                                      : "STATUS: ROOM CLEAR (NO NEW SIGNALS)");
        char selinfo[48];
        std::snprintf(selinfo, sizeof(selinfo), "WATCHING: %s (%s)",
                      kBands[sel_idx_ % NUM_BANDS].name, kBands[sel_idx_ % NUM_BANDS].role);
        painter.draw_string({vbox.left() + 6, vbox.top() + 18}, f5, bright, navy, selinfo);
        painter.draw_string({vbox.left() + 6, vbox.top() + 30}, f5, dim, navy,
                            "GREEN TICK=NORMAL | RED BAR=NEW BUG!");
    } else {
        painter.draw_string({vbox.left() + 6, vbox.top() + 4}, f5, red, navy, "RECENT NEW-TRANSMITTER ALERTS:");
        size_t shown = (alert_cnt_ > 2) ? 2 : alert_cnt_;
        for (size_t i = 0; i < shown; ++i) {
            const auto& e = (*alerts_)[i];
            if (!e.used) continue;
            char row[48];
            std::snprintf(row, sizeof(row), "+%03us %s SPIKE %2u%% (+%u%%!)",
                          static_cast<unsigned>(e.uptime_s),
                          kBands[e.band_idx % NUM_BANDS].name,
                          static_cast<unsigned>(e.live_pct),
                          static_cast<unsigned>(e.delta_pct));
            painter.draw_string({vbox.left() + 6, static_cast<ui::Coord>(vbox.top() + 16 + i * 12)},
                                f5, (i == 0) ? red : bright, navy, row);
        }
    }

    // GPS + Guided Footer (y=226..250)
    char gline[64];
    if (has_gps_) {
        char la[14]{}, lo[14]{};
        fmt_deg(lat_, la, sizeof(la), 3);
        fmt_deg(lon_, lo, sizeof(lo), 3);
        std::snprintf(gline, sizeof(gline), "%s LOCK:%s,%s  WHEEL=BAND",
                      live_gps_ ? "GPS" : "HOM", la, lo);
    } else {
        std::snprintf(gline, sizeof(gline), "TIP: SET ON DESK | [LEARN]=RE-BASE");
    }
    painter.draw_string({r.left() + 8, r.top() + 226}, f5, has_gps_ ? green : dim, bg, gline);
    painter.draw_string({r.left() + 8, r.top() + 239}, f5, ice, bg, status_);
}

SpecWatchView::SpecWatchView(ui::NavigationView& nav) : nav_{nav} {
    add_children({&canvas, &btn_learn, &btn_sens, &btn_hunt, &btn_pause, &btn_log});

    btn_learn.on_select = [this](ui::Button&) {
        hits_.fill(0);
        alerts_.fill(AnomalyEvt{});
        timeline_.fill(0);
        alert_cnt_ = 0;
        total_alerts_ = 0;
        start_learn();
    };
    btn_sens.on_select = [this](ui::Button&) {
        thresh_idx_ = static_cast<uint8_t>((thresh_idx_ + 1u) % 3u);
        btn_sens.set_text(thresh_idx_ == 0 ? "+10%" : (thresh_idx_ == 1 ? "+14%" : "+22%"));
        status_str_ = "ALERT TRIGGER GATE UPDATED";
        refresh();
    };
    btn_hunt.on_select = [this](ui::Button&) { handoff_geiger(); };
    btn_pause.on_select = [this](ui::Button&) {
        paused_ = !paused_;
        btn_pause.set_text(paused_ ? "RUN" : "HOLD");
        if (paused_) tune_band(sel_idx_);
        status_str_ = paused_ ? "LOCKED ON ONE BAND (TAP RUN)" : "GUARDING ALL 6 BANDS 24/7";
        refresh();
    };
    btn_log.on_select = [this](ui::Button&) {
        auto_log_ = !auto_log_;
        btn_log.set_text(auto_log_ ? "LOG" : "OFF");
        status_str_ = auto_log_ ? "AUTO-SAVING -> /LOGS/SENTINEL.CSV" : "SD LOGGING PAUSED";
        refresh();
    };

    load_home_gps();
    sig_tick_ = rtc_time::signal_tick_second += [this]() { on_tick_second(); };

    baseband::run_image(portapack::spi_flash::image_tag_capture);
    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(8000000);
    receiver_model.set_baseband_bandwidth(2500000);
    receiver_model.set_lna(24);
    receiver_model.set_vga(20);
    receiver_model.set_rf_amp(false);
    baseband::set_sample_rate(2000000, OversampleRate::x4);
    receiver_model.enable();
    baseband::spectrum_streaming_start();

    start_learn();
}

SpecWatchView::~SpecWatchView() {
    rtc_time::signal_tick_second -= sig_tick_;
    baseband::spectrum_streaming_stop();
    receiver_model.disable();
    baseband::shutdown();
}

void SpecWatchView::focus() { btn_learn.focus(); }

bool SpecWatchView::on_encoder(const ui::EncoderEvent delta) {
    if (delta > 0) sel_idx_ = (sel_idx_ + 1) % NUM_BANDS;
    else sel_idx_ = (sel_idx_ == 0) ? (NUM_BANDS - 1) : (sel_idx_ - 1);
    if (paused_) tune_band(sel_idx_);
    refresh();
    return true;
}

uint8_t SpecWatchView::cur_thresh() const {
    if (thresh_idx_ == 0) return 10;
    if (thresh_idx_ == 1) return 14;
    return 22;
}

void SpecWatchView::load_home_gps() {
    File f{};
    if (!f.open(u"GPS/HOME.TXT").is_valid()) {
        char buf[64]{};
        auto res = f.read(buf, sizeof(buf) - 1);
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
                    my_lat_ = la; my_lon_ = lo; has_home_gps_ = true;
                }
            }
        }
    }
}

void SpecWatchView::start_learn() {
    learning_ = true;
    learn_sec_ = 6;
    base_.fill(0);
    peak_.fill(0);
    live_.fill(0);
    flash_ticks_ = 0;
    status_str_ = "CALIBRATING 6-BAND ROOM FLOOR...";
    tune_band(0);
    refresh();
}

void SpecWatchView::handoff_geiger() {
    ensure_directory(u"SETTINGS");
    const size_t target_i = (alert_cnt_ > 0 && alerts_[0].used) ? alerts_[0].band_idx : sel_idx_;
    const auto& b = kBands[target_i % NUM_BANDS];
    File f{};
    if (!f.create(u"SETTINGS/GEIGER.TGT").is_valid()) {
        char line[64];
        std::snprintf(line, sizeof(line), "RF,%lld,%s\r\n",
                      static_cast<long long>(b.freq_hz), b.name);
        f.write(line, std::strlen(line));
    }
    status_str_ = "LAUNCHING RF GEIGER ON BAND...";
    refresh();
    ui::request_deferred_app_launch("rf_geiger");
}

void SpecWatchView::tune_band(size_t idx) {
    scan_idx_ = idx % NUM_BANDS;
    dwell_ = 0;
    receiver_model.set_target_frequency(kBands[scan_idx_].freq_hz);
}

void SpecWatchView::on_spectrum(const ChannelSpectrum* sp) {
    if (!sp) return;
    if (++dwell_ < 3) return;

    // Correct Mayhem FFT layout: bin 0 = DC; 4..96 = +freq; 160..252 = -freq
    uint8_t mx = 0;
    for (size_t i = 4; i < 96; ++i) {
        if (sp->db[i] > mx) mx = sp->db[i];
    }
    for (size_t i = 160; i < 252; ++i) {
        if (sp->db[i] > mx) mx = sp->db[i];
    }
    int32_t pct = ((static_cast<int32_t>(mx) - 80) * 100) / 155;
    if (pct < 4) pct = 4;
    if (pct > 99) pct = 99;
    const uint8_t p8 = static_cast<uint8_t>(pct);

    live_[scan_idx_] = p8;
    if (p8 > peak_[scan_idx_]) peak_[scan_idx_] = p8;

    if (learning_) {
        if (p8 > base_[scan_idx_]) base_[scan_idx_] = p8;
    } else {
        const uint8_t b = base_[scan_idx_];
        const uint8_t delta = (p8 > b) ? static_cast<uint8_t>(p8 - b) : 0;
        for (size_t k = 0; k + 1 < HIST_LEN; ++k) timeline_[k] = timeline_[k + 1];
        timeline_[HIST_LEN - 1] = delta;

        if (delta >= cur_thresh()) {
            record_anomaly(scan_idx_, p8, delta);
        }
    }

    if (!paused_) tune_band((scan_idx_ + 1) % NUM_BANDS);
    else dwell_ = 2;
    refresh();
}

void SpecWatchView::record_anomaly(size_t idx, uint8_t pct, uint8_t delta) {
    hits_[idx]++;
    total_alerts_++;
    flash_ticks_ = 3;

    for (size_t i = MAX_ALERTS - 1; i > 0; --i) alerts_[i] = alerts_[i - 1];
    alerts_[0].used = true;
    alerts_[0].band_idx = static_cast<uint8_t>(idx);
    alerts_[0].live_pct = pct;
    alerts_[0].delta_pct = delta;
    alerts_[0].uptime_s = uptime_s_;
    if (alert_cnt_ < MAX_ALERTS) alert_cnt_++;

    char msg[52];
    std::snprintf(msg, sizeof(msg), "NEW TX ON %s (+%u%%)!",
                  kBands[idx].name, static_cast<unsigned>(delta));
    status_str_ = msg;

    if (auto_log_) log_anomaly_csv(idx, pct, base_[idx], delta);
}

void SpecWatchView::log_anomaly_csv(size_t idx, uint8_t pct, uint8_t base_v, uint8_t delta) {
    ensure_directory(u"LOGS");
    File f{};
    if (!f.append(u"LOGS/SENTINEL.CSV").is_valid()) {
        char sla[16] = "0", slo[16] = "0";
        if (has_live_gps_ || has_home_gps_) {
            fmt_deg(my_lat_, sla, sizeof(sla), 5);
            fmt_deg(my_lon_, slo, sizeof(slo), 5);
        }
        char row[128];
        std::snprintf(row, sizeof(row), "%u,%s,%ld,%u,%u,%u,%s,%s\r\n",
                      static_cast<unsigned>(uptime_s_),
                      kBands[idx].name,
                      static_cast<long>(kBands[idx].freq_hz),
                      static_cast<unsigned>(pct),
                      static_cast<unsigned>(base_v),
                      static_cast<unsigned>(delta),
                      sla, slo);
        f.write(row, std::strlen(row));
    }
}

void SpecWatchView::on_gps(const GPSPosDataMessage& msg) {
    if (msg.lat != 0.0f || msg.lon != 0.0f) {
        my_lat_ = msg.lat; my_lon_ = msg.lon; has_live_gps_ = true;
        refresh();
    }
}

void SpecWatchView::on_tick_second() {
    uptime_s_++;
    if (flash_ticks_ > 0) flash_ticks_--;
    if (learning_) {
        if (learn_sec_ > 1) {
            learn_sec_--;
        } else {
            learning_ = false;
            learn_sec_ = 0;
            status_str_ = "BASELINE LOCKED | GUARDING 24/7";
        }
    }
    refresh();
}

void SpecWatchView::refresh() {
    canvas.set_state(learning_, learn_sec_, !paused_, cur_thresh(),
                     scan_idx_, sel_idx_,
                     &live_, &base_, &peak_, &hits_,
                     &alerts_, alert_cnt_, total_alerts_, flash_ticks_ > 0,
                     &timeline_,
                     has_live_gps_ || has_home_gps_, has_live_gps_, my_lat_, my_lon_,
                     status_str_.c_str());
}

}  // namespace ui::external_app::spec_watch
