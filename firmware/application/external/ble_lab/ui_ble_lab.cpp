/*
 * M1DKN1GHT BLE Lab - Interactive BLE Advertising RX + Lab Beacon / Clone-Self TXRX
 * Compact external .ppma implementation (0 bytes main flash ROM leak).
 */
#include "ui_ble_lab.hpp"

#include "baseband_api.hpp"
#include "file.hpp"
#include "file_path.hpp"
#include "portapack.hpp"
#include "radio.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

using namespace portapack;

namespace ui::external_app::ble_lab {

void load_home_gps(float& lat_io, float& lon_io, bool& ok_io) {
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

void fmt_coord(float v, char* buf, size_t cap, int decimals) {
    int32_t mul = (decimals == 5) ? 100000 : 1000;
    int32_t sc = static_cast<int32_t>(v * static_cast<float>(mul));
    bool neg = sc < 0;
    if (neg) sc = -sc;
    if (decimals == 5) {
        std::snprintf(buf, cap, "%s%ld.%05ld", neg ? "-" : "",
                      static_cast<long>(sc / 100000), static_cast<long>(sc % 100000));
    } else {
        std::snprintf(buf, cap, "%s%ld.%03ld", neg ? "-" : "",
                      static_cast<long>(sc / 1000), static_cast<long>(sc % 1000));
    }
}

const char* prof_name(BeaconProfile p) {
    if (p == BeaconProfile::CLONE_SEL) return "CLONE SELECTED LAB DEV";
    if (p == BeaconProfile::IBEACON) return "iBEACON TEST (MAJ1:MIN1)";
    if (p == BeaconProfile::EDDYSTONE) return "EDDYSTONE m1dkn1.lab";
    if (p == BeaconProfile::TAG_TEST) return "SYNTH TRACKER DET TEST";
    return "M1DKN1GHT-01 BEACON";
}

const char* prof_btn(BeaconProfile p) {
    if (p == BeaconProfile::CLONE_SEL) return "P:CLNE";
    if (p == BeaconProfile::IBEACON) return "P:IBCN";
    if (p == BeaconProfile::EDDYSTONE) return "P:EDDY";
    if (p == BeaconProfile::TAG_TEST) return "P:TAGT";
    return "P:HRNT";
}

const char* tx_block_msg(radio::ghost::Block blk) {
    if (blk == radio::ghost::Block::ProtectedBand) return "BLOCKED: PROTECTED BAND";
    if (blk == radio::ghost::Block::DutyTimeout) return "BLOCKED: 60s DUTY LIMIT";
    return "LOCKED: [SAFE] ARM ON HOME";
}

void bytes_to_hex(const uint8_t* src, size_t len, char* dst, size_t dst_cap) {
    static constexpr char kH[] = "0123456789ABCDEF";
    size_t out = 0;
    for (size_t i = 0; i < len && (out + 2) < dst_cap; ++i) {
        dst[out++] = kH[(src[i] >> 4) & 0x0Fu];
        dst[out++] = kH[src[i] & 0x0Fu];
    }
    dst[out] = '\0';
}

void parse_ble_ad(const uint8_t* data, uint8_t len, char out_tag[9], char out_name[13]) {
    std::strcpy(out_tag, "BLE");
    out_name[0] = '\0';
    size_t i = 0;
    while (i + 1 < len && i < 31) {
        uint8_t flen = data[i];
        if (flen == 0 || i + 1 + flen > len) break;
        uint8_t ftype = data[i + 1];
        const uint8_t* fv = &data[i + 2];
        uint8_t vl = static_cast<uint8_t>(flen - 1);
        if ((ftype == 0x08 || ftype == 0x09) && vl > 0 && out_name[0] == '\0') {
            size_t cp = vl < 12 ? vl : 12;
            for (size_t k = 0; k < cp; ++k) {
                out_name[k] = (fv[k] >= 32 && fv[k] <= 126) ? static_cast<char>(fv[k]) : '.';
            }
            out_name[cp] = '\0';
        } else if (ftype == 0xFF && vl >= 2) {
            uint16_t cid = static_cast<uint16_t>(fv[0]) | (static_cast<uint16_t>(fv[1]) << 8);
            if (cid == 0x004C) std::strcpy(out_tag, (vl >= 3 && fv[2] == 0x12) ? "AIRTAG!" : "APPLE");
            else if (cid == 0x0075) std::strcpy(out_tag, "SAMSUNG");
            else if (cid == 0x00E0) std::strcpy(out_tag, "GOOGLE");
            else if (cid == 0x0006) std::strcpy(out_tag, "MSFT");
            else if (cid == 0x0059) std::strcpy(out_tag, "NORDIC");
            else if (cid == 0x02E5) std::strcpy(out_tag, "ESP32");
        } else if ((ftype == 0x02 || ftype == 0x03 || ftype == 0x16) && vl >= 2) {
            uint16_t u = static_cast<uint16_t>(fv[0]) | (static_cast<uint16_t>(fv[1]) << 8);
            if (u == 0xFEED || u == 0xFEEC) std::strcpy(out_tag, "TILE!");
            else if (u == 0xFEAA) std::strcpy(out_tag, "EDDYSTN");
            else if (u == 0xFD5A) std::strcpy(out_tag, "SMRTTAG");
        }
        i += 1 + flen;
    }
}

/* BleLabCanvas **********************************************************/

void BleLabCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{10, 10, 12};
    const ui::Color gold{92, 212, 255};
    const ui::Color amber{232, 128, 0};
    const ui::Color red{255, 64, 52};
    const ui::Color grn{0, 224, 128};
    const ui::Color cyan{80, 224, 255};
    const ui::Color dim{112, 148, 204};
    const ui::Color card{18, 18, 22};

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, tx_live_ ? red : amber);

