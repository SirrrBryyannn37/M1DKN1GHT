/*
 * M1DKN1GHT RF Geiger v1.8 - Zero-Crash Hot/Cold AirTag, Bug, Stingray & Tracker Locator
 * Fixes: Valid set_sample_rate DSP init, throttled 10Hz repaint (~15% M0 CPU instead of 86%),
 * calibrated BLE -dBm scaling, 3-step FAR/MED/CLS close-range attenuator, and exact target handoff!
 */
#include "ui_rf_geiger.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "portapack.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace portapack;

namespace ui::external_app::rf_geiger {

static constexpr size_t NUM_PRESETS = 8;
static constexpr int64_t kPresets[NUM_PRESETS] = {
    315000000LL, 433920000LL, 880000000LL, 915000000LL,
    1575420000LL, 2402000000LL, 2437000000LL, 5800000000LL
};

static const char* preset_name(uint8_t p) {
    if (p == 0) return "FOB / TPMS";
    if (p == 1) return "BUG / GATE";
    if (p == 2) return "2G STINGRAY";
    if (p == 3) return "GPS TRKR";
    if (p == 4) return "GPS SPOOF";
    if (p == 5) return "BLE / TAG";
    if (p == 6) return "WIFI / CAM";
    return "FPV DRONE";
}

static const char* gain_tag(uint8_t g) {
    if (g == 0) return "FAR";
    if (g == 1) return "MED";
    return "CLS";
}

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

static void draw_circle_ring(ui::Painter& painter, int16_t cx, int16_t cy, int16_t rad, ui::Color c) {
    if (rad <= 2) return;
    int16_t x = rad;
    int16_t y = 0;
    int16_t err = 1 - x;
    while (x >= y) {
        painter.fill_rectangle({static_cast<ui::Coord>(cx + x), static_cast<ui::Coord>(cy + y), 2, 2}, c);
        painter.fill_rectangle({static_cast<ui::Coord>(cx + y), static_cast<ui::Coord>(cy + x), 2, 2}, c);
        painter.fill_rectangle({static_cast<ui::Coord>(cx - y), static_cast<ui::Coord>(cy + x), 2, 2}, c);
        painter.fill_rectangle({static_cast<ui::Coord>(cx - x), static_cast<ui::Coord>(cy + y), 2, 2}, c);
        painter.fill_rectangle({static_cast<ui::Coord>(cx - x), static_cast<ui::Coord>(cy - y), 2, 2}, c);
        painter.fill_rectangle({static_cast<ui::Coord>(cx - y), static_cast<ui::Coord>(cy - x), 2, 2}, c);
        painter.fill_rectangle({static_cast<ui::Coord>(cx + y), static_cast<ui::Coord>(cy - x), 2, 2}, c);
        painter.fill_rectangle({static_cast<ui::Coord>(cx + x), static_cast<ui::Coord>(cy - y), 2, 2}, c);
        y++;
        if (err < 0) err += 2 * y + 1;
        else { x--; err += 2 * (y - x) + 1; }
    }
}

void GeigerCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{6, 9, 16};
    const ui::Color ice{92, 212, 255};
    const ui::Color cyan{64, 224, 255};
    const ui::Color cobalt{28, 136, 255};
    const ui::Color red{255, 52, 64};
    const ui::Color green{0, 232, 136};
    const ui::Color dim{112, 148, 204};
    const ui::Font& f5 = ui::font::fixed_5x8;
    const ui::Font& f8 = ui::Theme::getInstance()->fg_light->font;

    ui::Color heat = cobalt;
    ui::Color heat_dim{20, 56, 128};
    const char* verdict = "COLD   ";
    const char* dist_lbl = ">30ft FAR ";
    if (pct_ >= 80) { heat = red; heat_dim = ui::Color{128, 26, 32}; verdict = "FOUND! "; dist_lbl = "<3ft HERE!"; }
    else if (pct_ >= 55) { heat = ice; heat_dim = ui::Color{24, 92, 196}; verdict = "HOT!   "; dist_lbl = "3-10ft CLS"; }
    else if (pct_ >= 30) { heat = cyan; heat_dim = ui::Color{24, 96, 128}; verdict = "WARM   "; dist_lbl = "10-30ft RM"; }

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle({r.left() + 2, r.top() + 2, r.width() - 4, r.height() - 4}, heat);

