/*
 * ARMED-GHOST-v9 OpsecGuard - 6-Band RF TSCM & BLE Tail-Guard Implementation
 */
#include "ui_opsec_guard.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "file.hpp"
#include "file_path.hpp"
#include "portapack.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <cstdio>
#include <cstring>

using namespace portapack;

namespace ui::external_app::opsec_guard {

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

static uint8_t detect_tracker_kind(const uint8_t* data, uint8_t len) {
    uint8_t i = 0;
    while (i + 1 < len) {
        uint8_t flen = data[i];
        if (flen == 0 || i + flen >= len) break;
        uint8_t ftype = data[i + 1];
        if (ftype == 0xFF && flen >= 4) {
            uint16_t cid = static_cast<uint16_t>(data[i + 2] | (data[i + 3] << 8));
            if (cid == 0x004C && flen >= 5 && (data[i + 4] == 0x12 || data[i + 4] == 0x07)) {
                return 1;  // Apple AirTag / FindMy
            }
        }
        if ((ftype == 0x02 || ftype == 0x03 || ftype == 0x16) && flen >= 3) {
            uint16_t uuid = static_cast<uint16_t>(data[i + 2] | (data[i + 3] << 8));
            if (uuid == 0xFEED) return 2;  // Tile tracker
            if (uuid == 0xFD5A) return 3;  // Samsung SmartTag
        }
        i = static_cast<uint8_t>(i + flen + 1);
    }
    return 0;
}

static const char* kind_label(uint8_t k) {
    if (k == 1) return "AIRTAG!";
    if (k == 2) return "TILE!  ";
    if (k == 3) return "SMRTTAG";
    return "BLE-DEV";
}

/* ThreatCanvas **********************************************************/

void ThreatCanvas::set_rf_state(const std::array<BandState, NUM_BANDS>* bands, size_t cur_band, bool calibrated, uint8_t threat_lvl) {
    ble_mode_ = false;
    bands_ = bands;
    cur_band_ = cur_band;
    calibrated_ = calibrated;
    threat_lvl_ = threat_lvl;
    set_dirty();
}

void ThreatCanvas::set_ble_state(const std::array<TailEntry, MAX_TAILS>* tails, uint8_t ch, uint8_t threat_lvl) {
    ble_mode_ = true;
    tails_ = tails;
    ble_ch_ = ch;
    threat_lvl_ = threat_lvl;
    set_dirty();
}

void ThreatCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg(6, 8, 22);
    painter.fill_rectangle(r, bg);

    ui::Color border = (threat_lvl_ >= 2) ? ui::Color(255, 24, 110)
                     : (threat_lvl_ == 1) ? ui::Color(255, 132, 0)
                                          : ui::Color(92, 212, 255);
    painter.draw_rectangle(r, border);

    // M1DKN1GHT Cobalt Blue header stripe
    for (int16_t i = 0; i < 23; ++i) {
        uint8_t cg = static_cast<uint8_t>(96 + (i * 124) / 22);
        uint8_t cr = static_cast<uint8_t>(18 + (i * 76) / 22);
        painter.fill_rectangle({static_cast<ui::Coord>(r.left() + 4 + i * 10), static_cast<ui::Coord>(r.top() + 2), 10, 2}, ui::Color(cr, cg, 255));
    }