    // Top Header Banner (y=1..21)
    const ui::Color hbg = tx_live_ ? ui::Color{92, 18, 14}
                                   : (armed_ ? ui::Color{48, 26, 12} : ui::Color{20, 32, 24});
    painter.fill_rectangle({r.left() + 1, r.top() + 1, r.width() - 2, 20}, hbg);
    painter.draw_hline({r.left() + 1, r.top() + 1}, r.width() - 2, tx_live_ ? red : gold);
    char hbuf[44];
    if (tx_live_) {
        std::snprintf(hbuf, sizeof(hbuf), "BLE LAB TX // CH%u PKT:%lu",
                      static_cast<unsigned>(cur_ch_), static_cast<unsigned long>(tx_pkts_));
    } else {
        std::snprintf(hbuf, sizeof(hbuf), "BLE LAB RX // CH%u DEV:%u RX:%lu",
                      static_cast<unsigned>(cur_ch_), static_cast<unsigned>(dev_cnt_),
                      static_cast<unsigned long>(rx_pkts_));
    }
    painter.draw_string({r.left() + 6, r.top() + 6}, ui::font::fixed_5x8,
                        tx_live_ ? red : (armed_ ? gold : grn), hbg, hbuf);

    // Profile Bar (y=24..40)
    painter.fill_rectangle({r.left() + 4, r.top() + 24, r.width() - 8, 16}, ui::Color{22, 20, 16});
    char pbuf[42];
    std::snprintf(pbuf, sizeof(pbuf), "TX PROF: %-28s", prof_name(prof_));
    painter.draw_string({r.left() + 8, r.top() + 28}, ui::font::fixed_5x8,
                        tx_live_ ? red : gold, ui::Color{22, 20, 16}, pbuf);

    // Captured BLE Device Table (6 visible rows, y=44..144)
    painter.fill_rectangle({r.left() + 4, r.top() + 44, r.width() - 8, 12}, ui::Color{24, 24, 30});
    painter.draw_string({r.left() + 7, r.top() + 46}, ui::font::fixed_5x8, dim, ui::Color{24, 24, 30},
                        "TAG     NAME/MAC       dB  HIT");

