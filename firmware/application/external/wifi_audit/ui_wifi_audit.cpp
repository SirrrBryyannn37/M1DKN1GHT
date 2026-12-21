/*
 * M1DKN1GHT WiFi Ops - Easy Hidden Cam/AP Finder, 38-Ch Scanner, Jammer Alarm & Built-In Help
 */
#include "ui_wifi_audit.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "file.hpp"
#include "portapack.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <cstdio>
#include <cstdlib>

using namespace portapack;

namespace ui::external_app::wifi_audit {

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

static constexpr uint16_t kCh5gLow[12] = {36, 40, 44, 48, 52, 56, 60, 64, 100, 104, 108, 112};
static constexpr uint16_t kCh5gHigh[12] = {116, 120, 124, 128, 132, 136, 140, 149, 153, 157, 161, 165};

static uint8_t rssi_pct(uint8_t v) {
    return static_cast<uint8_t>((static_cast<uint16_t>(v) * 100u) / 255u);
}

static ui::Color thermal_m1dkn1ght(uint8_t v) {
    if (v < 28)  return ui::Color(6, 9, 16);
    if (v < 64)  return ui::Color(10, 26, 62);
    if (v < 105) return ui::Color(18, 68, 156);
    if (v < 150) return ui::Color(28, 136, 255);
    if (v < 195) return ui::Color(92, 212, 255);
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
    const ui::Color gold{92, 212, 255};
    const ui::Color amber{232, 128, 0};
    const ui::Color dim{108, 146, 204};
    const ui::Color bright{236, 244, 255};
    const ui::Color red{255, 52, 42};
    const ui::Color green{0, 224, 128};
    const ui::Color cyan{80, 224, 255};

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, jam_alert_ ? red : amber);

    const ui::Color hbg = jam_alert_ ? ui::Color(92, 16, 12) : ui::Color(10, 24, 54);
    painter.fill_rectangle({r.left() + 1, r.top() + 1, r.width() - 2, 14}, hbg);