    if (!ble_mode_) {
        painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(r.top() + 7)},
                            ui::font::fixed_5x8, ui::Color(0, 220, 255), bg,
                            calibrated_ ? "6-BAND TSCM [FLOOR LOCKED]" : "6-BAND TSCM [UNCALIBRATED]");
        if (!bands_) return;

        for (size_t i = 0; i < NUM_BANDS; ++i) {
            const auto& b = (*bands_)[i];
            int16_t ry = static_cast<int16_t>(r.top() + 20 + static_cast<int16_t>(i) * 28);
            bool active = (i == cur_band_);

            ui::Color tag_col = b.alert ? ui::Color(255, 40, 120)
                              : active  ? ui::Color(0, 225, 255)
                                        : ui::Color(150, 165, 255);
            painter.draw_string({static_cast<ui::Coord>(r.left() + 6), ry}, ui::font::fixed_5x8, tag_col, bg, b.name);

            int16_t delta = static_cast<int16_t>(b.live_db - b.base_db);
            std::string val = "RSSI:" + to_string_dec_int(b.live_db, 3);
            if (calibrated_) {
                val += (delta >= 0 ? " +" : " ") + to_string_dec_int(delta);
            }
            if (b.alert) val += " [ALERT!]";
            painter.draw_string({static_cast<ui::Coord>(r.left() + 92), ry}, ui::font::fixed_5x8,
                                b.alert ? ui::Color(255, 50, 130) : ui::Color(210, 225, 255), bg, val);

            // Bar meter background (228 x 12)
            int16_t bx = static_cast<int16_t>(r.left() + 6);
            int16_t by = static_cast<int16_t>(ry + 10);
            int16_t bw = 228;
            painter.fill_rectangle({bx, by, bw, 11}, ui::Color(14, 18, 46));
            painter.draw_rectangle({bx, by, bw, 11}, active ? ui::Color(160, 60, 255) : ui::Color(36, 42, 102));

            // Map raw RSSI (0..255) to pixels
            int32_t fill_w = (static_cast<int32_t>(b.live_db) * (bw - 2)) / 255;
            if (fill_w < 0) fill_w = 0;
            if (fill_w > bw - 2) fill_w = bw - 2;

            // Blue-to-purple-to-magenta gradient segments
            for (int16_t px = 0; px < fill_w; px += 4) {
                int16_t seg = (fill_w - px >= 4) ? 4 : static_cast<int16_t>(fill_w - px);
                uint8_t cr = static_cast<uint8_t>((px * 240) / bw);
                uint8_t cg = static_cast<uint8_t>(215 - (px * 185) / bw);
                uint8_t cb = static_cast<uint8_t>(255 - (px * 90) / bw);
                if (b.alert) { cr = 255; cg = 35; cb = 120; }
                painter.fill_rectangle({static_cast<ui::Coord>(bx + 1 + px), static_cast<ui::Coord>(by + 1), seg, 9},
                                       ui::Color(cr, cg, cb));
            }

            // Baseline tick + Peak tick
            int32_t base_x = (static_cast<int32_t>(b.base_db) * (bw - 2)) / 255;
            if (calibrated_ && base_x >= 0 && base_x < bw - 2) {
                painter.draw_vline({static_cast<ui::Coord>(bx + 1 + base_x), by}, 11, ui::Color(92, 212, 255));
            }
            int32_t peak_x = (static_cast<int32_t>(b.peak_db) * (bw - 2)) / 255;
            if (peak_x >= 0 && peak_x < bw - 2) {
                painter.draw_vline({static_cast<ui::Coord>(bx + 1 + peak_x), by}, 11, ui::Color::white());
            }
        }
    } else {
        std::string hdr = "BLE TAIL-GUARD CH" + to_string_dec_uint(ble_ch_) + " [TRACKER RADAR]";
        painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(r.top() + 7)},
                            ui::font::fixed_5x8, ui::Color(190, 90, 255), bg, hdr);
        if (!tails_) return;

        size_t shown = 0;
        for (size_t i = 0; i < MAX_TAILS && shown < 9; ++i) {
            const auto& t = (*tails_)[i];
            if (!t.used) continue;
            int16_t ry = static_cast<int16_t>(r.top() + 20 + static_cast<int16_t>(shown) * 18);
            bool danger = (t.tag_kind != 0) || (t.dwell_s >= 30);

            ui::Color row_col = (t.tag_kind != 0) ? ui::Color(255, 40, 120)
                              : (t.dwell_s >= 30) ? ui::Color(92, 212, 255)
                                                  : ui::Color(100, 195, 255);
            std::string mac_s = to_string_hex(t.mac[3], 2) + ":" + to_string_hex(t.mac[4], 2) + ":" + to_string_hex(t.mac[5], 2);
            std::string line = std::string(kind_label(t.tag_kind)) + " " + mac_s +
                               " " + to_string_dec_int(t.rssi, 3) + "dB " +
                               to_string_dec_uint(t.dwell_s, 3) + "s" +
                               (t.has_gps ? " G" : "");
            painter.draw_string({static_cast<ui::Coord>(r.left() + 6), ry}, ui::font::fixed_5x8, row_col, bg, line);

            // Persistence risk bar
            int16_t fill_w = static_cast<int16_t>((t.dwell_s > 60 ? 60 : t.dwell_s) * 226 / 60);
            painter.fill_rectangle({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(ry + 9), 228, 5}, ui::Color(14, 18, 46));
            painter.fill_rectangle({static_cast<ui::Coord>(r.left() + 7), static_cast<ui::Coord>(ry + 10), fill_w, 3},
                                   danger ? ui::Color(255, 45, 130) : ui::Color(90, 80, 255));
            shown++;
        }
        if (shown == 0) {
            painter.draw_string({static_cast<ui::Coord>(r.left() + 28), static_cast<ui::Coord>(r.top() + 92)},
                                ui::font::fixed_5x8, ui::Color(110, 140, 240), bg, "MONITORING CH37/38/39 FOR TRACKERS...");
        }
    }
}