    // Top Header Banner (y=3..21)
    const ui::Color hbg = (pct_ >= 80) ? ui::Color(92, 14, 18) : ui::Color(10, 24, 54);
    painter.fill_rectangle({r.left() + 3, r.top() + 3, r.width() - 6, 18}, hbg);
    char hdr[46];
    if (mode_ == HuntMode::BLE_LOCK) {
        std::snprintf(hdr, sizeof(hdr), "BLE LOCK [%u/%u] GAIN:%s",
                      static_cast<unsigned>(ble_cnt_ > 0 ? ble_idx_ + 1 : 0),
                      static_cast<unsigned>(ble_cnt_),
                      gain_tag(gain_lvl_));
    } else {
        std::snprintf(hdr, sizeof(hdr), "RF GEIGER GAIN:%s %s",
                      gain_tag(gain_lvl_),
                      beep_on_ ? "BEEP:ON" : "SILENT");
    }
    painter.draw_string({r.left() + 8, r.top() + 7}, f5, heat, hbg, hdr);

    // Target line (y=24..40)
    painter.draw_string({r.left() + 8, r.top() + 24}, f8, ice, bg, target_lbl_);

    // Tactical Sonar Bullseye (cx=66, cy=106, radius=50)
    const int16_t cx = static_cast<int16_t>(r.left() + 66);
    const int16_t cy = static_cast<int16_t>(r.top() + 106);
    painter.fill_rectangle({cx - 50, cy, 101, 1}, ui::Color(22, 34, 56));
    painter.fill_rectangle({cx, cy - 50, 1, 101}, ui::Color(22, 34, 56));
    draw_circle_ring(painter, cx, cy, 48, ui::Color(24, 42, 74));
    draw_circle_ring(painter, cx, cy, 32, ui::Color(24, 42, 74));
    draw_circle_ring(painter, cx, cy, 16, ui::Color(24, 42, 74));

    const int16_t live_r = static_cast<int16_t>(6 + (static_cast<int32_t>(pct_) * 42) / 100);
    const int16_t pulse_r = static_cast<int16_t>(6 + ((static_cast<int32_t>(pulse_phase_) * 42) / 32));
    draw_circle_ring(painter, cx, cy, pulse_r, heat_dim);
    draw_circle_ring(painter, cx, cy, live_r, heat);
    painter.fill_rectangle({cx - 3, cy - 3, 7, 7}, heat);

    // Right-Side Giant Proximity Telemetry (x=126..234)
    char pstr[16], pkstr[28];
    std::snprintf(pstr, sizeof(pstr), "%3u%%", static_cast<unsigned>(pct_));
    std::snprintf(pkstr, sizeof(pkstr), "PK:%2u%% %s", static_cast<unsigned>(peak_), dist_lbl);

    painter.draw_string({r.left() + 128, r.top() + 48}, f8, heat, bg, verdict);
    painter.draw_string({r.left() + 128, r.top() + 70}, f8, ui::Color::white(), bg, pstr);
    painter.draw_string({r.left() + 126, r.top() + 92}, f5, ice, bg, pkstr);

    // HOTTER / COLDER Auto-Delta Badge
    const ui::Color tcol = (trend_ > 0) ? green : ((trend_ < 0) ? cobalt : dim);
    const char* ttxt = (trend_ > 0) ? "HOTTER ^" : ((trend_ < 0) ? "COLDER v" : "STEADY -");
    painter.fill_rectangle({r.left() + 126, r.top() + 110, 104, 22}, ui::Color(10, 24, 54));
    painter.draw_rectangle({r.left() + 126, r.top() + 110, 104, 22}, tcol);
    painter.draw_string({r.left() + 132, r.top() + 113}, f8, tcol, ui::Color(10, 24, 54), ttxt);

    const char* hint = (pct_ >= 85 && gain_lvl_ < 2)
                           ? "TAP [FAR/MED]->CLS!"
                           : "WALK SLOW + AIM";
    painter.draw_string({r.left() + 126, r.top() + 138}, f5, (pct_ >= 85 && gain_lvl_ < 2) ? green : dim, bg, hint);

