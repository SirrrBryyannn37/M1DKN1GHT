/*
 * HORNET-1 WiFi Ops - 38-Ch 2.4/5G Thermal Waterfall, Hidden Cam/AP Compass & Jammer Event Log
 */
#include "ui_wifi_audit.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "file.hpp"
#include "portapack.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

using namespace portapack;

namespace ui::external_app::wifi_audit {

static constexpr uint16_t kCh5gLow[12] = {36, 40, 44, 48, 52, 56, 60, 64, 100, 104, 108, 112};
static constexpr uint16_t kCh5gHigh[12] = {116, 120, 124, 128, 132, 136, 140, 149, 153, 157, 161, 165};

static ui::Color thermal_hornet(uint8_t v) {
    if (v < 28)  return ui::Color(12, 11, 13);
    if (v < 64)  return ui::Color(48, 24, 6);
    if (v < 105) return ui::Color(138, 64, 8);
    if (v < 150) return ui::Color(232, 136, 0);
    if (v < 195) return ui::Color(255, 208, 20);
    return ui::Color(255, 58, 42);
}

void WifiMatrixCanvas::set_data(const std::array<WifiChState, MAX_CH>* chs, size_t count, size_t active,
                                uint8_t band_id, WifiMode mode, size_t busiest, size_t cleanest,
                                const std::array<std::array<uint8_t, MAX_CH>, WF_ROWS>* wfall, size_t wf_head,
                                const std::array<uint8_t, TRACE_LEN>* trace, size_t trace_head,
                                uint8_t duty_pct, const std::array<JamEvent, MAX_EVENTS>* events, size_t ev_cnt,
                                bool jam_alert, uint32_t total_jams, bool logging) {
    chs_ = chs;
    count_ = count;
    active_ = active;
    band_id_ = band_id;
    mode_ = mode;
    busiest_ = busiest;
    cleanest_ = cleanest;
    wfall_ = wfall;
    wf_head_ = wf_head;
    trace_ = trace;
    trace_head_ = trace_head;
    duty_pct_ = duty_pct;
    events_ = events;
    ev_cnt_ = ev_cnt;
    jam_alert_ = jam_alert;
    total_jams_ = total_jams;
    logging_ = logging;
    set_dirty();
}

void WifiMatrixCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{10, 10, 12};
    const ui::Color gold{255, 192, 0};
    const ui::Color amber{232, 128, 0};
    const ui::Color dim{128, 112, 72};
    const ui::Color bright{244, 238, 220};
    const ui::Color red{255, 52, 42};
    const ui::Color green{0, 224, 128};
    const ui::Color cyan{80, 224, 255};

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, jam_alert_ ? red : amber);

    if (!chs_ || count_ == 0) return;

    const auto& hot = (*chs_)[busiest_];
    const auto& cln = (*chs_)[cleanest_];
    const auto& cur = (*chs_)[active_ < count_ ? active_ : 0];
    const char* btag = (band_id_ == 0) ? "2.4G" : ((band_id_ == 1) ? "5G-L" : "5G-H");
    const ui::Color hbg = jam_alert_ ? ui::Color(92, 16, 12) : ui::Color(36, 28, 12);
    painter.fill_rectangle({r.left() + 1, r.top() + 1, r.width() - 2, 14}, hbg);

    // -----------------------------------------------------------------------
    // VIEW 2: HIDDEN WI-FI CAMERA / ROGUE AP RADAR & DUTY-CYCLE CLASSIFIER
    // -----------------------------------------------------------------------
    if (mode_ == WifiMode::HUNT) {
        std::string hdr = std::string(btag) + " CAM/AP HUNT CH" + to_string_dec_uint(cur.ch_num) +
                          " (" + to_string_dec_uint(static_cast<uint32_t>(cur.freq_hz / 1000000LL)) + "M)";
        painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(r.top() + 4)},
                            ui::font::fixed_5x8, gold, hbg, hdr);

        // Left: Tactical Concentric Proximity Reticle (76x76 at x+8, y+20)
        const int16_t rx = static_cast<int16_t>(r.left() + 8);
        const int16_t ry = static_cast<int16_t>(r.top() + 20);
        const int16_t rsz = 76;
        const int16_t cx = static_cast<int16_t>(rx + rsz / 2);
        const int16_t cy = static_cast<int16_t>(ry + rsz / 2);
        painter.fill_rectangle({rx, ry, rsz, rsz}, ui::Color(14, 13, 12));
        painter.draw_rectangle({rx, ry, rsz, rsz}, ui::Color(72, 54, 20));
        painter.draw_rectangle({static_cast<ui::Coord>(cx - 28), static_cast<ui::Coord>(cy - 28), 56, 56}, ui::Color(52, 40, 16));
        painter.draw_rectangle({static_cast<ui::Coord>(cx - 14), static_cast<ui::Coord>(cy - 14), 28, 28}, ui::Color(68, 52, 20));
        painter.draw_hline({rx + 2, cy}, rsz - 4, ui::Color(44, 34, 14));
        painter.draw_vline({cx, ry + 2}, rsz - 4, ui::Color(44, 34, 14));

        // Expanding target lock square scaled by live RSSI
        int16_t rad = static_cast<int16_t>(4 + (static_cast<int32_t>(cur.live_db) * 30) / 255);
        ui::Color pcol = (cur.live_db > 155) ? red : ((cur.live_db > 90) ? gold : green);
        painter.draw_rectangle({static_cast<ui::Coord>(cx - rad), static_cast<ui::Coord>(cy - rad),
                                static_cast<ui::Dim>(rad * 2), static_cast<ui::Dim>(rad * 2)}, pcol);
        painter.fill_rectangle({static_cast<ui::Coord>(cx - 3), static_cast<ui::Coord>(cy - 3), 6, 6}, pcol);

        // Right: Numerical Proximity & Duty-Cycle Classifier
        const int16_t tx = static_cast<int16_t>(rx + rsz + 8);
        painter.draw_string({tx, ry + 2}, ui::Style{ui::font::fixed_8x16, bg, gold},
                            "CH" + to_string_dec_uint(cur.ch_num, 3) + " R:" + to_string_dec_uint(cur.live_db, 3));
        painter.draw_string({tx, ry + 22}, ui::font::fixed_5x8, bright, bg,
                            "PEAK: " + to_string_dec_uint(cur.peak_db, 3) + "  FLR: " + to_string_dec_uint(cur.floor_db, 3));
        painter.draw_string({tx, ry + 34}, ui::font::fixed_5x8, cyan, bg,
                            "DUTY CYCLE: " + to_string_dec_uint(duty_pct_, 3) + "%");

        const char* cls = (duty_pct_ >= 60 && cur.live_db > 110) ? "CLASS: STREAMING CAM!"
                          : (duty_pct_ >= 25)                     ? "CLASS: ACTIVE AP/TX"
                          : (cur.live_db > 60)                    ? "CLASS: BEACON / IDLE"
                                                                  : "CLASS: QUIET CHANNEL";
        const char* dist = (cur.live_db > 165)   ? "RANGE: < 2m HOTSPOT!"
                           : (cur.live_db > 115) ? "RANGE: 2-8m NEARBY"
                           : (cur.live_db > 65)  ? "RANGE: 8-20m ROOM"
                                                 : "RANGE: FAR / NOISE";
        painter.draw_string({tx, ry + 48}, ui::font::fixed_5x8,
                            (duty_pct_ >= 60 && cur.live_db > 110) ? red : gold, bg, cls);
        painter.draw_string({tx, ry + 62}, ui::font::fixed_5x8,
                            (cur.live_db > 165) ? red : bright, bg, dist);

        // Bottom: 46-Sample Live Waveform Trace (y+102..y+186)
        const ui::Rect sbox{r.left() + 6, r.top() + 102, r.width() - 12, 84};
        painter.fill_rectangle(sbox, ui::Color(14, 13, 12));
        painter.draw_rectangle(sbox, ui::Color(72, 54, 20));
        if (trace_) {
            int16_t px = -1, py = -1;
            for (size_t k = 0; k < TRACE_LEN; ++k) {
                uint8_t v = (*trace_)[(trace_head_ + k) % TRACE_LEN];
                int16_t sx = static_cast<int16_t>(sbox.left() + 4 + k * 5);
                int16_t sy = static_cast<int16_t>(sbox.bottom() - 4 - ((static_cast<int32_t>(v) * (sbox.height() - 8)) / 255));
                ui::Color tc = (v > 155) ? red : ((v > 95) ? gold : green);
                if (px >= 0) {
                    int16_t y0 = (py < sy) ? py : sy;
                    int16_t yh = (py < sy) ? (sy - py) : (py - sy);
                    if (yh < 2) yh = 2;
                    painter.fill_rectangle({sx, y0, 2, yh}, tc);
                    painter.fill_rectangle({px, py, 5, 2}, tc);
                }
                px = sx;
                py = sy;
            }
        }
        painter.draw_string({r.left() + 8, r.top() + 190}, ui::font::fixed_5x8, dim, bg,
                            "WHEEL: STEP CH | GEIGER AUDIO ON");
        return;
    }

    // -----------------------------------------------------------------------
    // VIEW 3: LIVE SCROLLING JAMMER / DEAUTH FLOOD EVENT LOG TABLE
    // -----------------------------------------------------------------------
    if (mode_ == WifiMode::GUARD) {
        std::string hdr = jam_alert_
                              ? ("!! RF JAM/FLOOD CH" + to_string_dec_uint(cur.ch_num) + " HITS:" + to_string_dec_uint(total_jams_))
                              : (std::string(btag) + " JAM/DEAUTH GUARD | JAMS:" + to_string_dec_uint(total_jams_));
        painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(r.top() + 4)},
                            ui::font::fixed_5x8, jam_alert_ ? red : gold, hbg, hdr);

        painter.fill_rectangle({r.left() + 4, r.top() + 18, r.width() - 8, 12}, ui::Color(22, 19, 14));
        painter.draw_string({r.left() + 6, r.top() + 20}, ui::font::fixed_5x8, dim, ui::Color(22, 19, 14),
                            "SEQ  CH   FREQ   RSSI  +DLT  ALERT");

        if (!events_ || ev_cnt_ == 0) {
            painter.draw_string({r.left() + 10, r.top() + 46}, ui::font::fixed_5x8, green, bg,
                                "AIRSPACE CLEAN // NO JAM SPIKES");
            painter.draw_string({r.left() + 10, r.top() + 62}, ui::font::fixed_5x8, dim, bg,
                                "WATCHING ALL CHANNELS FOR WIDEBAND");
            painter.draw_string({r.left() + 10, r.top() + 74}, ui::font::fixed_5x8, dim, bg,
                                "RF JAMMERS, DEAUTH FLOODS & ROGUE TX");
        } else {
            for (size_t i = 0; i < ev_cnt_ && i < MAX_EVENTS; ++i) {
                const auto& e = (*events_)[i];
                if (!e.used) continue;
                int16_t ey = static_cast<int16_t>(r.top() + 34 + i * 16);
                std::string row = "#" + to_string_dec_uint(e.seq, 3, '0') + " C" +
                                  to_string_dec_uint(e.ch_num, 3) + " " +
                                  to_string_dec_uint(e.freq_mhz, 4) + "M  " +
                                  to_string_dec_uint(e.rssi, 3) + "  +" +
                                  to_string_dec_uint(e.delta, 3) + "  " +
                                  (e.rssi > 200 ? "JAM!!" : "FLOOD");
                painter.draw_string({r.left() + 6, ey}, ui::font::fixed_5x8,
                                    (e.rssi > 200) ? red : gold, bg, row);
            }
        }

        // Bottom live sweep telemetry strip
        const ui::Rect fbox{r.left() + 5, r.top() + 168, r.width() - 10, 30};
        painter.fill_rectangle(fbox, ui::Color(16, 15, 13));
        painter.draw_rectangle(fbox, ui::Color(72, 54, 20));
        painter.draw_string({fbox.left() + 5, fbox.top() + 5}, ui::font::fixed_5x8, bright, ui::Color(16, 15, 13),
                            "SCAN: CH" + to_string_dec_uint(cur.ch_num) +
                            " LIVE:" + to_string_dec_uint(cur.live_db) +
                            " FLR:" + to_string_dec_uint(cur.floor_db));
        painter.draw_string({fbox.left() + 5, fbox.top() + 17}, ui::font::fixed_5x8,
                            logging_ ? green : dim, ui::Color(16, 15, 13),
                            logging_ ? "LOG: /LOGS/WIFI_OPS.CSV [ACTIVE]"
                                     : "TAP [LOG] TO RECORD ALERTS TO SD");
        return;
    }

    // -----------------------------------------------------------------------
    // VIEW 1: TRUE SCROLLING 28-ROW THERMAL WATERFALL + TOP-3 CHANNEL TABLE
    // -----------------------------------------------------------------------
    std::string hdr = std::string(btag) + " WATERFALL | HOT:C" + to_string_dec_uint(hot.ch_num) +
                      " BEST:C" + to_string_dec_uint(cln.ch_num);
    painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(r.top() + 4)},
                        ui::font::fixed_5x8, gold, hbg, hdr);

    const int16_t gx = static_cast<int16_t>(r.left() + 6);
    const int16_t gy = static_cast<int16_t>(r.top() + 18);
    const int16_t gw = 228;
    const int16_t gh = 112;  // 28 rows x 4px each
    painter.fill_rectangle({gx, gy, gw, gh}, ui::Color(12, 11, 13));
    painter.draw_rectangle({gx, gy, gw, gh}, ui::Color(72, 54, 20));

    int16_t slot_w = static_cast<int16_t>(gw / static_cast<int16_t>(count_));
    if (wfall_) {
        for (size_t row = 0; row < WF_ROWS; ++row) {
            size_t ridx = (wf_head_ + WF_ROWS - 1 - row) % WF_ROWS;
            int16_t py = static_cast<int16_t>(gy + 1 + row * 4);
            for (size_t c = 0; c < count_; ++c) {
                int16_t px = static_cast<int16_t>(gx + 2 + c * slot_w);
                painter.fill_rectangle({px, py, static_cast<ui::Dim>(slot_w - 1), 4},
                                       thermal_hornet((*wfall_)[ridx][c]));
            }
        }
    }

    // Channel numbers directly under waterfall
    for (size_t i = 0; i < count_; ++i) {
        int16_t bx = static_cast<int16_t>(gx + 2 + static_cast<int16_t>(i) * slot_w);
        std::string cl = to_string_dec_uint((*chs_)[i].ch_num);
        if (cl.size() > 2 && count_ > 10) cl = cl.substr(cl.size() - 2);
        painter.draw_string({bx, static_cast<ui::Coord>(gy + gh + 3)}, ui::font::fixed_5x8,
                            (i == active_) ? gold : dim, bg, cl);
    }

    // Compact Channel Intelligence Summary Card (y+144..y+198)
    const ui::Rect cbox{r.left() + 6, r.top() + 144, r.width() - 12, 54};
    painter.fill_rectangle(cbox, ui::Color(16, 15, 13));
    painter.draw_rectangle(cbox, ui::Color(72, 54, 20));
    painter.draw_string({cbox.left() + 5, cbox.top() + 5}, ui::font::fixed_5x8, red, ui::Color(16, 15, 13),
                        "BUSIEST : CH" + to_string_dec_uint(hot.ch_num, 3) + " (" +
                        to_string_dec_uint(static_cast<uint32_t>(hot.freq_hz / 1000000LL)) + "M) PK:" +
                        to_string_dec_uint(hot.peak_db));
    painter.draw_string({cbox.left() + 5, cbox.top() + 20}, ui::font::fixed_5x8, green, ui::Color(16, 15, 13),
                        "CLEANEST: CH" + to_string_dec_uint(cln.ch_num, 3) + " (" +
                        to_string_dec_uint(static_cast<uint32_t>(cln.freq_hz / 1000000LL)) + "M) PK:" +
                        to_string_dec_uint(cln.peak_db));
    painter.draw_string({cbox.left() + 5, cbox.top() + 36}, ui::font::fixed_5x8, cyan, ui::Color(16, 15, 13),
                        "TAP [WFAL]: CAM HUNT -> JAM GUARD");
}