/* OpsecGuardView ********************************************************/

OpsecGuardView::OpsecGuardView(ui::NavigationView& nav)
    : nav_{nav} {
    bands_[0] = {"315M BUG/FOB", 315000000LL, 0, 18, 0, false};
    bands_[1] = {"433M ISM/KEY", 433920000LL, 0, 18, 0, false};
    bands_[2] = {"915M LORA/TX", 915000000LL, 0, 18, 0, false};
    bands_[3] = {"1.2G SPY CAM", 1280000000LL, 0, 18, 0, false};
    bands_[4] = {"2.4G WIFI/BT", 2437000000LL, 0, 18, 0, false};
    bands_[5] = {"5.8G FPV/CAM", 5800000000LL, 0, 18, 0, false};

    add_children({
        &txt_hdr,
        &field_lna,
        &field_vga,
        &field_amp,
        &txt_lvl,
        &canvas,
        &txt_stat1,
        &txt_stat2,
        &btn_mode,
        &btn_calib,
        &btn_mute,
        &btn_clear,
    });

    txt_hdr.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_lvl.set_style(ui::Theme::getInstance()->fg_green);
    txt_stat1.set_style(ui::Theme::getInstance()->fg_light);
    txt_stat2.set_style(ui::Theme::getInstance()->fg_magenta);

    ensure_directory(logs_dir);
    log_file_.append(logs_dir / u"OPSEC_GUARD.TXT");
    load_home_gps(my_lat_, my_lon_, has_home_gps_);

    btn_mode.on_select = [this](ui::Button&) {
        if (ble_mode_) enter_rf_mode();
        else enter_ble_mode();
    };
    btn_calib.on_select = [this](ui::Button&) { calibrate_floor(); };
    btn_mute.on_select = [this](ui::Button&) {
        mute_ = !mute_;
        btn_mute.set_text(mute_ ? "MUTE" : "BEEP");
    };
    btn_clear.on_select = [this](ui::Button&) {
        alerts_ = 0;
        threat_lvl_ = 0;
        for (auto& b : bands_) { b.peak_db = 0; b.alert = false; }
        for (auto& t : tails_) t = TailEntry{};
        if (ble_mode_) {
            canvas.set_ble_state(&tails_, ble_ch_, threat_lvl_);
        } else {
            canvas.set_rf_state(&bands_, cur_band_, calibrated_, threat_lvl_);
        }
        update_banner();
    };

    if (!settings_.loaded()) {
        field_lna.set_value(32);
        field_vga.set_value(32);
    }

    sig_tick_ = rtc_time::signal_tick_second += [this]() { on_tick_second(); };

    enter_rf_mode();
}

OpsecGuardView::~OpsecGuardView() {
    rtc_time::signal_tick_second -= sig_tick_;
    stop_radio();
}

void OpsecGuardView::focus() {
    btn_calib.focus();
}