    // -----------------------------------------------------------------------
    // MODE 4: BUILT-IN PLAIN-ENGLISH HELP
    // -----------------------------------------------------------------------
    if (mode_ == WifiMode::HELP) {
        painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(r.top() + 4)},
                            ui::font::fixed_5x8, gold, hbg, "WI-FI & HIDDEN CAM GUIDE");
        static constexpr const char* kH[9] = {
            "FIND: Walk around the room slowly.",
            "  Red box grows + beeps faster as",
            "  you near a router or spy cam!",
            "  'HIDDEN CAM!' = constant video.",
            "SCAN: Checks all channels & tells",
            "  you STRONGEST vs BEST FREE ch.",
            "ALRM: Watches for Wi-Fi jammers.",
            "2.4G button: Switches 2.4G / 5G.",
            "Spin WHEEL anytime to pick a ch."
        };
        for (size_t i = 0; i < 9; ++i) {
            painter.draw_string({r.left() + 8, static_cast<ui::Coord>(r.top() + 24 + i * 19)},
                                ui::font::fixed_5x8, (i == 0 || i == 4 || i == 6) ? cyan : bright, bg, kH[i]);
        }
        return;
    }

    if (!chs_ || count_ == 0) return;

    const auto& hot = (*chs_)[busiest_];
    const auto& cln = (*chs_)[cleanest_];
    const auto& cur = (*chs_)[active_ < count_ ? active_ : 0];
    const char* btag = (band_id_ == 0) ? "2.4G" : ((band_id_ == 1) ? "5G-L" : "5G-H");

    // -----------------------------------------------------------------------
    // MODE 1 (DEFAULT): EASY HIDDEN WI-FI CAM / ROUTER FINDER (0-100%)
    // -----------------------------------------------------------------------
    if (mode_ == WifiMode::FIND) {
        std::string hdr = std::string(btag) + " FINDER // CH " + to_string_dec_uint(cur.ch_num) +
                          "  (SPIN WHEEL=CH)";
        painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(r.top() + 4)},
                            ui::font::fixed_5x8, gold, hbg, hdr);

        const uint8_t pct = rssi_pct(cur.live_db);
        const uint8_t pkpct = rssi_pct(cur.peak_db);

        // Left: Expanding Proximity Target Box (76x76)
        const int16_t rx = static_cast<int16_t>(r.left() + 8);
        const int16_t ry = static_cast<int16_t>(r.top() + 20);
        const int16_t rsz = 76;
        const int16_t cx = static_cast<int16_t>(rx + rsz / 2);
        const int16_t cy = static_cast<int16_t>(ry + rsz / 2);
        painter.fill_rectangle({rx, ry, rsz, rsz}, ui::Color(14, 13, 12));
        painter.draw_rectangle({rx, ry, rsz, rsz}, ui::Color(24, 62, 136));
        painter.draw_rectangle({static_cast<ui::Coord>(cx - 28), static_cast<ui::Coord>(cy - 28), 56, 56}, ui::Color(14, 34, 74));
        painter.draw_rectangle({static_cast<ui::Coord>(cx - 14), static_cast<ui::Coord>(cy - 14), 28, 28}, ui::Color(24, 62, 136));
        painter.draw_hline({rx + 2, cy}, rsz - 4, ui::Color(14, 34, 74));
        painter.draw_vline({cx, ry + 2}, rsz - 4, ui::Color(14, 34, 74));

        int16_t rad = static_cast<int16_t>(4 + (static_cast<int32_t>(cur.live_db) * 30) / 255);
        ui::Color pcol = (pct >= 62) ? red : ((pct >= 36) ? gold : green);
        painter.draw_rectangle({static_cast<ui::Coord>(cx - rad), static_cast<ui::Coord>(cy - rad),
                                static_cast<ui::Dim>(rad * 2), static_cast<ui::Dim>(rad * 2)}, pcol);
        painter.fill_rectangle({static_cast<ui::Coord>(cx - 3), static_cast<ui::Coord>(cy - 3), 6, 6}, pcol);

        // Right: Plain-English Readout (ZERO raw 0-255 jargon!)
        const int16_t tx = static_cast<int16_t>(rx + rsz + 8);
        painter.draw_string({tx, ry + 2}, ui::Style{ui::font::fixed_8x16, bg, pcol},
                            "SIGNAL " + to_string_dec_uint(pct, 3) + "%");
        painter.draw_string({tx, ry + 22}, ui::font::fixed_5x8, bright, bg,
                            "BEST: " + to_string_dec_uint(pkpct) + "%  CH " + to_string_dec_uint(cur.ch_num));
        painter.draw_string({tx, ry + 35}, ui::font::fixed_5x8, cyan, bg,
                            "ACTIVITY: " + to_string_dec_uint(duty_pct_) + "% BUSY");

        const char* cls = (duty_pct_ >= 55 && pct >= 42) ? "POSSIBLE HIDDEN CAM!"
                          : (duty_pct_ >= 25)            ? "ACTIVE WI-FI ROUTER"
                          : (pct >= 25)                  ? "IDLE ROUTER / BEACON"
                                                         : "QUIET CHANNEL";
        const char* dist = (pct >= 64)   ? "DIST: RIGHT HERE (<6ft)"
                           : (pct >= 45) ? "DIST: SAME ROOM"
                           : (pct >= 26) ? "DIST: NEARBY ROOM"
                                         : "DIST: FAR / NOISE";
        painter.draw_string({tx, ry + 50}, ui::font::fixed_5x8,
                            (duty_pct_ >= 55 && pct >= 42) ? red : gold, bg, cls);
        painter.draw_string({tx, ry + 64}, ui::font::fixed_5x8,
                            (pct >= 64) ? red : bright, bg, dist);

        // Bottom: Live Signal History Line (y+102..y+184)
        const ui::Rect sbox{r.left() + 6, r.top() + 102, r.width() - 12, 82};
        painter.fill_rectangle(sbox, ui::Color(14, 13, 12));
        painter.draw_rectangle(sbox, ui::Color(24, 62, 136));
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
        painter.draw_string({r.left() + 8, r.top() + 189}, ui::font::fixed_5x8, dim, bg,
                            "WALK SLOWLY | GEIGER BEEP GETS HIGHER");
        return;
    }

    // -----------------------------------------------------------------------
    // MODE 3: JAMMER / ATTACK ALARM LOG
    // -----------------------------------------------------------------------
    if (mode_ == WifiMode::ALARM) {
        std::string hdr = jam_alert_
                              ? ("!! WI-FI JAMMING ON CH " + to_string_dec_uint(cur.ch_num) + " !!")
                              : (std::string(btag) + " JAMMER ALARM | ALERTS:" + to_string_dec_uint(total_jams_));
        painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(r.top() + 4)},
                            ui::font::fixed_5x8, jam_alert_ ? red : gold, hbg, hdr);

        painter.fill_rectangle({r.left() + 4, r.top() + 18, r.width() - 8, 12}, ui::Color(22, 19, 14));
        painter.draw_string({r.left() + 6, r.top() + 20}, ui::font::fixed_5x8, dim, ui::Color(22, 19, 14),
                            "NUM  CH   STRENGTH  JUMP  WARNING");

        if (!events_ || ev_cnt_ == 0) {
            painter.draw_string({r.left() + 10, r.top() + 48}, ui::font::fixed_5x8, green, bg,
                                "WI-FI SAFE - NO JAMMING DETECTED");
            painter.draw_string({r.left() + 10, r.top() + 66}, ui::font::fixed_5x8, dim, bg,
                                "WATCHING ALL CHANNELS FOR WI-FI");
            painter.draw_string({r.left() + 10, r.top() + 78}, ui::font::fixed_5x8, dim, bg,
                                "JAMMERS & SUDDEN ATTACK FLOODS.");
        } else {
            for (size_t i = 0; i < ev_cnt_ && i < MAX_EVENTS; ++i) {
                const auto& e = (*events_)[i];
                if (!e.used) continue;
                int16_t ey = static_cast<int16_t>(r.top() + 34 + i * 16);
                std::string row = "#" + to_string_dec_uint(e.seq, 3, '0') + " C" +
                                  to_string_dec_uint(e.ch_num, 3) + "    " +
                                  to_string_dec_uint(rssi_pct(e.rssi), 3) + "%    +" +
                                  to_string_dec_uint(rssi_pct(e.delta), 2) + "%  " +
                                  (e.rssi > 200 ? "JAM!!" : "FLOOD");
                painter.draw_string({r.left() + 6, ey}, ui::font::fixed_5x8,
                                    (e.rssi > 200) ? red : gold, bg, row);
            }
        }

        const ui::Rect fbox{r.left() + 5, r.top() + 168, r.width() - 10, 30};
        painter.fill_rectangle(fbox, ui::Color(10, 16, 30));
        painter.draw_rectangle(fbox, ui::Color(24, 62, 136));
        painter.draw_string({fbox.left() + 5, fbox.top() + 5}, ui::font::fixed_5x8, bright, ui::Color(10, 16, 30),
                            "CHECKING CH " + to_string_dec_uint(cur.ch_num) +
                            " (" + to_string_dec_uint(rssi_pct(cur.live_db)) + "% NOW)");
        painter.draw_string({fbox.left() + 5, fbox.top() + 17}, ui::font::fixed_5x8,
                            logging_ ? green : dim, ui::Color(10, 16, 30),
                            logging_ ? "SAVING ALERTS -> /LOGS/WIFI_OPS.CSV"
                                     : "TAP [SAVE] TO LOG ALERTS TO SD");
        return;
    }

    // -----------------------------------------------------------------------
    // MODE 2: 38-CH THERMAL HEAT-MAP + STRONGEST / BEST FREE CHANNEL
    // -----------------------------------------------------------------------
    std::string hdr = std::string(btag) + " SCAN | HOT:Ch" + to_string_dec_uint(hot.ch_num) +
                      " FREE:Ch" + to_string_dec_uint(cln.ch_num);
    painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(r.top() + 4)},
                        ui::font::fixed_5x8, gold, hbg, hdr);

    const int16_t gx = static_cast<int16_t>(r.left() + 6);
    const int16_t gy = static_cast<int16_t>(r.top() + 18);
    const int16_t gw = 228;
    const int16_t gh = 112;
    painter.fill_rectangle({gx, gy, gw, gh}, ui::Color(12, 11, 13));
    painter.draw_rectangle({gx, gy, gw, gh}, ui::Color(24, 62, 136));

    int16_t slot_w = static_cast<int16_t>(gw / static_cast<int16_t>(count_));
    if (wfall_) {
        for (size_t row = 0; row < WF_ROWS; ++row) {
            size_t ridx = (wf_head_ + WF_ROWS - 1 - row) % WF_ROWS;
            int16_t py = static_cast<int16_t>(gy + 1 + row * 4);
            for (size_t c = 0; c < count_; ++c) {
                int16_t px = static_cast<int16_t>(gx + 2 + c * slot_w);
                painter.fill_rectangle({px, py, static_cast<ui::Dim>(slot_w - 1), 4},
                                       thermal_m1dkn1ght((*wfall_)[ridx][c]));
            }
        }
    }

    for (size_t i = 0; i < count_; ++i) {
        int16_t bx = static_cast<int16_t>(gx + 2 + static_cast<int16_t>(i) * slot_w);
        std::string cl = to_string_dec_uint((*chs_)[i].ch_num);
        if (cl.size() > 2 && count_ > 10) cl = cl.substr(cl.size() - 2);
        painter.draw_string({bx, static_cast<ui::Coord>(gy + gh + 3)}, ui::font::fixed_5x8,
                            (i == active_) ? gold : dim, bg, cl);
    }

    const ui::Rect cbox{r.left() + 6, r.top() + 144, r.width() - 12, 54};
    painter.fill_rectangle(cbox, ui::Color(10, 16, 30));
    painter.draw_rectangle(cbox, ui::Color(24, 62, 136));
    painter.draw_string({cbox.left() + 5, cbox.top() + 5}, ui::font::fixed_5x8, red, ui::Color(10, 16, 30),
                        "STRONGEST: Ch " + to_string_dec_uint(hot.ch_num, 3) + " (" +
                        to_string_dec_uint(rssi_pct(hot.peak_db)) + "% BUSY)");
    painter.draw_string({cbox.left() + 5, cbox.top() + 20}, ui::font::fixed_5x8, green, ui::Color(10, 16, 30),
                        "BEST FREE: Ch " + to_string_dec_uint(cln.ch_num, 3) + " (" +
                        to_string_dec_uint(rssi_pct(cln.peak_db)) + "% QUIET)");
    painter.draw_string({cbox.left() + 5, cbox.top() + 36}, ui::font::fixed_5x8, cyan, ui::Color(10, 16, 30),
                        "RED=BUSY  BLACK=FREE  [SCAN]->ALRM");
}