    if (!devs_ || dev_cnt_ == 0) {
        painter.draw_string({r.left() + 14, r.top() + 80}, ui::font::fixed_5x8, cyan, bg,
                            "LISTENING BLE ADV CH 37/38/39...");
        painter.draw_string({r.left() + 14, r.top() + 96}, ui::font::fixed_5x8, dim, bg,
                            "TAP [TX!] TO TRANSMIT LAB BEACON");
    } else {
        constexpr size_t kVis = 6;
        size_t start = (sel_ >= kVis) ? (sel_ - kVis + 1) : 0;
        for (size_t row = 0; row < kVis && (start + row) < dev_cnt_; ++row) {
            const size_t idx = start + row;
            const auto& d = (*devs_)[idx];
            const bool is_sel = (idx == sel_);
            const ui::Coord ry = static_cast<ui::Coord>(r.top() + 58 + row * 14);
            const ui::Color rbg = is_sel ? ui::Color{16, 42, 94} : bg;
            if (is_sel) painter.fill_rectangle({r.left() + 4, ry - 1, r.width() - 8, 13}, rbg);

            char label[15];
            if (d.name[0]) {
                std::snprintf(label, sizeof(label), "%-12.12s", d.name);
            } else {
                std::snprintf(label, sizeof(label), "%02X%02X%02X:%02X%02X%02X",
                              d.mac[0], d.mac[1], d.mac[2], d.mac[3], d.mac[4], d.mac[5]);
            }
            char line[44];
            std::snprintf(line, sizeof(line), "%-7.7s %-13.13s %3d %3u",
                          d.tag, label, static_cast<int>(d.rssi),
                          static_cast<unsigned>(d.hits > 999 ? 999 : d.hits));
            ui::Color fc = is_sel ? gold : ((d.tag[0] == 'A' && d.tag[1] == 'I') ? red : ui::Color::white());
            painter.draw_string({r.left() + 7, ry + 1}, ui::font::fixed_5x8, fc, rbg, line);
        }
    }

    // Selected Device / Active TX Raw Hex Inspector Card (y=146..226)
    painter.fill_rectangle({r.left() + 6, r.top() + 146, r.width() - 12, 78}, card);
    painter.draw_rectangle({r.left() + 6, r.top() + 146, r.width() - 12, 78}, tx_live_ ? red : cyan);

    if (tx_live_) {
        char mbuf[36];
        std::snprintf(mbuf, sizeof(mbuf), "TX MAC: %s  CH:%u", tx_mac_, static_cast<unsigned>(cur_ch_));
        painter.draw_string({r.left() + 10, r.top() + 151}, ui::font::fixed_5x8, red, card, mbuf);
        painter.draw_string({r.left() + 10, r.top() + 165}, ui::font::fixed_5x8, gold, card, "RAW ADV PAYLOAD (HEX):");
        char l1[36]{}, l2[36]{};
        std::strncpy(l1, tx_adv_, 34);
        if (std::strlen(tx_adv_) > 34) std::strncpy(l2, tx_adv_ + 34, 34);
        painter.draw_string({r.left() + 10, r.top() + 179}, ui::font::fixed_5x8, cyan, card, l1);
        painter.draw_string({r.left() + 10, r.top() + 193}, ui::font::fixed_5x8, cyan, card, l2);
        painter.draw_string({r.left() + 10, r.top() + 209}, ui::font::fixed_5x8, grn, card,
                            "SNIFF WITH CATSNIFFER / LILYGO");
    } else if (devs_ && sel_ < dev_cnt_ && (*devs_)[sel_].used) {
        const auto& d = (*devs_)[sel_];
        char mbuf[40];
        std::snprintf(mbuf, sizeof(mbuf), "SEL: %02X:%02X:%02X:%02X:%02X:%02X  %ddB",
                      d.mac[0], d.mac[1], d.mac[2], d.mac[3], d.mac[4], d.mac[5],
                      static_cast<int>(d.rssi));
        painter.draw_string({r.left() + 10, r.top() + 151}, ui::font::fixed_5x8, gold, card, mbuf);

        // 3D mini RSSI bar for selected device
        int32_t pct = (d.rssi + 100) * 100 / 70;
        if (pct < 4) pct = 4;
        if (pct > 100) pct = 100;
        const int16_t lit = static_cast<int16_t>((pct * 26 + 50) / 100);
        for (int16_t s = 0; s < 26; ++s) {
            const int16_t sx = static_cast<int16_t>(r.left() + 10 + s * 8);
            painter.fill_rectangle({sx, static_cast<ui::Coord>(r.top() + 163), 6, 8},
                                   (s < lit) ? ((s > 18) ? red : grn) : ui::Color{28, 28, 36});
        }

        char hex[64]{};
        bytes_to_hex(d.raw_ad, d.raw_len, hex, sizeof(hex));
        char h1[36]{}, h2[36]{};
        std::strncpy(h1, hex, 34);
        if (std::strlen(hex) > 34) std::strncpy(h2, hex + 34, 34);
        char albl[48];
        if (d.has_gps) {
            char sla[14]{}, slo[14]{};
            fmt_coord(d.best_lat, sla, sizeof(sla), 3);
            fmt_coord(d.best_lon, slo, sizeof(slo), 3);
            std::snprintf(albl, sizeof(albl), "GPS:%s,%s (%uB)", sla, slo, static_cast<unsigned>(d.raw_len));
        } else {
            std::snprintf(albl, sizeof(albl), "RAW AD (%uB) [CLONE READY]:", static_cast<unsigned>(d.raw_len));
        }
        painter.draw_string({r.left() + 10, r.top() + 176}, ui::font::fixed_5x8, d.has_gps ? grn : dim, card, albl);
        painter.draw_string({r.left() + 10, r.top() + 189}, ui::font::fixed_5x8, cyan, card, h1);
        painter.draw_string({r.left() + 10, r.top() + 202}, ui::font::fixed_5x8, cyan, card, h2);
        painter.draw_string({r.left() + 10, r.top() + 214}, ui::font::fixed_5x8, amber, card,
                            "P:CLNE + TX! = REPLAY OWN DEV");
    } else {
        painter.draw_string({r.left() + 10, r.top() + 162}, ui::font::fixed_5x8, gold, card,
                            "5 LAB PROFILES READY:");
        painter.draw_string({r.left() + 10, r.top() + 176}, ui::font::fixed_5x8, ui::Color::white(), card,
                            "CLONE / M1DK / iBEACON / EDDY / TAG");
        painter.draw_string({r.left() + 10, r.top() + 194}, ui::font::fixed_5x8, dim, card,
                            armed_ ? "[ARMED] LAB TX UNLOCKED" : "[SAFE] ARM ON HOME TO TX");
    }