void OpsecGuardView::stop_radio() {
    if (baseband::is_image_running()) {
        baseband::request_beep_stop();
    }
    receiver_model.disable();
    audio::output::stop();
    baseband::shutdown();
}

void OpsecGuardView::enter_rf_mode() {
    stop_radio();
    ble_mode_ = false;
    cur_band_ = 0;
    band_acc_ = 0;
    band_cnt_ = 0;
    settle_frames_ = 2;
    txt_hdr.set("OPSEC: 6-BAND");
    btn_mode.set_text("BLE GRD");
    btn_calib.set_text("CALIB");
    txt_stat2.set(calibrated_ ? "FLOOR LOCKED! WATCH +10 RSSI" : "TAP CALIB TO LOCK ROOM FLOOR");

    baseband::run_image(portapack::spi_flash::image_tag_capture);
    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(4000000);
    receiver_model.set_baseband_bandwidth(2500000);
    baseband::set_sample_rate(500000, OversampleRate::x8);
    audio::set_rate(audio::Rate::Hz_24000);
    audio::output::start();
    receiver_model.enable();
    tune_band(0);
    canvas.set_rf_state(&bands_, cur_band_, calibrated_, threat_lvl_);
    update_banner();
}

void OpsecGuardView::enter_ble_mode() {
    stop_radio();
    ble_mode_ = true;
    ble_ch_ = 37;
    txt_hdr.set("OPSEC: TAILGRD");
    btn_mode.set_text("RF TSCM");
    btn_calib.set_text("CLR TK");
    txt_stat2.set("BLE CH37-39 VISUAL ALERT ONLY");

    baseband::run_image(portapack::spi_flash::image_tag_btle_rx);
    receiver_model.set_modulation(ReceiverModel::Mode::WidebandFMAudio);
    receiver_model.set_sampling_rate(4000000);
    receiver_model.set_baseband_bandwidth(4000000);
    receiver_model.set_target_frequency(2402000000LL);
    receiver_model.enable();
    baseband::set_btlerx(37);
    canvas.set_ble_state(&tails_, ble_ch_, threat_lvl_);
    update_banner();
}

void OpsecGuardView::tune_band(size_t idx) {
    cur_band_ = idx % NUM_BANDS;
    band_acc_ = 0;
    band_cnt_ = 0;
    settle_frames_ = 2;
    receiver_model.set_target_frequency(bands_[cur_band_].freq_hz);
}

void OpsecGuardView::calibrate_floor() {
    if (ble_mode_) {
        for (auto& t : tails_) t = TailEntry{};
        threat_lvl_ = 0;
        txt_stat2.set("BLE TRACKER LIST CLEARED");
        canvas.set_ble_state(&tails_, ble_ch_, threat_lvl_);
        update_banner();
        return;
    }
    for (auto& b : bands_) {
        b.base_db = (b.live_db > 5) ? b.live_db : 18;
        b.peak_db = b.live_db;
        b.alert = false;
    }
    calibrated_ = true;
    threat_lvl_ = 0;
    txt_stat2.set("FLOOR LOCKED! WATCH +10 RSSI");
    canvas.set_rf_state(&bands_, cur_band_, calibrated_, threat_lvl_);
}