WifiAuditView::WifiAuditView(ui::NavigationView& nav)
    : nav_{nav} {
    baseband::run_image(portapack::spi_flash::image_tag_capture);

    add_children({
        &txt_band, &field_lna, &field_vga, &field_amp, &txt_best,
        &canvas, &txt_status,
        &btn_band, &btn_mode, &btn_hold, &btn_log, &btn_clr,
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
        btn_hold.set_text(hold_ch_ ? "LOCK" : "AUTO");
        txt_status.set(hold_ch_ ? "LOCKED CH (SPIN WHEEL=CHANGE)" : "AUTO-SCANNING ALL CHANNELS");
    };
    btn_log.on_select = [this](ui::Button&) {
        logging_ = !logging_;
        btn_log.set_text(logging_ ? "SAV*" : "SAVE");
        if (logging_ && cur_idx_ < ch_count_) {
            log_ch_gps(chs_[cur_idx_]);
            txt_status.set("SAVED CH+GPS -> WIFI_OPS.CSV");
        } else {
            txt_status.set("LOGGING STOPPED");
        }
    };
    btn_clr.on_select = [this](ui::Button&) {
        for (auto& c : chs_) { c.peak_db = 0; c.live_db = 0; c.floor_db = 0; c.jam_hits = 0; c.has_gps = false; }
        for (auto& row : wfall_) row.fill(0);
        trace_.fill(0); events_.fill(JamEvent{}); ev_cnt_ = 0;
        jam_alert_ = false; total_jams_ = 0;
        txt_status.set("CLEARED");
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

    load_home_gps();
    load_band(0);
    set_mode(WifiMode::FIND);
}

void WifiAuditView::load_home_gps() {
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
                    my_lat_ = la;
                    my_lon_ = lo;
                    has_home_gps_ = true;
                }
            }
        }
    }
}