WifiAuditView::WifiAuditView(ui::NavigationView& nav)
    : nav_{nav} {
    baseband::run_image(portapack::spi_flash::image_tag_capture);

    add_children({
        &txt_band,
        &field_lna,
        &field_vga,
        &field_amp,
        &txt_best,
        &canvas,
        &txt_status,
        &btn_band,
        &btn_mode,
        &btn_hold,
        &btn_log,
        &btn_clr,
    });

    txt_band.set_style(ui::Theme::getInstance()->fg_yellow);
    txt_best.set_style(ui::Theme::getInstance()->fg_green);
    txt_status.set_style(ui::Theme::getInstance()->fg_light);

    btn_band.on_select = [this](ui::Button&) {
        load_band(static_cast<uint8_t>((band_id_ + 1u) % 3u));
    };
    btn_mode.on_select = [this](ui::Button&) {
        uint8_t nm = (static_cast<uint8_t>(mode_) + 1u) % static_cast<uint8_t>(WifiMode::COUNT);
        set_mode(static_cast<WifiMode>(nm));
    };
    btn_hold.on_select = [this](ui::Button&) {
        hold_ch_ = !hold_ch_;
        btn_hold.set_text(hold_ch_ ? "HLD" : "SWP");
        txt_status.set(hold_ch_ ? "LOCKED CH (SPIN WHEEL TO STEP)" : "SWEEPING WIFI CHANNELS...");
    };
    btn_log.on_select = [this](ui::Button&) {
        logging_ = !logging_;
        btn_log.set_text(logging_ ? "LOG*" : "LOG");
        txt_status.set(logging_ ? "LOG -> /LOGS/WIFI_OPS.CSV" : "LOGGING STOPPED");
    };
    btn_clr.on_select = [this](ui::Button&) {
        for (auto& c : chs_) {
            c.peak_db = 0;
            c.live_db = 0;
            c.floor_db = 0;
            c.jam_hits = 0;
        }
        for (auto& row : wfall_) row.fill(0);
        trace_.fill(0);
        events_.fill(JamEvent{});
        ev_cnt_ = 0;
        jam_alert_ = false;
        total_jams_ = 0;
        txt_status.set("WATERFALL & EVENTS CLEARED");
    };

    if (!settings_.loaded()) {
        field_lna.set_value(32);
        field_vga.set_value(32);
    }

    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(15000000);
    receiver_model.set_baseband_bandwidth(20000000);
    receiver_model.enable();

    audio::set_rate(audio::Rate::Hz_24000);
    audio::output::start();

    load_band(0);
}