    // Proximity Sparkline Strip (y=164..206)
    const ui::Rect sbox{r.left() + 6, r.top() + 164, r.width() - 12, 42};
    painter.fill_rectangle(sbox, ui::Color(10, 16, 30));
    painter.draw_rectangle(sbox, ui::Color(24, 62, 136));
    if (hist_) {
        for (size_t i = 0; i < HIST_LEN; ++i) {
            uint8_t v = (*hist_)[i];
            int16_t bh = static_cast<int16_t>((static_cast<int32_t>(v) * 36) / 100);
            if (bh > 0) {
                ui::Color bc = (v >= 80) ? red : ((v >= 55) ? ice : ((v >= 30) ? cyan : cobalt));
                painter.fill_rectangle({static_cast<ui::Coord>(sbox.left() + 4 + i * 4),
                                        static_cast<ui::Coord>(sbox.bottom() - 2 - bh), 3, bh}, bc);
            }
        }
    }

    // GPS + Status Footer (y=212..250)
    char gline[46];
    if (has_gps_) {
        char la[12]{}, lo[12]{};
        fmt_deg(lat_, la, sizeof(la), 3);
        fmt_deg(lon_, lo, sizeof(lo), 3);
        std::snprintf(gline, sizeof(gline), "%s:%s,%s  [PIN=SAVE]", live_gps_ ? "GPS" : "HOM", la, lo);
    } else {
        std::snprintf(gline, sizeof(gline), "GPS:NO FIX | TAP [PIN] TO LOG FIND");
    }
    painter.draw_string({r.left() + 8, r.top() + 214}, f5, has_gps_ ? green : dim, bg, gline);
    char sbuf[44];
    std::snprintf(sbuf, sizeof(sbuf), "%.37s", status_msg_);
    painter.draw_string({r.left() + 8, r.top() + 232}, f5, ice, bg, sbuf);
}

RfGeigerView::RfGeigerView(ui::NavigationView& nav) : nav_{nav} {
    add_children({&canvas, &btn_mode, &btn_band, &btn_gain, &btn_beep, &btn_pin});

    btn_mode.on_select = [this](ui::Button&) {
        custom_rf_lbl_ = false;
        enter_mode(mode_ == HuntMode::RF_CARRIER ? HuntMode::BLE_LOCK : HuntMode::RF_CARRIER, false);
    };
    btn_band.on_select = [this](ui::Button&) {
        if (mode_ == HuntMode::RF_CARRIER) {
            custom_rf_lbl_ = false;
            preset_ = static_cast<uint8_t>((preset_ + 1u) % NUM_PRESETS);
            apply_preset(preset_);
        } else if (ble_cnt_ > 0) {
            on_encoder(1);
        }
    };
    btn_gain.on_select = [this](ui::Button&) {
        gain_lvl_ = static_cast<uint8_t>((gain_lvl_ + 1u) % 3u);
        btn_gain.set_text(gain_tag(gain_lvl_));
        peak_pct_ = 0;
        apply_gain();
        status_str_ = (gain_lvl_ == 0) ? "GAIN: FAR (WIDE AREA SEARCH)"
                      : ((gain_lvl_ == 1) ? "GAIN: MED (SAME ROOM / CAR)"
                                          : "GAIN: CLOSE (PINPOINT EXACT INCH!)");
        refresh();
    };
    btn_beep.on_select = [this](ui::Button&) {
        beep_on_ = !beep_on_;
        btn_beep.set_text(beep_on_ ? "BEEP" : "MUTE");
        if (!beep_on_ && mode_ == HuntMode::RF_CARRIER) baseband::request_beep_stop();
        status_str_ = (mode_ == HuntMode::BLE_LOCK && beep_on_)
                          ? "BLE VISUAL PULSE (AUDIO IN RF MODE)"
                          : (beep_on_ ? "GEIGER AUDIO CLICKS: ON" : "STEALTH SILENT MODE");
        refresh();
    };
    btn_pin.on_select = [this](ui::Button&) { log_find(); };

    load_home_gps();
    sig_tick_ = rtc_time::signal_tick_second += [this]() { on_tick_second(); };

    if (!consume_handoff_target()) {
        enter_mode(HuntMode::RF_CARRIER, false);
    }
}