void WifiAuditView::on_gps(const GPSPosDataMessage& msg) {
    if (msg.lat != 0.0f || msg.lon != 0.0f) {
        my_lat_ = msg.lat;
        my_lon_ = msg.lon;
        has_live_gps_ = true;
    }
}

void WifiAuditView::log_ch_gps(const WifiChState& c) {
    ensure_directory(u"LOGS");
    File f{};
    if (!f.append(u"LOGS/WIFI_OPS.CSV").is_valid()) {
        const bool hg = c.has_gps || has_live_gps_ || has_home_gps_;
        const float la = c.has_gps ? c.peak_lat : my_lat_;
        const float lo = c.has_gps ? c.peak_lon : my_lon_;
        const char* gs = has_live_gps_ ? "LIVE" : (has_home_gps_ ? "HOME" : "NONE");
        std::string line = "PEAK,CH" + to_string_dec_uint(c.ch_num) + "," +
                           to_string_dec_uint(rssi_pct(c.peak_db)) + "%," +
                           (hg ? (fmt_deg(la, 5) + "," + fmt_deg(lo, 5)) : "0,0") +
                           "," + gs + "\r\n";
        f.write(line.data(), line.size());
    }
}

WifiAuditView::~WifiAuditView() {
    baseband::request_beep_stop();
    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();
}