WifiAuditView::~WifiAuditView() {
    baseband::request_beep_stop();
    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();
}

void WifiAuditView::focus() {
    btn_band.focus();
}

bool WifiAuditView::on_encoder(const ui::EncoderEvent delta) {
    if (ch_count_ == 0) return false;
    int32_t next = static_cast<int32_t>(cur_idx_) + (delta > 0 ? 1 : -1);
    if (next < 0) next = static_cast<int32_t>(ch_count_ - 1);
    if (next >= static_cast<int32_t>(ch_count_)) next = 0;
    hold_ch_ = true;
    btn_hold.set_text("HLD");
    tune_channel(static_cast<size_t>(next));
    return true;
}

void WifiAuditView::set_mode(WifiMode m) {
    mode_ = m;
    baseband::request_beep_stop();
    if (mode_ == WifiMode::WFALL) {
        btn_mode.set_text("WFAL");
        hold_ch_ = false;
        btn_hold.set_text("SWP");
        txt_status.set("WATERFALL: 38-CH THERMAL MAP");
    } else if (mode_ == WifiMode::HUNT) {
        btn_mode.set_text("HUNT");
        hold_ch_ = true;
        btn_hold.set_text("HLD");
        trace_.fill(0);
        txt_status.set("HUNT: SWEEP FOR HIDDEN CAM/AP");
    } else {
        btn_mode.set_text("GRD");
        hold_ch_ = false;
        btn_hold.set_text("SWP");
        txt_status.set("GUARD: LIVE JAM/FLOOD LOG");
    }
}