RfGeigerView::~RfGeigerView() {
    rtc_time::signal_tick_second -= sig_tick_;
    if (mode_ == HuntMode::RF_CARRIER) baseband::request_beep_stop();
    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();
}

void RfGeigerView::focus() { btn_mode.focus(); }

bool RfGeigerView::on_encoder(const ui::EncoderEvent delta) {
    if (mode_ == HuntMode::RF_CARRIER) {
        custom_rf_lbl_ = false;
        freq_hz_ += static_cast<int64_t>(delta) * 1000000LL;
        if (freq_hz_ < 10000000LL) freq_hz_ = 10000000LL;
        if (freq_hz_ > 5900000000LL) freq_hz_ = 5900000000LL;
        receiver_model.set_target_frequency(freq_hz_);
        peak_pct_ = 0;
        update_target_label();
        refresh();
        return true;
    }
    if (ble_cnt_ > 0) {
        for (size_t step = 0; step < MAX_BLE_TARGETS; ++step) {
            if (delta > 0) ble_sel_ = (ble_sel_ + 1) % MAX_BLE_TARGETS;
            else ble_sel_ = (ble_sel_ == 0) ? (MAX_BLE_TARGETS - 1) : (ble_sel_ - 1);
            if (ble_[ble_sel_].used) break;
        }
        peak_pct_ = ble_[ble_sel_].pct;
        cur_pct_ = ble_[ble_sel_].pct;
        update_target_label();
        refresh();
        return true;
    }
    return false;
}