void WifiAuditView::focus() { btn_band.focus(); }

bool WifiAuditView::on_encoder(const ui::EncoderEvent delta) {
    if (ch_count_ == 0) return false;
    int32_t next = static_cast<int32_t>(cur_idx_) + (delta > 0 ? 1 : -1);
    if (next < 0) next = static_cast<int32_t>(ch_count_ - 1);
    if (next >= static_cast<int32_t>(ch_count_)) next = 0;
    hold_ch_ = true;
    btn_hold.set_text("LOCK");
    tune_channel(static_cast<size_t>(next));
    return true;
}

void WifiAuditView::set_mode(WifiMode m) {
    mode_ = m;
    baseband::request_beep_stop();
    if (mode_ == WifiMode::FIND) {
        btn_mode.set_text("FIND");
        hold_ch_ = true;
        btn_hold.set_text("LOCK");
        trace_.fill(0);
        txt_status.set("FIND: WALK ROOM FOR CAM / AP");
    } else if (mode_ == WifiMode::SCAN) {
        btn_mode.set_text("SCAN");
        hold_ch_ = false;
        btn_hold.set_text("AUTO");
        txt_status.set("SCAN: CHECKING ALL CHANNELS");
    } else if (mode_ == WifiMode::ALARM) {
        btn_mode.set_text("ALRM");
        hold_ch_ = false;
        btn_hold.set_text("AUTO");
        txt_status.set("ALARM: WATCHING FOR JAMMERS");
    } else {
        btn_mode.set_text("HELP");
        txt_status.set("TAP [HELP] TO RETURN TO FIND");
        canvas.set_data(&chs_, ch_count_, cur_idx_, band_id_, mode_, 0, 0,
                        &wfall_, wf_head_, &trace_, trace_head_, duty_pct_,
                        &events_, ev_cnt_, jam_alert_, total_jams_, logging_);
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
        txt_band.set("2.4G Ch 1-14");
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
    const bool hg = has_live_gps_ || has_home_gps_;
    for (size_t i = MAX_EVENTS - 1; i > 0; --i) events_[i] = events_[i - 1];
    events_[0] = JamEvent{true, ev_seq_, ch, static_cast<uint16_t>(freq_hz / 1000000LL), rssi, delta, my_lat_, my_lon_, hg};
    if (ev_cnt_ < MAX_EVENTS) ev_cnt_++;

    if (logging_) {
        ensure_directory(u"LOGS");
        File f{};
        if (!f.append(u"LOGS/WIFI_OPS.CSV").is_valid()) {
            const char* gs = has_live_gps_ ? "LIVE" : (has_home_gps_ ? "HOME" : "NONE");
            std::string line = "#" + to_string_dec_uint(ev_seq_) + ",CH" + to_string_dec_uint(ch) + "," +
                               to_string_dec_uint(rssi_pct(rssi)) + "%," +
                               (hg ? (fmt_deg(my_lat_, 5) + "," + fmt_deg(my_lon_, 5)) : "0,0") +
                               "," + gs + "\r\n";
            f.write(line.data(), line.size());
        }
    }
}

void WifiAuditView::on_rssi_stats(const RSSIStatistics& stats) {
    if (mode_ == WifiMode::HELP) return;
    if (settle_frames_ < 2) { settle_frames_++; return; }

    acc_ += stats.max;
    samples_++;
    const uint8_t need = (mode_ == WifiMode::FIND) ? 2 : 3;
    if (samples_ < need) return;

    uint8_t val = static_cast<uint8_t>(acc_ / samples_);
    acc_ = 0; samples_ = 0;

    auto& cur = chs_[cur_idx_];
    cur.live_db = val;
    if (val > cur.peak_db) {
        cur.peak_db = val;
        if (has_live_gps_ || has_home_gps_) {
            cur.peak_lat = my_lat_;
            cur.peak_lon = my_lon_;
            cur.has_gps = true;
            if (logging_ && val > 100) log_ch_gps(cur);
        }
    }
    if ((has_live_gps_ || has_home_gps_) && !jam_alert_) {
        const float la = cur.has_gps ? cur.peak_lat : my_lat_;
        const float lo = cur.has_gps ? cur.peak_lon : my_lon_;
        txt_status.set(std::string(has_live_gps_ ? "GPS:" : "HOM:") + fmt_deg(la, 3) + "," + fmt_deg(lo, 3) +
                       " CH" + to_string_dec_uint(cur.ch_num));
    }
    cur.floor_db = (cur.floor_db == 0) ? val : static_cast<uint8_t>((static_cast<uint16_t>(cur.floor_db) * 7u + val) / 8u);

    wfall_[wf_head_][cur_idx_] = val;
    if (!hold_ch_ && cur_idx_ + 1 == ch_count_) wf_head_ = (wf_head_ + 1u) % WF_ROWS;

    if (mode_ == WifiMode::FIND) {
        trace_[trace_head_] = val;
        trace_head_ = (trace_head_ + 1u) % TRACE_LEN;
        uint8_t active_s = 0;
        const uint8_t thr = static_cast<uint8_t>(cur.floor_db + 20 > 70 ? cur.floor_db + 20 : 70);
        for (size_t k = 0; k < TRACE_LEN; ++k) if (trace_[k] >= thr) active_s++;
        duty_pct_ = static_cast<uint8_t>((static_cast<uint16_t>(active_s) * 100u) / TRACE_LEN);
        if (val > 85) baseband::request_audio_beep(500u + static_cast<uint32_t>(val) * 9u, 24000, 35);
    }

    uint8_t delta = (val > cur.floor_db) ? static_cast<uint8_t>(val - cur.floor_db) : 0;
    if (mode_ == WifiMode::ALARM && val > 150 && delta > 40) {
        jam_alert_ = true;
        if (cur.jam_hits < 9999) cur.jam_hits++;
        total_jams_++;
        record_jam_event(cur.ch_num, cur.freq_hz, val, delta);
        txt_status.set("JAM ALERT ON CH " + to_string_dec_uint(cur.ch_num) + "!");
    } else if (mode_ == WifiMode::ALARM && val < 115) {
        jam_alert_ = false;
    }

    size_t busiest = 0, cleanest = 0;
    for (size_t i = 1; i < ch_count_; ++i) {
        if (chs_[i].peak_db > chs_[busiest].peak_db) busiest = i;
        if (chs_[i].peak_db < chs_[cleanest].peak_db) cleanest = i;
    }

    txt_best.set("C" + to_string_dec_uint(chs_[busiest].ch_num, 2, '0'));
    canvas.set_data(&chs_, ch_count_, cur_idx_, band_id_, mode_, busiest, cleanest,
                    &wfall_, wf_head_, &trace_, trace_head_, duty_pct_,
                    &events_, ev_cnt_, jam_alert_, total_jams_, logging_);

    if (!hold_ch_) tune_channel((cur_idx_ + 1) % ch_count_);
}

}  // namespace ui::external_app::wifi_audit