void WifiAuditView::load_band(uint8_t band_id) {
    band_id_ = band_id % 3u;
    cur_idx_ = 0;
    jam_alert_ = false;
    trace_.fill(0);
    for (auto& row : wfall_) row.fill(0);

    if (band_id_ == 0) {
        ch_count_ = 14;
        for (size_t i = 0; i < 14; ++i) {
            int64_t f = (i == 13) ? 2484000000LL : (2412000000LL + static_cast<int64_t>(i) * 5000000LL);
            chs_[i] = {static_cast<uint16_t>(i + 1), f, 0, 0, 0, 0};
        }
        txt_band.set("2.4G CH 1-14");
        btn_band.set_text("2.4G");
    } else if (band_id_ == 1) {
        ch_count_ = 12;
        for (size_t i = 0; i < 12; ++i) {
            int64_t f = 5000000000LL + static_cast<int64_t>(kCh5gLow[i]) * 5000000LL;
            chs_[i] = {kCh5gLow[i], f, 0, 0, 0, 0};
        }
        txt_band.set("5G-L 36-112");
        btn_band.set_text("5G-L");
    } else {
        ch_count_ = 12;
        for (size_t i = 0; i < 12; ++i) {
            int64_t f = 5000000000LL + static_cast<int64_t>(kCh5gHigh[i]) * 5000000LL;
            chs_[i] = {kCh5gHigh[i], f, 0, 0, 0, 0};
        }
        txt_band.set("5G-H 116-165");
        btn_band.set_text("5G-H");
    }
    tune_channel(0);
}