    // Bottom Status Strip (y=230..250)
    const ui::Color sbg = status_err_ ? ui::Color{70, 16, 16} : ui::Color{20, 22, 28};
    painter.fill_rectangle({r.left() + 6, r.top() + 230, r.width() - 12, 20}, sbg);
    painter.draw_rectangle({r.left() + 6, r.top() + 230, r.width() - 12, 20}, status_err_ ? red : amber);
    painter.draw_string({r.left() + 10, r.top() + 236}, ui::font::fixed_5x8,
                        status_err_ ? red : (tx_live_ ? gold : grn), sbg, status_msg_);
}

/* BleLabView ************************************************************/

uint64_t BleLabView::ch_to_freq(uint8_t ch) {
    if (ch == 37) return 2402000000ULL;
    if (ch == 38) return 2426000000ULL;
    return 2480000000ULL;
}

BleLabView::BleLabView(ui::NavigationView& nav) : nav_{nav} {
    add_children({&hud, &btn_prof, &btn_tx, &btn_ch, &btn_next, &btn_clr});

    btn_prof.on_select = [this](ui::Button&) { cycle_profile(); };
    btn_tx.on_select = [this](ui::Button&) {
        if (tx_live_) {
            status_err_ = false;
            status_msg_ = "TX STOPPED -> RX SCAN LIVE";
            enter_rx_mode();
        } else {
            enter_tx_mode();
        }
    };
    btn_ch.on_select = [this](ui::Button&) { cycle_ch_mode(); };
    btn_next.on_select = [this](ui::Button&) {
        if (dev_cnt_ > 0) {
            sel_ = (sel_ + 1u) % dev_cnt_;
            if (tx_live_ && prof_ == BeaconProfile::CLONE_SEL) build_tx_payload();
            refresh_hud();
        }
    };
    btn_clr.on_select = [this](ui::Button&) {
        for (auto& d : devs_) d.used = false;
        dev_cnt_ = 0;
        sel_ = 0;
        rx_pkts_ = 0;
        status_err_ = false;
        status_msg_ = "DEVICE LIST CLEARED";
        refresh_hud();
    };

    load_home_gps(my_lat_, my_lon_, has_home_gps_);
    build_tx_payload();
    sig_tick_ = rtc_time::signal_tick_second += [this]() { on_tick_second(); };
    enter_rx_mode();
}

BleLabView::~BleLabView() {
    rtc_time::signal_tick_second -= sig_tick_;
    stop_all_radio();
}

void BleLabView::focus() { btn_tx.focus(); }

bool BleLabView::on_encoder(const ui::EncoderEvent delta) {
    if (dev_cnt_ == 0) return true;
    if (delta > 0) sel_ = (sel_ + 1u) % dev_cnt_;
    else sel_ = (sel_ == 0) ? (dev_cnt_ - 1u) : (sel_ - 1u);
    if (tx_live_ && prof_ == BeaconProfile::CLONE_SEL) build_tx_payload();
    refresh_hud();
    return true;
}