void OpsecGuardView::on_rssi_stats(const RSSIStatistics& stats) {
    if (settle_frames_ > 0) {
        --settle_frames_;
        return;
    }
    band_acc_ = static_cast<int16_t>(band_acc_ + stats.max);
    band_cnt_++;
    if (band_cnt_ >= 4) {
        int16_t avg = static_cast<int16_t>(band_acc_ / band_cnt_);
        auto& b = bands_[cur_band_];
        b.live_db = avg;
        if (avg > b.peak_db) b.peak_db = avg;
        if (calibrated_ && (avg - b.base_db >= 10)) {
            if (!b.alert) {
                alerts_++;
                const bool have_gps = has_live_gps_ || has_home_gps_;
                std::string ginfo = have_gps ? (" GPS=" + fmt_deg5(my_lat_) + "," + fmt_deg5(my_lon_)) : "";
                log_file_.write_entry(rtc_time::now(), "RF_ALERT " + std::string(b.name) + " +" + to_string_dec_int(avg - b.base_db) + " RSSI" + ginfo);
                log_gps_csv("RF_ALERT", b.name, avg, 0, my_lat_, my_lon_, have_gps);
                if (!mute_) baseband::request_audio_beep(1800, 24000, 60);
            }
            b.alert = true;
        } else if (calibrated_ && (avg - b.base_db < 6)) {
            b.alert = false;
        }

        uint8_t lvl = 0;
        for (const auto& x : bands_) {
            if (x.alert) lvl = 2;
            else if (calibrated_ && (x.live_db - x.base_db >= 6) && lvl < 1) lvl = 1;
        }
        threat_lvl_ = lvl;
        tune_band((cur_band_ + 1) % NUM_BANDS);
        canvas.set_rf_state(&bands_, cur_band_, calibrated_, threat_lvl_);
        update_banner();
    }
}

void OpsecGuardView::on_ble_packet(const BlePacketData* pkt) {
    if (!pkt) return;
    uint8_t kind = detect_tracker_kind(pkt->data, pkt->dataLen);
    TailEntry* slot = nullptr;
    TailEntry* empty = nullptr;
    TailEntry* oldest = &tails_[0];
    for (auto& t : tails_) {
        if (t.used && std::memcmp(t.mac, pkt->macAddress, 6) == 0) { slot = &t; break; }
        if (!t.used && !empty) empty = &t;
        if (t.used && t.age_s > oldest->age_s) oldest = &t;
    }
    const bool have_gps = has_live_gps_ || has_home_gps_;
    int16_t cal_dbm = static_cast<int16_t>(pkt->max_dB) - 62;
    if (cal_dbm < -98) cal_dbm = -98;
    if (cal_dbm > -28) cal_dbm = -28;
    if (!slot) {
        slot = empty ? empty : oldest;
        *slot = TailEntry{};
        slot->used = true;
        std::memcpy(slot->mac, pkt->macAddress, 6);
        slot->rssi = cal_dbm;
        slot->peak_rssi = cal_dbm;
        if (have_gps) {
            slot->peak_lat = my_lat_;
            slot->peak_lon = my_lon_;
            slot->has_gps = true;
        }
    } else {
        slot->rssi = static_cast<int16_t>((slot->rssi * 3 + cal_dbm) / 4);
        if (cal_dbm >= slot->peak_rssi) {
            slot->peak_rssi = cal_dbm;
            if (have_gps) {
                slot->peak_lat = my_lat_;
                slot->peak_lon = my_lon_;
                slot->has_gps = true;
            }
        } else if (!slot->has_gps && have_gps) {
            slot->peak_lat = my_lat_;
            slot->peak_lon = my_lon_;
            slot->has_gps = true;
        }
    }
    if (kind != 0) slot->tag_kind = kind;
    slot->hits++;
    slot->age_s = 0;

    if (slot->hits == 1 && slot->has_gps) {
        std::string mac_full = to_string_hex(slot->mac[0], 2) + ":" + to_string_hex(slot->mac[1], 2) + ":" +
                               to_string_hex(slot->mac[2], 2) + ":" + to_string_hex(slot->mac[3], 2) + ":" +
                               to_string_hex(slot->mac[4], 2) + ":" + to_string_hex(slot->mac[5], 2);
        log_gps_csv(kind != 0 ? kind_label(kind) : "BLE_MAC", mac_full.c_str(), slot->peak_rssi, slot->dwell_s,
                    slot->peak_lat, slot->peak_lon, true);
    }

    if (kind != 0 && slot->hits == 1) {
        alerts_++;
        std::string ginfo = slot->has_gps ? (" GPS=" + fmt_deg5(slot->peak_lat) + "," + fmt_deg5(slot->peak_lon)) : "";
        log_file_.write_entry(rtc_time::now(), "TRACKER_FOUND " + std::string(kind_label(kind)) +
                              " " + to_string_hex_array(slot->mac, 6) + ginfo);
        threat_lvl_ = 2;
        txt_stat2.set(slot->has_gps
                          ? ("ALRT " + fmt_deg3(slot->peak_lat) + "," + fmt_deg3(slot->peak_lon))
                          : ("VISUAL ALERT: " + std::string(kind_label(kind)) + " SEEN!"));
        canvas.set_ble_state(&tails_, ble_ch_, threat_lvl_);
        update_banner();
    }
}