void WifiAuditView::tune_channel(size_t idx) {
    if (idx >= ch_count_) idx = 0;
    cur_idx_ = idx;
    settle_frames_ = 0;
    acc_ = 0;
    samples_ = 0;
    receiver_model.set_target_frequency(chs_[idx].freq_hz);
}

void WifiAuditView::record_jam_event(uint16_t ch, int64_t freq_hz, uint8_t rssi, uint8_t delta) {
    ev_seq_++;
    for (size_t i = MAX_EVENTS - 1; i > 0; --i) {
        events_[i] = events_[i - 1];
    }
    events_[0] = JamEvent{true, ev_seq_, ch, static_cast<uint16_t>(freq_hz / 1000000LL), rssi, delta};
    if (ev_cnt_ < MAX_EVENTS) ev_cnt_++;

    if (logging_) {
        ensure_directory(u"LOGS");
        File f{};
        if (!f.append(u"LOGS/WIFI_OPS.CSV").is_valid()) {
            std::string line = "#" + to_string_dec_uint(ev_seq_) + ",CH" + to_string_dec_uint(ch) + "," +
                               to_string_dec_uint(static_cast<uint32_t>(freq_hz / 1000000LL)) + "MHz," +
                               "RSSI=" + to_string_dec_uint(rssi) + ",DELTA=+" + to_string_dec_uint(delta) + "\r\n";
            f.write(line.data(), line.size());
        }
    }
}