void BleLabView::stop_all_radio() {
    tx_live_ = false;
    receiver_model.disable();
    transmitter_model.disable();
    baseband::shutdown();
}

void BleLabView::enter_rx_mode() {
    stop_all_radio();
    btn_tx.set_text("TX!");
    baseband::run_image(portapack::spi_flash::image_tag_btle_rx);
    receiver_model.set_modulation(ReceiverModel::Mode::WidebandFMAudio);
    receiver_model.set_sampling_rate(4000000);
    receiver_model.set_baseband_bandwidth(4000000);
    receiver_model.set_lna(32);
    receiver_model.set_vga(32);
    receiver_model.set_rf_amp(false);
    receiver_model.set_target_frequency(ch_to_freq(cur_ch_));
    receiver_model.enable();
    baseband::set_btlerx(cur_ch_);
    refresh_hud();
}

void BleLabView::build_tx_payload() {
    uint8_t pkt[31]{};
    size_t len = 0;
    std::strcpy(tx_mac_, "DEADBEEF1337");

    if (prof_ == BeaconProfile::CLONE_SEL && sel_ < dev_cnt_ && devs_[sel_].used && devs_[sel_].raw_len > 0) {
        bytes_to_hex(devs_[sel_].mac, 6, tx_mac_, sizeof(tx_mac_));
        len = devs_[sel_].raw_len;
        if (len > 31) len = 31;
        std::memcpy(pkt, devs_[sel_].raw_ad, len);
    } else if (prof_ == BeaconProfile::IBEACON) {
        // Flags + Apple iBeacon (UUID 11223344-5566-7788-99AA-BBCCDDEEFF00, Maj 1, Min 1, Tx -59)
        static constexpr uint8_t kIBeacon[30] = {
            0x02, 0x01, 0x06,
            0x1A, 0xFF, 0x4C, 0x00, 0x02, 0x15,
            0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,
            0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x00,
            0x00, 0x01, 0x00, 0x01, 0xC5
        };
        std::strcpy(tx_mac_, "BAADF00D0001");
        std::memcpy(pkt, kIBeacon, sizeof(kIBeacon));
        len = sizeof(kIBeacon);
    } else if (prof_ == BeaconProfile::EDDYSTONE) {
        // Flags + Eddystone-URL "https://m1dkn1.lab"
        static constexpr uint8_t kEddy[25] = {
            0x02, 0x01, 0x06,
            0x03, 0x03, 0xAA, 0xFE,
            0x11, 0x16, 0xAA, 0xFE, 0x10, 0x00, 0x03,
            'm', '1', 'd', 'k', 'n', '1', '.', 'l', 'a', 'b', 0x00
        };
        std::strcpy(tx_mac_, "EDDD15700001");
        std::memcpy(pkt, kEddy, 24);
        len = 24;
    } else if (prof_ == BeaconProfile::TAG_TEST) {
        // Synthetic FindMy/tracker-pattern test frame (clearly lab MAC C0:FF:EE:12:34:56)
        static constexpr uint8_t kTagTest[23] = {
            0x02, 0x01, 0x06,
            0x13, 0xFF, 0x4C, 0x00, 0x12, 0x0F, 0x00,
            0x4D, 0x31, 0x44, 0x4B, 0x4E, 0x31, 0x47, 0x48, 0x54, 0x2D, 0x4C, 0x41, 0x42
        };
        std::strcpy(tx_mac_, "C0FFEE123456");
        std::memcpy(pkt, kTagTest, sizeof(kTagTest));
        len = sizeof(kTagTest);
    } else {
        // M1DKN1GHT-01 named beacon
        static constexpr const char kName[] = "M1DKN1GHT-01";
        constexpr size_t nlen = sizeof(kName) - 1;
        pkt[len++] = 0x02; pkt[len++] = 0x01; pkt[len++] = 0x06;
        pkt[len++] = static_cast<uint8_t>(nlen + 1); pkt[len++] = 0x09;
        std::memcpy(&pkt[len], kName, nlen); len += nlen;
        pkt[len++] = 0x02; pkt[len++] = 0x0A; pkt[len++] = 0x00;
    }
    bytes_to_hex(pkt, len, tx_adv_, sizeof(tx_adv_));
}