void OpsecGuardView::on_gps(const GPSPosDataMessage* msg) {
    if (!msg) return;
    if (msg->lat < -90.0f || msg->lat > 90.0f || msg->lon < -180.0f || msg->lon > 180.0f) return;
    my_lat_ = msg->lat;
    my_lon_ = msg->lon;
    my_sats_ = msg->satinuse;
    has_live_gps_ = true;
    update_banner();
}

void OpsecGuardView::log_gps_csv(const char* kind, const char* id, int16_t rssi, uint16_t dwell_s, float lat, float lon, bool has_gps) {
    ensure_directory(logs_dir);
    File f{};
    if (!f.append(logs_dir / u"OPSEC_GPS.CSV").is_valid()) {
        std::string line = std::string(kind) + "," + std::string(id) + "," +
                           to_string_dec_int(rssi) + "," + to_string_dec_uint(dwell_s) + "," +
                           (has_gps ? (fmt_deg5(lat) + "," + fmt_deg5(lon) + "," + (has_live_gps_ ? "LIVE" : "HOME"))
                                    : "0,0,NONE") + "\r\n";
        f.write(line.data(), line.size());
    }
}

void OpsecGuardView::on_tick_second() {
    if (!ble_mode_) return;
    static constexpr uint8_t kChs[3] = {37, 38, 39};
    static constexpr int64_t kFreqs[3] = {2402000000LL, 2426000000LL, 2480000000LL};
    dwell_ticks_ = static_cast<uint8_t>((dwell_ticks_ + 1) % 3);
    ble_ch_ = kChs[dwell_ticks_];
    receiver_model.set_target_frequency(kFreqs[dwell_ticks_]);
    baseband::set_btlerx(ble_ch_);

    uint8_t lvl = 0;
    for (auto& t : tails_) {
        if (!t.used) continue;
        t.age_s++;
        if (t.age_s <= 15) t.dwell_s++;
        if (t.age_s > 90) t.used = false;
        if (t.used) {
            if (t.tag_kind != 0) lvl = 2;
            else if (t.dwell_s >= 30 && lvl < 2) lvl = 2;
            else if (t.dwell_s >= 12 && lvl < 1) lvl = 1;
        }
    }
    threat_lvl_ = lvl;
    canvas.set_ble_state(&tails_, ble_ch_, threat_lvl_);
    update_banner();
}

void OpsecGuardView::update_banner() {
    if (threat_lvl_ >= 2) {
        txt_lvl.set("ALRT");
        txt_lvl.set_style(ui::Theme::getInstance()->fg_red);
        txt_stat1.set("THREAT DETECTED! ALERTS:" + to_string_dec_uint(alerts_));
    } else if (threat_lvl_ == 1) {
        txt_lvl.set("WARN");
        txt_lvl.set_style(ui::Theme::getInstance()->fg_yellow);
        txt_stat1.set("ELEVATED ACTIVITY | ALERTS:" + to_string_dec_uint(alerts_));
    } else {
        txt_lvl.set("SAFE");
        txt_lvl.set_style(ui::Theme::getInstance()->fg_green);
        txt_stat1.set(ble_mode_ ? "BLE TAIL-GUARD ACTIVE (CH37-39)"
                                : "6-BAND TSCM CLEAR | ALERTS:" + to_string_dec_uint(alerts_));
    }
    if (has_live_gps_ || has_home_gps_) {
        std::string gsrc = has_live_gps_ ? "GPS:" : "HOM:";
        txt_stat2.set(gsrc + fmt_deg3(my_lat_) + "," + fmt_deg3(my_lon_) + " -> OPSEC_GPS.CSV");
    }
}

}  // namespace ui::external_app::opsec_guard