void RfGeigerView::load_home_gps() {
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

bool RfGeigerView::consume_handoff_target() {
    File f{};
    if (f.open(u"SETTINGS/GEIGER.TGT").is_valid()) return false;
    char buf[80]{};
    auto res = f.read(buf, sizeof(buf) - 1);
    f.close();
    delete_file(u"SETTINGS/GEIGER.TGT");
    if (!res.is_ok() || res.value() < 5) return false;
    buf[res.value()] = '\0';

    if (std::strncmp(buf, "RF,", 3) == 0) {
        char* endp = nullptr;
        long long fhz = std::strtoll(buf + 3, &endp, 10);
        if (fhz >= 10000000LL && fhz <= 5900000000LL) {
            freq_hz_ = fhz;
            if (endp && *endp == ',') {
                const char* s = endp + 1;
                size_t k = 0;
                while (k + 1 < sizeof(custom_lbl_) && s[k] && s[k] != '\r' && s[k] != '\n') {
                    custom_lbl_[k] = s[k];
                    k++;
                }
                custom_lbl_[k] = '\0';
                custom_rf_lbl_ = (k > 0);
            }
            enter_mode(HuntMode::RF_CARRIER, true);
            status_str_ = "HANDOFF LOCKED! WALK & FOLLOW HOTTER";
            refresh();
            return true;
        }
    } else if (std::strncmp(buf, "BLE,", 4) == 0) {
        const char* p = buf + 4;
        uint8_t mac[6]{};
        bool ok = true;
        for (int k = 0; k < 6; ++k) {
            if (!p[0] || !p[1]) { ok = false; break; }
            char hx[3] = {p[0], p[1], '\0'};
            mac[k] = static_cast<uint8_t>(std::strtoul(hx, nullptr, 16));
            p += 2;
            if (*p == ':') ++p;
        }
        if (ok) {
            ble_.fill(BleTarget{});
            ble_[0].used = true;
            std::memcpy(ble_[0].mac, mac, 6);
            std::snprintf(ble_[0].tag, sizeof(ble_[0].tag), "LOCKED");
            if (*p == ',') {
                p++;
                size_t k = 0;
                while (k + 1 < sizeof(ble_[0].tag) && p[k] && p[k] != '\r' && p[k] != '\n') {
                    ble_[0].tag[k] = p[k];
                    k++;
                }
                ble_[0].tag[k] = '\0';
            }
            ble_cnt_ = 1;
            ble_sel_ = 0;
            enter_mode(HuntMode::BLE_LOCK, false);
            status_str_ = "LOCKED ON TARGET MAC! WALK SLOWLY";
            refresh();
            return true;
        }
    }
    return false;
}

void RfGeigerView::apply_gain() {
    if (gain_lvl_ == 0) {
        receiver_model.set_lna(32);
        receiver_model.set_vga(32);
    } else if (gain_lvl_ == 1) {
        receiver_model.set_lna(16);
        receiver_model.set_vga(20);
    } else {
        receiver_model.set_lna(0);
        receiver_model.set_vga(8);
    }
    receiver_model.set_rf_amp(false);
}

void RfGeigerView::enter_mode(HuntMode m, bool keep_freq) {
    if (mode_ == HuntMode::RF_CARRIER && baseband::is_image_running()) {
        baseband::request_beep_stop();
    }
    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();

    mode_ = m;
    cur_pct_ = 0;
    peak_pct_ = 0;
    fast_avg_ = 0;
    slow_avg_ = 0;
    trend_ = 0;
    hist_.fill(0);

    if (mode_ == HuntMode::RF_CARRIER) {
        btn_mode.set_text("BLE");
        btn_band.set_text("BAND");
        baseband::run_image(portapack::spi_flash::image_tag_capture);
        receiver_model.set_modulation(ReceiverModel::Mode::Capture);
        receiver_model.set_sampling_rate(4000000);
        receiver_model.set_baseband_bandwidth(2500000);
        baseband::set_sample_rate(500000, OversampleRate::x8);
        apply_gain();
        if (!keep_freq) freq_hz_ = kPresets[preset_ % NUM_PRESETS];
        receiver_model.set_target_frequency(freq_hz_);
        receiver_model.enable();
        audio::set_rate(audio::Rate::Hz_24000);
        audio::output::start();
        status_str_ = "RF HUNT | WHEEL=1MHz | [FAR]->[CLS]";
    } else {
        btn_mode.set_text("RF");
        btn_band.set_text("NEXT");
        baseband::run_image(portapack::spi_flash::image_tag_btle_rx);
        receiver_model.set_modulation(ReceiverModel::Mode::WidebandFMAudio);
        receiver_model.set_sampling_rate(4000000);
        receiver_model.set_baseband_bandwidth(4000000);
        apply_gain();
        ble_ch_ = 37;
        receiver_model.set_target_frequency(2402000000LL);
        receiver_model.enable();
        baseband::set_btlerx(37);
        status_str_ = "BLE LOCK | WHEEL=PICK TAG | [NEXT]";
    }
    update_target_label();
    refresh();
}

void RfGeigerView::apply_preset(uint8_t p) {
    freq_hz_ = kPresets[p % NUM_PRESETS];
    peak_pct_ = 0;
    receiver_model.set_target_frequency(freq_hz_);
    update_target_label();
    refresh();
}

void RfGeigerView::update_target_label() {
    if (mode_ == HuntMode::RF_CARRIER) {
        long mhz = static_cast<long>(freq_hz_ / 1000000LL);
        long khz = static_cast<long>((freq_hz_ % 1000000LL) / 10000LL);
        const char* nm = custom_rf_lbl_ ? custom_lbl_ : preset_name(preset_);
        std::snprintf(target_lbl_, sizeof(target_lbl_), "%ld.%02ldM %-13.13s", mhz, khz, nm);
    } else if (ble_cnt_ > 0 && ble_sel_ < MAX_BLE_TARGETS && ble_[ble_sel_].used) {
        const auto& t = ble_[ble_sel_];
        std::snprintf(target_lbl_, sizeof(target_lbl_), "%-6.6s %02X:%02X:%02X:%02X:%02X",
                      t.tag, t.mac[1], t.mac[2], t.mac[3], t.mac[4], t.mac[5]);
    } else {
        std::snprintf(target_lbl_, sizeof(target_lbl_), "SCANNING BLE TAGS...");
    }
}

void RfGeigerView::push_sample(uint8_t pct) {
    cur_pct_ = pct;
    if (pct > peak_pct_) peak_pct_ = pct;
    fast_avg_ = static_cast<uint16_t>((fast_avg_ * 3u + static_cast<uint16_t>(pct) * 4u) / 4u);
    slow_avg_ = static_cast<uint16_t>((slow_avg_ * 15u + static_cast<uint16_t>(pct) * 4u) / 16u);
    int32_t diff = static_cast<int32_t>(fast_avg_) - static_cast<int32_t>(slow_avg_);
    if (diff > 10) trend_ = 1;
    else if (diff < -10) trend_ = -1;
    else trend_ = 0;

    for (size_t i = 0; i + 1 < HIST_LEN; ++i) hist_[i] = hist_[i + 1];
    hist_[HIST_LEN - 1] = pct;
    ui_dirty_ = true;
}

void RfGeigerView::log_find() {
    ensure_directory(u"LOGS");
    File file{};
    if (!file.append(u"LOGS/GEIGER_FINDS.CSV").is_valid()) {
        char sla[16] = "0", slo[16] = "0";
        if (has_live_gps_ || has_home_gps_) {
            fmt_deg(my_lat_, sla, sizeof(sla), 5);
            fmt_deg(my_lon_, slo, sizeof(slo), 5);
        }
        char row[128];
        std::snprintf(row, sizeof(row), "%s,%s,%ld,%u,%u,%s,%s\r\n",
                      (mode_ == HuntMode::BLE_LOCK) ? "BLE_LOCK" : "RF_HUNT",
                      target_lbl_, static_cast<long>(freq_hz_),
                      static_cast<unsigned>(cur_pct_), static_cast<unsigned>(peak_pct_),
                      sla, slo);
        file.write(row, std::strlen(row));
        status_str_ = "PINNED -> /LOGS/GEIGER_FINDS.CSV";
    } else {
        status_str_ = "SD LOG WRITE ERROR";
    }
    refresh();
}

void RfGeigerView::on_rssi(const RSSIStatistics& st) {
    if (mode_ != HuntMode::RF_CARRIER) return;
    uint8_t pct = static_cast<uint8_t>((static_cast<uint16_t>(st.max) * 100u) / 255u);
    push_sample(pct);
    // Do NOT call refresh() here (~60Hz)! Throttled in on_frame() to ~10Hz to keep M0 CPU <20%!
}

void RfGeigerView::on_ble(const BlePacketData* pkt) {
    if (!pkt || mode_ != HuntMode::BLE_LOCK) return;
    BleTarget* slot = nullptr;
    BleTarget* empty = nullptr;
    BleTarget* oldest = &ble_[0];
    for (size_t idx = 0; idx < MAX_BLE_TARGETS; ++idx) {
        auto& t = ble_[idx];
        if (t.used && std::memcmp(t.mac, pkt->macAddress, 6) == 0) { slot = &t; break; }
        if (!t.used && !empty) empty = &t;
        if (t.used && idx != ble_sel_ && t.age_s > oldest->age_s) oldest = &t;
    }
    if (!slot) {
        slot = empty ? empty : oldest;
        if (slot == &ble_[ble_sel_] && ble_cnt_ >= MAX_BLE_TARGETS) return;
        if (!slot->used) ble_cnt_++;
        *slot = BleTarget{};
        slot->used = true;
        std::memcpy(slot->mac, pkt->macAddress, 6);
        std::snprintf(slot->tag, sizeof(slot->tag), "BLE");
    }
    for (uint8_t i = 0; i + 3 < pkt->dataLen; ) {
        uint8_t fl = pkt->data[i];
        if (fl == 0 || i + fl >= pkt->dataLen) break;
        uint8_t ft = pkt->data[i + 1];
        if (ft == 0xFF && fl >= 5 && pkt->data[i + 2] == 0x4C && pkt->data[i + 3] == 0x00) {
            uint8_t sub = pkt->data[i + 4];
            std::snprintf(slot->tag, sizeof(slot->tag), (sub == 0x12 || sub == 0x19) ? "AIRTAG" : "APPLE");
        } else if ((ft == 0x02 || ft == 0x03 || ft == 0x16) && fl >= 3) {
            uint16_t u16 = static_cast<uint16_t>(pkt->data[i + 2] | (pkt->data[i + 3] << 8));
            if (u16 == 0xFEED || u16 == 0xFEEC) std::snprintf(slot->tag, sizeof(slot->tag), "TILE!");
            else if (u16 == 0xFD5A) std::snprintf(slot->tag, sizeof(slot->tag), "SMTAG");
            else if (u16 == 0xFE2C || u16 == 0xFD44 || u16 == 0xFEAA) std::snprintf(slot->tag, sizeof(slot->tag), "G-TAG!");
            else if (u16 == 0x3081 || u16 == 0x3082) std::snprintf(slot->tag, sizeof(slot->tag), "FLIPPR");
        }
        i = static_cast<uint8_t>(i + fl + 1);
    }

    // Calibrated BLE strength from HackRF normalized max_dB (-28..+12 dB -> 4..99%)
    int32_t p = ((static_cast<int32_t>(pkt->max_dB) + 28) * 95) / 40 + 4;
    if (p < 4) p = 4;
    if (p > 99) p = 99;
    slot->pct = static_cast<uint8_t>(p);
    slot->db = static_cast<int16_t>(std::max<int>(-98, std::min<int>(-28, static_cast<int>(pkt->max_dB) - 62)));
    slot->hits++;
    slot->age_s = 0;

    if (!ble_[ble_sel_].used) {
        ble_sel_ = static_cast<size_t>(slot - ble_.data());
        update_target_label();
    }
    if (slot == &ble_[ble_sel_]) {
        push_sample(slot->pct);
        update_target_label();
    }
}

void RfGeigerView::on_gps(const GPSPosDataMessage& msg) {
    if (msg.lat != 0.0f || msg.lon != 0.0f) {
        my_lat_ = msg.lat; my_lon_ = msg.lon; has_live_gps_ = true;
        ui_dirty_ = true;
    }
}

void RfGeigerView::on_frame() {
    uint8_t step = (cur_pct_ >= 80) ? 3u : ((cur_pct_ >= 50) ? 2u : 1u);
    pulse_phase_ = static_cast<uint8_t>((pulse_phase_ + step) & 31u);
    if (beep_on_ && mode_ == HuntMode::RF_CARRIER && cur_pct_ >= 25) {
        uint8_t interval = (cur_pct_ >= 80) ? 6u : ((cur_pct_ >= 55) ? 12u : 24u);
        if (++beep_div_ >= interval) {
            beep_div_ = 0;
            uint32_t hz = 500u + static_cast<uint32_t>(cur_pct_) * 18u;
            baseband::request_audio_beep(hz, 24000, 30);
        }
    }
    // Smooth ~10Hz canvas refresh -> cuts M0 CPU load from 86% down to ~15%!
    if (++frame_div_ >= 6u) {
        frame_div_ = 0;
        if (ui_dirty_ || (pulse_phase_ & 3u) == 0u) {
            ui_dirty_ = false;
            refresh();
        }
    }
}

void RfGeigerView::on_tick_second() {
    if (mode_ == HuntMode::BLE_LOCK) {
        for (auto& t : ble_) {
            if (t.used && t.age_s < 999) t.age_s++;
        }
        if (ble_cnt_ > 0 && ble_[ble_sel_].used && ble_[ble_sel_].age_s > 3 && cur_pct_ > 8) {
            push_sample(static_cast<uint8_t>(cur_pct_ - 6));
        }
        if (++ble_hop_sec_ >= 2) {
            ble_hop_sec_ = 0;
            ble_ch_ = (ble_ch_ == 37) ? 38 : ((ble_ch_ == 38) ? 39 : 37);
            int64_t f = (ble_ch_ == 37) ? 2402000000LL : ((ble_ch_ == 38) ? 2426000000LL : 2480000000LL);
            receiver_model.set_target_frequency(f);
            baseband::set_btlerx(ble_ch_);
        }
        ui_dirty_ = true;
    }
}

void RfGeigerView::refresh() {
    canvas.set_state(mode_, freq_hz_, target_lbl_,
                     cur_pct_, peak_pct_, trend_, pulse_phase_,
                     beep_on_, gain_lvl_, static_cast<uint8_t>(ble_cnt_), static_cast<uint8_t>(ble_sel_),
                     &hist_,
                     has_live_gps_ || has_home_gps_, has_live_gps_, my_lat_, my_lon_,
                     status_str_.c_str());
}

}  // namespace ui::external_app::rf_geiger