void BleLabView::enter_tx_mode() {
    if (prof_ == BeaconProfile::CLONE_SEL && (dev_cnt_ == 0 || devs_[sel_].raw_len == 0)) {
        status_err_ = true;
        status_msg_ = "NO CAPTURED DEV TO CLONE YET";
        refresh_hud();
        return;
    }
    const auto f = static_cast<int64_t>(ch_to_freq(cur_ch_));
    const auto blk = radio::tx_block_reason(f);
    if (blk != radio::ghost::Block::None) {
        status_err_ = true;
        status_msg_ = tx_block_msg(blk);
        refresh_hud();
        return;
    }

    build_tx_payload();
    stop_all_radio();
    baseband::run_image(portapack::spi_flash::image_tag_btle_tx);
    transmitter_model.set_sampling_rate(4000000);
    transmitter_model.set_baseband_bandwidth(4000000);
    transmitter_model.set_tx_gain(std::min<uint8_t>(16, radio::tx_gain_clamp_db()));
    transmitter_model.set_rf_amp(false);
    transmitter_model.set_target_frequency(ch_to_freq(cur_ch_));
    transmitter_model.enable();

    if (!radio::tx_active()) {
        const auto post = radio::tx_block_reason(f);
        status_err_ = true;
        status_msg_ = (post != radio::ghost::Block::None) ? tx_block_msg(post) : "LOCKED: [SAFE]";
        enter_rx_mode();
        return;
    }

    tx_live_ = true;
    tx_pkts_ = 0;
    btn_tx.set_text("STOP");
    status_err_ = false;
    status_msg_ = "TX BLE LAB BEACON ACTIVE!";
    send_next_tx_pkt();
    refresh_hud();
}

void BleLabView::send_next_tx_pkt() {
    if (!tx_live_) return;
    if (ch_mode_ == 0) {
        static constexpr uint8_t kChs[3] = {37, 38, 39};
        cur_ch_ = kChs[tx_pkts_ % 3u];
    }
    const auto f = static_cast<int64_t>(ch_to_freq(cur_ch_));
    const auto blk = radio::tx_block_reason(f);
    if (!radio::tx_active() || blk != radio::ghost::Block::None) {
        status_err_ = true;
        status_msg_ = (blk != radio::ghost::Block::None) ? tx_block_msg(blk) : "TX STOPPED BY INTERLOCK";
        enter_rx_mode();
        return;
    }
    transmitter_model.set_target_frequency(ch_to_freq(cur_ch_));
    baseband::set_btletx(cur_ch_, tx_mac_, tx_adv_, 0);
    tx_pkts_++;
}

void BleLabView::on_ble_packet(const BlePacketData* pkt) {
    if (tx_live_ || !pkt) return;
    rx_pkts_++;
    const bool have_gps = has_live_gps_ || has_home_gps_;
    const int16_t cal_db = static_cast<int16_t>(
        std::max<int>(-98, std::min<int>(-28, static_cast<int>(pkt->max_dB) - 62)));

    for (size_t i = 0; i < dev_cnt_; ++i) {
        if (std::memcmp(devs_[i].mac, pkt->macAddress, 6) == 0) {
            devs_[i].rssi = static_cast<int16_t>((devs_[i].rssi * 3 + cal_db) / 4);
            if (devs_[i].hits < 9999) devs_[i].hits++;
            devs_[i].ch = cur_ch_;
            if (cal_db >= devs_[i].best_rssi) {
                bool big_gain = (cal_db >= devs_[i].best_rssi + 6);
                devs_[i].best_rssi = cal_db;
                if (have_gps) {
                    devs_[i].best_lat = my_lat_;
                    devs_[i].best_lon = my_lon_;
                    devs_[i].has_gps = true;
                    if (big_gain) log_mac_gps(devs_[i]);
                }
            } else if (!devs_[i].has_gps && have_gps) {
                devs_[i].best_lat = my_lat_;
                devs_[i].best_lon = my_lon_;
                devs_[i].has_gps = true;
                log_mac_gps(devs_[i]);
            }
            if (pkt->dataLen > 0) {
                uint8_t n = pkt->dataLen > 31 ? 31 : pkt->dataLen;
                devs_[i].raw_len = n;
                std::memcpy(devs_[i].raw_ad, pkt->data, n);
                if (!devs_[i].name[0]) parse_ble_ad(pkt->data, n, devs_[i].tag, devs_[i].name);
            }
            return;
        }
    }

    size_t slot = (dev_cnt_ < MAX_LAB_BLE) ? dev_cnt_++ : (rx_pkts_ % MAX_LAB_BLE);
    BleLabDev d{};
    d.used = true;
    std::memcpy(d.mac, pkt->macAddress, 6);
    d.rssi = cal_db;
    d.best_rssi = cal_db;
    d.hits = 1;
    d.ch = cur_ch_;
    if (have_gps) {
        d.best_lat = my_lat_;
        d.best_lon = my_lon_;
        d.has_gps = true;
    }
    uint8_t n = pkt->dataLen > 31 ? 31 : pkt->dataLen;
    d.raw_len = n;
    if (n > 0) {
        std::memcpy(d.raw_ad, pkt->data, n);
        parse_ble_ad(pkt->data, n, d.tag, d.name);
    } else {
        std::strcpy(d.tag, "BLE");
    }
    devs_[slot] = d;
    if (d.has_gps) log_mac_gps(d);
    if (dev_cnt_ == 1) sel_ = 0;
}