void WifiAuditView::on_rssi_stats(const RSSIStatistics& stats) {
    if (settle_frames_ < 2) {
        settle_frames_++;
        return;
    }

    acc_ += stats.max;
    samples_++;

    const uint8_t need = (mode_ == WifiMode::HUNT) ? 2 : 3;
    if (samples_ < need) return;

    uint8_t val = static_cast<uint8_t>(acc_ / samples_);
    acc_ = 0;
    samples_ = 0;

    auto& cur = chs_[cur_idx_];
    cur.live_db = val;
    if (val > cur.peak_db) cur.peak_db = val;

    if (cur.floor_db == 0) {
        cur.floor_db = val;
    } else {
        cur.floor_db = static_cast<uint8_t>((static_cast<uint16_t>(cur.floor_db) * 7u + val) / 8u);
    }

    // Update waterfall row when sweep completes a pass
    wfall_[wf_head_][cur_idx_] = val;
    if (!hold_ch_ && cur_idx_ + 1 == ch_count_) {
        wf_head_ = (wf_head_ + 1u) % WF_ROWS;
    }

    // Update HUNT trace & duty-cycle estimator
    if (mode_ == WifiMode::HUNT) {
        trace_[trace_head_] = val;
        trace_head_ = (trace_head_ + 1u) % TRACE_LEN;
        uint8_t active_s = 0;
        const uint8_t thr = static_cast<uint8_t>(cur.floor_db + 20 > 70 ? cur.floor_db + 20 : 70);
        for (size_t k = 0; k < TRACE_LEN; ++k) {
            if (trace_[k] >= thr) active_s++;
        }
        duty_pct_ = static_cast<uint8_t>((static_cast<uint16_t>(active_s) * 100u) / TRACE_LEN);
        if (val > 85) {
            uint32_t tone = 500u + static_cast<uint32_t>(val) * 9u;
            baseband::request_audio_beep(tone, 24000, 35);
        }
    }

    // Jammer / Deauth Flood Watchdog
    uint8_t delta = (val > cur.floor_db) ? static_cast<uint8_t>(val - cur.floor_db) : 0;
    if (mode_ == WifiMode::GUARD && val > 150 && delta > 40) {
        jam_alert_ = true;
        if (cur.jam_hits < 9999) cur.jam_hits++;
        total_jams_++;
        record_jam_event(cur.ch_num, cur.freq_hz, val, delta);
        txt_status.set("JAM/FLOOD CH" + to_string_dec_uint(cur.ch_num) + " R:" + to_string_dec_uint(val));
    } else if (mode_ == WifiMode::GUARD && val < 115) {
        jam_alert_ = false;
    }

    size_t busiest = 0;
    size_t cleanest = 0;
    for (size_t i = 1; i < ch_count_; ++i) {
        if (chs_[i].peak_db > chs_[busiest].peak_db) busiest = i;
        if (chs_[i].peak_db < chs_[cleanest].peak_db) cleanest = i;
    }

    txt_best.set("C" + to_string_dec_uint(chs_[busiest].ch_num, 2, '0'));
    canvas.set_data(&chs_, ch_count_, cur_idx_, band_id_, mode_, busiest, cleanest,
                    &wfall_, wf_head_, &trace_, trace_head_, duty_pct_,
                    &events_, ev_cnt_, jam_alert_, total_jams_, logging_);

    if (!hold_ch_) {
        tune_channel((cur_idx_ + 1) % ch_count_);
    }
}

}  // namespace ui::external_app::wifi_audit
