/*
 * M1DKN1GHT SubGHz RTX - Live Sub-GHz Sniff + GPS Tag + Clone / Fuzz Lab Transceiver
 */
#include "ui_subghz_rtx.hpp"

#include "baseband_api.hpp"
#include "file.hpp"
#include "portapack.hpp"
#include "radio.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace portapack;

namespace ui::external_app::subghz_rtx {

static constexpr int64_t kBandFreqs[6] = {
    315000000LL, 390000000LL, 418000000LL,
    433920000LL, 868350000LL, 915000000LL
};

static const char* band_lbl(size_t i) {
    if (i == 0) return "315M";
    if (i == 1) return "390M";
    if (i == 2) return "418M";
    if (i == 3) return "433M";
    if (i == 4) return "868M";
    return "915M";
}

static const char* proto_short(uint8_t t) {
    if (t == 1) return "PRINCETN";
    if (t == 3) return "CAME";
    if (t == 7) return "CHAMB";
    if (t == 12) return "GATETX";
    if (t == 13 || t == 14) return "HOLTEK";
    if (t == 20) return "KEELOQ";
    if (t == 22) return "LINEAR";
    if (t == 28) return "NICEFLO";
    if (t == 29) return "NICEFLR";
    if (t == 34) return "SECPLUS";
    if (t == 35) return "SECPL2";
    if (t == 38) return "STARLN";
    if (t == 0xFE) return "LAB-SYN";
    return "SUBGHZ";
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

void SubGhzRtxCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{10, 10, 14};
    const ui::Color hdr{24, 18, 12};
    const ui::Color card{18, 18, 24};
    const ui::Color gold{92, 212, 255};
    const ui::Color amber{232, 128, 0};
    const ui::Color red{255, 68, 52};
    const ui::Color grn{0, 224, 128};
    const ui::Color cyan{80, 224, 255};
    const ui::Color dim{120, 120, 134};

    painter.fill_rectangle(r, bg);

    // Header (y=0..22)
    const ui::Color hbg = tx_live_ ? ui::Color{92, 16, 16} : hdr;
    painter.fill_rectangle({r.left(), r.top(), r.width(), 22}, hbg);
    painter.draw_hline({r.left(), r.top() + 22}, r.width(), tx_live_ ? red : amber);

    char top[36];
    const int32_t mhz = static_cast<int32_t>(freq_hz_ / 1000000LL);
    const int32_t khz = static_cast<int32_t>((freq_hz_ % 1000000LL) / 1000LL);
    std::snprintf(top, sizeof(top), "%s %ld.%03ldM %s",
                  tx_live_ ? "TX!" : "RX ",
                  static_cast<long>(mhz), static_cast<long>(khz),
                  fm_mod_ ? "FM" : "AM");
    painter.draw_string({r.left() + 6, r.top() + 7}, ui::font::fixed_5x8,
                        tx_live_ ? red : gold, hbg, top);
    painter.draw_string({r.left() + 186, r.top() + 7}, ui::font::fixed_5x8,
                        armed_ ? red : grn, hbg, armed_ ? "[ARMED]" : "[SAFE]");

    // Stats strip (y=24..36)
    char st[44];
    std::snprintf(st, sizeof(st), "CAP:%u  RX:%lu  TX:%lu",
                  static_cast<unsigned>(cnt_),
                  static_cast<unsigned long>(rx_cnt_),
                  static_cast<unsigned long>(tx_cnt_));
    painter.draw_string({r.left() + 6, r.top() + 26}, ui::font::fixed_5x8, cyan, bg, st);

    // Captured keys table (7 visible rows, y=40..159)
    constexpr size_t kVis = 7;
    size_t start = (sel_ >= kVis) ? (sel_ - (kVis - 1)) : 0;
    for (size_t row = 0; row < kVis; ++row) {
        const size_t idx = start + row;
        if (!caps_ || idx >= cnt_) break;
        const auto& c = (*caps_)[idx];
        const int16_t ry = static_cast<int16_t>(r.top() + 40 + row * 17);
        const bool is_sel = (idx == sel_);
        const ui::Color rbg = is_sel ? ui::Color{16, 40, 90} : bg;
        painter.fill_rectangle({r.left() + 4, ry, 232, 16}, rbg);
        if (is_sel) painter.draw_rectangle({r.left() + 4, ry, 232, 16}, gold);

        char ln[46];
        const uint32_t lo = static_cast<uint32_t>(c.data & 0xFFFFFFFFULL);
        std::snprintf(ln, sizeof(ln), "%-8s %2ub %08lX x%u%c",
                      proto_short(c.proto), static_cast<unsigned>(c.bits),
                      static_cast<unsigned long>(lo),
                      static_cast<unsigned>(c.hits),
                      c.has_gps ? 'G' : ' ');
        painter.draw_string({r.left() + 8, static_cast<ui::Coord>(ry + 4)}, ui::font::fixed_5x8,
                            is_sel ? gold : ui::Color::white(), rbg, ln);
    }

    // Selected Remote Card (y=164..238)
    painter.fill_rectangle({r.left() + 4, r.top() + 164, 232, 72}, card);
    painter.draw_rectangle({r.left() + 4, r.top() + 164, 232, 72}, amber);
    if (caps_ && cnt_ > 0 && sel_ < cnt_) {
        const auto& c = (*caps_)[sel_];
        char l1[44], l2[44], l3[44];
        const int32_t cm = static_cast<int32_t>(c.freq_hz / 1000000LL);
        const int32_t ck = static_cast<int32_t>((c.freq_hz % 1000000LL) / 1000LL);
        std::snprintf(l1, sizeof(l1), "SEL: %s (%ub @ %ld.%03ldM)",
                      proto_short(c.proto), static_cast<unsigned>(c.bits),
                      static_cast<long>(cm), static_cast<long>(ck));
        const uint32_t hi = static_cast<uint32_t>((c.data >> 32) & 0xFFFFFFFFULL);
        const uint32_t lo = static_cast<uint32_t>(c.data & 0xFFFFFFFFULL);
        std::snprintf(l2, sizeof(l2), "KEY: %08lX%08lX",
                      static_cast<unsigned long>(hi), static_cast<unsigned long>(lo));
        if (c.has_gps) {
            char sla[14]{}, slo[14]{};
            fmt_deg(c.lat, sla, sizeof(sla), 3);
            fmt_deg(c.lon, slo, sizeof(slo), 3);
            std::snprintf(l3, sizeof(l3), "GPS: %s,%s (CSV)", sla, slo);
        } else {
            std::snprintf(l3, sizeof(l3), "GPS: NONE (SET /GPS/HOME.TXT)");
        }
        painter.draw_string({r.left() + 10, r.top() + 170}, ui::font::fixed_5x8, gold, card, l1);
        painter.draw_string({r.left() + 10, r.top() + 185}, ui::font::fixed_5x8, cyan, card, l2);
        painter.draw_string({r.left() + 10, r.top() + 200}, ui::font::fixed_5x8, c.has_gps ? grn : dim, card, l3);
        painter.draw_string({r.left() + 10, r.top() + 218}, ui::font::fixed_5x8, amber, card,
                            "CLONE=TX EXACT | FUZ+1=INC & TX");
    }

    // Status bar (y=240..258)
    const ui::Color sbg = err_ ? ui::Color{68, 16, 16} : ui::Color{18, 22, 26};
    painter.fill_rectangle({r.left() + 4, r.top() + 240, 232, 18}, sbg);
    painter.draw_string({r.left() + 8, r.top() + 245}, ui::font::fixed_5x8,
                        err_ ? red : (tx_live_ ? gold : cyan), sbg, msg_);
}

SubGhzRtxView::SubGhzRtxView(ui::NavigationView& nav) : nav_{nav} {
    add_children({&canvas, &btn_band, &btn_mod, &btn_clone, &btn_fuzz, &btn_clr});

    btn_band.on_select = [this](ui::Button&) {
        preset_idx_ = (preset_idx_ + 1u) % 6u;
        freq_hz_ = kBandFreqs[preset_idx_];
        btn_band.set_text(band_lbl(preset_idx_));
        enter_rx();
    };
    btn_mod.on_select = [this](ui::Button&) {
        fm_mod_ = !fm_mod_;
        btn_mod.set_text(fm_mod_ ? "FM" : "AM");
        enter_rx();
    };
    btn_clone.on_select = [this](ui::Button&) { tx_selected(0); };
    btn_fuzz.on_select = [this](ui::Button&) { tx_selected(1); };
    btn_clr.on_select = [this](ui::Button&) {
        caps_.fill(SubCap{});
        cnt_ = 0;
        sel_ = 0;
        seed_lab_presets();
        err_ = false;
        msg_ = "LIST RESET TO LAB PRESETS";
        refresh();
    };

    load_home_gps();
    seed_lab_presets();
    enter_rx();
}

SubGhzRtxView::~SubGhzRtxView() {
    stop_radio();
}

void SubGhzRtxView::focus() { btn_clone.focus(); }

bool SubGhzRtxView::on_encoder(const ui::EncoderEvent delta) {
    if (cnt_ == 0) return false;
    if (delta > 0) sel_ = (sel_ + 1) % cnt_;
    else sel_ = (sel_ == 0) ? (cnt_ - 1) : (sel_ - 1);
    refresh();
    return true;
}

void SubGhzRtxView::seed_lab_presets() {
    caps_[0] = {true, 0xFE, 24, 0xA55A3CULL, 433920000LL, 0, my_lat_, my_lon_, has_home_gps_};
    caps_[1] = {true, 0xFE, 12, 0x000ABCULL, 315000000LL, 0, my_lat_, my_lon_, has_home_gps_};
    caps_[2] = {true, 0xFE, 24, 0x55AA01ULL, 915000000LL, 0, my_lat_, my_lon_, has_home_gps_};
    cnt_ = 3;
    sel_ = 0;
}

void SubGhzRtxView::load_home_gps() {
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

void SubGhzRtxView::stop_radio() {
    if (tx_live_) {
        baseband::kill_ook();
        stop_ook_file_tx();
        tx_live_ = false;
    }
    receiver_model.disable();
    transmitter_model.disable();
    baseband::shutdown();
}

void SubGhzRtxView::enter_rx() {
    stop_radio();
    baseband::run_image(portapack::spi_flash::image_tag_subghzd);
    receiver_model.set_modulation(ReceiverModel::Mode::AMAudio);
    receiver_model.set_sampling_rate(4000000);
    receiver_model.set_baseband_bandwidth(1750000);
    receiver_model.set_lna(32);
    receiver_model.set_vga(24);
    receiver_model.set_rf_amp(false);
    receiver_model.set_target_frequency(freq_hz_);
    baseband::set_subghzd_config(fm_mod_ ? 1 : 0, 4000000);
    receiver_model.enable();
    err_ = false;
    msg_ = "RX LIVE | WHEEL=SEL | CLONE=TX";
    refresh();
}

void SubGhzRtxView::tx_selected(uint64_t delta_add) {
    if (cnt_ == 0 || sel_ >= cnt_) return;
    if (tx_live_) {
        enter_rx();
        return;
    }
    auto& c = caps_[sel_];
    if (!radio::tx_armed()) {
        err_ = true;
        msg_ = "TX LOCKED [SAFE] - ARM IN HUB/BAR";
        refresh();
        return;
    }
    if (radio::tx_band_class(c.freq_hz) == radio::ghost::Band::Protected) {
        err_ = true;
        msg_ = "BLOCKED BY BANDGUARD (PROTECTED)";
        refresh();
        return;
    }

    if (delta_add != 0) c.data += delta_add;
    const uint16_t nbits = (c.bits >= 8 && c.bits <= 64) ? c.bits : 24;

    // Encode PWM OOK symbols: bit '1' -> "1110", bit '0' -> "1000" (Princeton/standard lab format)
    std::string sym;
    sym.reserve(static_cast<size_t>(nbits) * 4 + 4);
    for (int i = static_cast<int>(nbits) - 1; i >= 0; --i) {
        if ((c.data >> i) & 1ULL) sym += "1110";
        else sym += "1000";
    }
    sym += "1000";  // sync tail

    stop_radio();
    baseband::run_image(portapack::spi_flash::image_tag_ook);
    transmitter_model.set_target_frequency(c.freq_hz);
    transmitter_model.set_rf_amp(false);
    transmitter_model.set_tx_gain(20);

    ook_file_data ook{};
    ook.frequency = c.freq_hz;
    ook.sample_rate = 2280000;
    ook.symbol_rate = 2850;
    ook.repeat = 6;
    ook.pause_symbol_duration = 16;
    ook.payload = sym;
    start_ook_file_tx(ook);

    tx_live_ = true;
    tx_cnt_++;
    err_ = false;
    msg_ = (delta_add != 0) ? "TX FUZZ+1 BURST..." : "TX CLONE BURST...";
    refresh();
}

void SubGhzRtxView::on_tx_progress(bool done) {
    if (done && tx_live_) {
        enter_rx();
        msg_ = "TX COMPLETE -> RX MONITOR LIVE";
        refresh();
    }
}

void SubGhzRtxView::on_gps(const GPSPosDataMessage* msg) {
    if (msg->lat != 0.0f || msg->lon != 0.0f) {
        my_lat_ = msg->lat;
        my_lon_ = msg->lon;
        has_live_gps_ = true;
    }
}

void SubGhzRtxView::on_subghz(const SubGhzDDataMessage* msg) {
    rx_cnt_++;
    for (size_t i = 0; i < cnt_; ++i) {
        if (caps_[i].proto == msg->sensorType && caps_[i].data == msg->data) {
            caps_[i].hits++;
            if (has_live_gps_ || has_home_gps_) {
                caps_[i].lat = my_lat_;
                caps_[i].lon = my_lon_;
                caps_[i].has_gps = true;
            }
            sel_ = i;
            refresh();
            return;
        }
    }
    const size_t slot = (cnt_ < MAX_CAP) ? cnt_++ : (MAX_CAP - 1);
    caps_[slot] = {true, msg->sensorType, msg->bits, msg->data, freq_hz_, 1,
                   my_lat_, my_lon_, has_live_gps_ || has_home_gps_};
    sel_ = slot;
    log_cap_csv(caps_[slot]);
    err_ = false;
    msg_ = "CAPTURED SUB-GHZ KEY -> READY!";
    refresh();
}

void SubGhzRtxView::log_cap_csv(const SubCap& c) {
    ensure_directory(u"LOGS");
    File f{};
    if (!f.append(u"LOGS/SUBGHZ_RTX_GPS.CSV").is_valid()) {
        char sla[16] = "0", slo[16] = "0";
        if (c.has_gps) {
            fmt_deg(c.lat, sla, sizeof(sla), 5);
            fmt_deg(c.lon, slo, sizeof(slo), 5);
        }
        char row[96];
        const uint32_t hi = static_cast<uint32_t>((c.data >> 32) & 0xFFFFFFFFULL);
        const uint32_t lo = static_cast<uint32_t>(c.data & 0xFFFFFFFFULL);
        std::snprintf(row, sizeof(row), "%s,%u,%08lX%08lX,%ld,%s,%s\r\n",
                      proto_short(c.proto), static_cast<unsigned>(c.bits),
                      static_cast<unsigned long>(hi), static_cast<unsigned long>(lo),
                      static_cast<long>(c.freq_hz), sla, slo);
        f.write(row, std::strlen(row));
    }
}

void SubGhzRtxView::refresh() {
    canvas.set_state(&caps_, cnt_, sel_, freq_hz_, fm_mod_, tx_live_,
                     radio::tx_armed(), rx_cnt_, tx_cnt_, msg_, err_);
}

}  // namespace ui::external_app::subghz_rtx