void BleLabView::on_gps(const GPSPosDataMessage* msg) {
    if (!msg) return;
    if (msg->lat < -90.0f || msg->lat > 90.0f || msg->lon < -180.0f || msg->lon > 180.0f) return;
    my_lat_ = msg->lat;
    my_lon_ = msg->lon;
    has_live_gps_ = true;
    refresh_hud();
}

void BleLabView::log_mac_gps(const BleLabDev& d) {
    ensure_directory(logs_dir);
    File f{};
    if (!f.append(logs_dir / u"BLE_LAB_GPS.CSV").is_valid()) {
        char sla[18]{}, slo[18]{}, line[112]{};
        fmt_coord(d.best_lat, sla, sizeof(sla), 5);
        fmt_coord(d.best_lon, slo, sizeof(slo), 5);
        std::snprintf(line, sizeof(line), "%02X:%02X:%02X:%02X:%02X:%02X,%s,%s,%d,CH%u,%s,%s,%s\r\n",
                      d.mac[0], d.mac[1], d.mac[2], d.mac[3], d.mac[4], d.mac[5],
                      d.tag, d.name[0] ? d.name : "-", static_cast<int>(d.best_rssi),
                      static_cast<unsigned>(d.ch), sla, slo, has_live_gps_ ? "LIVE" : "HOME");
        f.write(line, std::strlen(line));
    }
}

void BleLabView::on_tick_second() {
    if (tx_live_) {
        if (!radio::tx_active()) {
            status_err_ = true;
            status_msg_ = "TX AUTO-STOPPED ([SAFE])";
            enter_rx_mode();
            return;
        }
    } else if (ch_mode_ == 0) {
        cur_ch_ = (cur_ch_ == 37) ? 38 : (cur_ch_ == 38 ? 39 : 37);
        receiver_model.set_target_frequency(ch_to_freq(cur_ch_));
        baseband::set_btlerx(cur_ch_);
    }
    refresh_hud();
}

void BleLabView::cycle_profile() {
    prof_ = static_cast<BeaconProfile>((static_cast<uint8_t>(prof_) + 1u) % 5u);
    btn_prof.set_text(prof_btn(prof_));
    build_tx_payload();
    status_err_ = false;
    status_msg_ = prof_name(prof_);
    refresh_hud();
}

void BleLabView::cycle_ch_mode() {
    ch_mode_ = static_cast<uint8_t>((ch_mode_ + 1u) & 3u);
    static constexpr const char* kBtns[4] = {"C:AU", "C:37", "C:38", "C:39"};
    btn_ch.set_text(kBtns[ch_mode_]);
    if (ch_mode_ == 1) cur_ch_ = 37;
    else if (ch_mode_ == 2) cur_ch_ = 38;
    else if (ch_mode_ == 3) cur_ch_ = 39;
    if (!tx_live_) {
        receiver_model.set_target_frequency(ch_to_freq(cur_ch_));
        baseband::set_btlerx(cur_ch_);
    }
    refresh_hud();
}

void BleLabView::refresh_hud() {
    const bool armed = (radio::tx_block_reason(static_cast<int64_t>(ch_to_freq(cur_ch_))) == radio::ghost::Block::None);
    hud.set_state(&devs_, dev_cnt_, sel_, prof_, tx_live_, armed, cur_ch_, ch_mode_,
                  rx_pkts_, tx_pkts_, tx_mac_, tx_adv_, status_msg_, status_err_);
}

}  // namespace ui::external_app::ble_lab
