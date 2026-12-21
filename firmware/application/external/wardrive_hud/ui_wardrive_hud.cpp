/*
 * M1DKN1GHT Wardrive HUD - Deep Passive BLE Inspector Implementation
 */
#include "ui_wardrive_hud.hpp"

#include "baseband_api.hpp"
#include "file.hpp"
#include "file_path.hpp"
#include "portapack.hpp"
#include "string_format.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

using namespace portapack;

namespace ui::external_app::wardrive_hud {

static void wd_fmt_coord(char* out, size_t n, float v, int dec) {
    bool neg = (v < 0.0f);
    if (neg) v = -v;
    int32_t scale = (dec == 5) ? 100000 : 10000;
    int32_t scaled = static_cast<int32_t>(v * static_cast<float>(scale) + 0.5f);
    int32_t whole = scaled / scale;
    int32_t frac = scaled % scale;
    if (dec == 5) std::snprintf(out, n, "%s%ld.%05ld", neg ? "-" : "", static_cast<long>(whole), static_cast<long>(frac));
    else std::snprintf(out, n, "%s%ld.%04ld", neg ? "-" : "", static_cast<long>(whole), static_cast<long>(frac));
}

static bool wd_load_home(float& lat_io, float& lon_io) {
    File f;
    if (f.open(gps_dir / u"HOME.TXT", true, false).is_valid()) return false;
    char buf[64]{};
    auto res = f.read(buf, sizeof(buf) - 1);
    if (!res.is_ok() || res.value() < 5) return false;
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
            return true;
        }
    }
    return false;
}

__attribute__((optimize("no-tree-switch-conversion")))
static const char* mfg_full_name(uint16_t cid, uint8_t vid) {
    if (cid == 0x004C) return "Apple Inc";
    if (cid == 0x0075) return "Samsung";
    if (cid == 0x00E0) return "Google LLC";
    if (cid == 0x0006) return "Microsoft";
    if (cid == 0x0171) return "Amazon";
    if (cid == 0x0059) return "Nordic Semi";
    if (cid == 0x02E5) return "Espressif";
    if (cid == 0x0087) return "Garmin";
    if (cid == 0x0157) return "Xiaomi";
    if (cid == 0x012D) return "Sony Corp";
    if (cid == 0x009E) return "Bose Corp";
    if (cid == 0x038F) return "Fitbit";
    if (cid == 0x058E || cid == 0x01AB) return "Meta/Oculus";
    if (cid == 0x000F) return "Broadcom";
    if (cid == 0x000A) return "Qualcomm";
    if (cid == 0x0002) return "Intel Corp";
    if (cid == 0x000D) return "Texas Inst";
    if (cid == 0x005D) return "Realtek";
    if (cid == 0x0046) return "MediaTek";
    if (cid == 0x0131) return "Cypress";
    if (cid == 0x00E5) return "Tesla/OEM";
    if (cid == 0x0104) return "Harman/JBL";
    if (vid == 6) return "Tile Inc";
    if (vid == 9) return "Flipper Dev";
    if (vid == 11) return "FAA Drone";
    return "Unknown Mfg";
}

__attribute__((optimize("no-tree-switch-conversion")))
static const char* vendor_tag(uint8_t v) {
    if (v == 1) return "AIRTAG";
    if (v == 2) return "APPLE ";
    if (v == 3) return "SAMSNG";
    if (v == 4) return "GOOGLE";
    if (v == 5) return "WIN-PC";
    if (v == 6) return "TILE! ";
    if (v == 7) return "AMAZON";
    if (v == 8) return "TESLA ";
    if (v == 9) return "FLIPPR";
    if (v == 10) return "ESP32 ";
    if (v == 11) return "DRONE!";
    if (v == 12) return "META  ";
    if (v == 13) return "AUDIO ";
    return "BLE   ";
}

static ui::Color vendor_col(uint8_t v) {
    if (v == 1 || v == 6 || v == 11) return ui::Color(255, 64, 144);  // Trackers / Drones magenta
    if (v == 9 || v == 10) return ui::Color(92, 212, 255);             // Flipper / ESP32 gold
    if (v == 2) return ui::Color(80, 224, 255);                       // Apple cyan
    if (v == 3 || v == 4) return ui::Color(0, 224, 128);              // Samsung / Google green
    return ui::Color(92, 212, 255);                                   // Amber default
}

static const char* mac_addr_type(uint8_t b0) {
    uint8_t top = static_cast<uint8_t>((b0 >> 6) & 0x03);
    if (top == 3) return "STAT";  // Static Random
    if (top == 1) return "RPA";   // Resolvable Private (MAC Rotation)
    if (top == 0) return "NRPA";  // Non-Resolvable Private
    return "PUB";                 // Public / IEEE OUI
}

__attribute__((optimize("no-tree-switch-conversion")))
static const char* pdu_name(uint8_t p) {
    uint8_t t = static_cast<uint8_t>(p & 0x0F);
    if (t == 0) return "ADV_IND";
    if (t == 1) return "ADV_DIR";
    if (t == 2) return "ADV_NON";
    if (t == 3) return "SCAN_RQ";
    if (t == 4) return "SCAN_RS";
    if (t == 5) return "CONN_RQ";
    if (t == 6) return "ADV_SCN";
    return "BLE_PDU";
}

__attribute__((optimize("no-tree-switch-conversion")))
static const char* sec_long(uint8_t s) {
    if (s == 1) return "PAIRABLE";
    if (s == 2) return "CONN-BND";
    if (s == 3) return "ENC-FMY";
    if (s == 4) return "ENC-CONT";
    if (s == 5) return "ACTIVE";
    return "OPEN-BCN";
}

__attribute__((optimize("no-tree-switch-conversion")))
static const char* sec_short(uint8_t s) {
    if (s == 1) return "PAIR";
    if (s == 2) return "BOND";
    if (s == 3) return "FMY ";
    if (s == 4) return "ENC ";
    if (s == 5) return "LINK";
    return "OPEN";
}

static const char* bt_stack_str(uint8_t flags) {
    if (flags == 0) return "BLE";
    if (flags & 0x04) return "LE-ONLY";
    return "DUAL-BT";
}

static void parse_ble_deep(const BlePacketData* pkt, Emitter& e) {
    e.pdu_type = pkt->type;
    e.raw_len = (pkt->dataLen > 8) ? 8 : pkt->dataLen;
    if (e.raw_len > 0) std::memcpy(e.raw_ad, pkt->data, e.raw_len);

    const uint8_t* data = pkt->data;
    const uint8_t len = pkt->dataLen;
    uint8_t apple_sub = 0;

    uint8_t i = 0;
    while (i + 1 < len) {
        uint8_t flen = data[i];
        if (flen == 0 || i + flen >= len) break;
        uint8_t ftype = data[i + 1];

        if (ftype == 0x01 && flen >= 2) {
            e.ad_flags = data[i + 2];
        } else if (ftype == 0x0A && flen >= 2) {
            e.tx_pwr = static_cast<int8_t>(data[i + 2]);
        } else if ((ftype == 0x08 || ftype == 0x09) && flen > 1) {
            uint8_t copy = static_cast<uint8_t>(flen - 1);
            if (copy > 11) copy = 11;
            for (uint8_t k = 0; k < copy; ++k) {
                char c = static_cast<char>(data[i + 2 + k]);
                e.name[k] = (c >= 32 && c <= 126) ? c : '.';
            }
            e.name[copy] = '\0';
            if (std::strstr(e.name, "Flipper")) e.vendor_id = 9;
            else if (std::strstr(e.name, "ESP") || std::strstr(e.name, "esp")) e.vendor_id = 10;
            else if (std::strstr(e.name, "Tesla")) e.vendor_id = 8;
        } else if (ftype == 0xFF && flen >= 4) {
            uint16_t cid = static_cast<uint16_t>(data[i + 2] | (data[i + 3] << 8));
            e.company_id = cid;
            if (cid == 0x004C) {
                apple_sub = (flen >= 5) ? data[i + 4] : 0;
                e.vendor_id = (apple_sub == 0x12 || apple_sub == 0x19) ? 1 : 2;
            } else if (cid == 0x0075) e.vendor_id = 3;
            else if (cid == 0x00E0) e.vendor_id = 4;
            else if (cid == 0x0006) e.vendor_id = 5;
            else if (cid == 0x0171) e.vendor_id = 7;
            else if (cid == 0x02E5) e.vendor_id = 10;
            else if (cid == 0x058E || cid == 0x01AB) e.vendor_id = 12;
            else if (cid == 0x009E || cid == 0x012D || cid == 0x0104) e.vendor_id = 13;
        } else if ((ftype == 0x02 || ftype == 0x03 || ftype == 0x16) && flen >= 3) {
            uint16_t u16 = static_cast<uint16_t>(data[i + 2] | (data[i + 3] << 8));
            e.svc_uuid = u16;
            if (u16 == 0xFFFA) e.vendor_id = 11;
            else if (u16 == 0xFEED) e.vendor_id = 6;
            else if (u16 == 0xFD5A) e.vendor_id = 3;
            else if (u16 == 0x3081 || u16 == 0x3082) e.vendor_id = 9;
        }
        i = static_cast<uint8_t>(i + flen + 1);
    }

    // Derive plain-English BLE Security / Pairing Posture from real PDU + Flags + Continuity
    const uint8_t pt = static_cast<uint8_t>(e.pdu_type & 0x0F);
    if (e.company_id == 0x004C && (apple_sub == 0x12 || apple_sub == 0x19)) {
        e.sec_code = 3;  // ENC-FMY (rotating public-key FindMy)
    } else if (e.company_id == 0x004C && apple_sub != 0) {
        e.sec_code = 4;  // ENC-CONT (Apple encrypted Continuity)
    } else if (pt == 5 || pt == 3) {
        e.sec_code = 5;  // ACTIVE (CONNECT_REQ / SCAN_REQ)
    } else if (pt == 0 && (e.ad_flags & 0x03)) {
        e.sec_code = 1;  // PAIRABLE (Connectable + Discoverable!)
    } else if (pt == 0 || pt == 1) {
        e.sec_code = 2;  // CONN-BND (Connectable Bonded / Non-Discoverable)
    } else {
        e.sec_code = 0;  // OPEN-BCN (Non-connectable broadcast beacon)
    }
}

/* WardriveCanvas ********************************************************/

void WardriveCanvas::set_data(const std::array<Emitter, MAX_EMITTERS>* list,
                              const std::array<uint8_t, HIST_BINS>* hist,
                              size_t selected, uint8_t ch, uint32_t total_pkts) {
    list_ = list;
    hist_ = hist;
    selected_ = selected;
    ch_ = ch;
    total_pkts_ = total_pkts;
    set_dirty();
}

void WardriveCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg(10, 10, 12);
    const ui::Color gold(92, 212, 255);
    const ui::Color amber(28, 136, 255);
    const ui::Font& fnt = ui::Theme::getInstance()->fg_light->font;
    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, amber);

    // 1. Compact Sparkline Strip (y+2 .. y+22)
    const int16_t gx = static_cast<int16_t>(r.left() + 4);
    const int16_t gy = static_cast<int16_t>(r.top() + 2);
    const int16_t gw = 232;
    const int16_t gh = 20;
    painter.fill_rectangle({gx, gy, gw, gh}, ui::Color(10, 16, 30));
    painter.draw_rectangle({gx, gy, gw, gh}, ui::Color(24, 62, 136));
    if (hist_) {
        for (size_t i = 0; i < HIST_BINS; ++i) {
            uint8_t v = (*hist_)[i];
            int16_t bh = static_cast<int16_t>((static_cast<int32_t>(v > 32 ? 32 : v) * 16) / 32);
            if (bh > 0) {
                ui::Color bc = (bh > 10) ? gold : amber;
                painter.fill_rectangle({static_cast<ui::Coord>(gx + 4 + static_cast<int16_t>(i) * 4),
                                        static_cast<ui::Coord>(gy + gh - 2 - bh), 3, bh}, bc);
            }
        }
    }

    // 2. Selectable Roster (y+24 .. y+92 -> 4 crisp 8x16 rows)
    size_t idx_list[MAX_EMITTERS];
    size_t n = 0;
    if (list_) {
        for (size_t i = 0; i < MAX_EMITTERS; ++i) {
            if ((*list_)[i].used) idx_list[n++] = i;
        }
    }
    size_t sel_pos = 0;
    for (size_t i = 0; i < n; ++i) {
        if (idx_list[i] == selected_) { sel_pos = i; break; }
    }
    constexpr size_t VIS = 4;
    size_t start = (sel_pos >= VIS) ? (sel_pos - VIS + 1) : 0;

    for (size_t row = 0; row < VIS && (start + row) < n; ++row) {
        const size_t idx = idx_list[start + row];
        const auto& e = (*list_)[idx];
        const bool is_sel = (idx == selected_);
        const int16_t ry = static_cast<int16_t>(r.top() + 24 + static_cast<int16_t>(row) * 17);
        ui::Color rbg = is_sel ? ui::Color(14, 34, 74) : ((row & 1) ? ui::Color(15, 15, 20) : bg);
        painter.fill_rectangle({r.left() + 2, ry, r.width() - 4, 16}, rbg);

        char line[32];
        std::snprintf(line, sizeof(line), "%-6.6s %02X:%02X:%02X %-4.4s %3d %3u",
                      vendor_tag(e.vendor_id),
                      e.mac[3], e.mac[4], e.mac[5],
                      sec_short(e.sec_code),
                      static_cast<int>(e.rssi),
                      static_cast<unsigned>(e.hits > 999 ? 999 : e.hits));
        painter.draw_string({static_cast<ui::Coord>(r.left() + 4), static_cast<ui::Coord>(ry)},
                            fnt, is_sel ? gold : vendor_col(e.vendor_id), rbg, line);
    }

    // 3. Deep Inspector Dossier Card for Selected Device (y+94 .. y+222 -> 7 crisp 8x16 lines)
    const int16_t dy = static_cast<int16_t>(r.top() + 94);
    const ui::Color dbg(16, 16, 20);
    painter.fill_rectangle({r.left() + 3, dy, r.width() - 6, 127}, dbg);
    painter.draw_rectangle({r.left() + 3, dy, r.width() - 6, 127}, gold);
    painter.fill_rectangle({r.left() + 3, dy, 10, 2}, ui::Color::white());
    painter.fill_rectangle({r.right() - 13, dy, 10, 2}, ui::Color::white());

    if (!list_ || selected_ >= MAX_EMITTERS || !(*list_)[selected_].used) {
        painter.draw_string({static_cast<ui::Coord>(r.left() + 10), static_cast<ui::Coord>(dy + 20)},
                            fnt, gold, dbg, "SCANNING BLE CH37/38/39..");
        painter.draw_string({static_cast<ui::Coord>(r.left() + 10), static_cast<ui::Coord>(dy + 44)},
                            fnt, ui::Color::cyan(), dbg, "Full MAC + Mfg + Hex CID");
        painter.draw_string({static_cast<ui::Coord>(r.left() + 10), static_cast<ui::Coord>(dy + 68)},
                            fnt, ui::Color::green(), dbg, "Security + PDU + Raw Hex");
        return;
    }

    const auto& s = (*list_)[selected_];
    char b1[32], b2[32], b3[32], b4[44], b5[36], b6[36], b7[36];

    std::snprintf(b1, sizeof(b1), "MAC:%02X:%02X:%02X:%02X:%02X:%02X [%s]",
                  s.mac[0], s.mac[1], s.mac[2], s.mac[3], s.mac[4], s.mac[5],
                  mac_addr_type(s.mac[0]));
    if (s.company_id != 0xFFFF) {
        std::snprintf(b2, sizeof(b2), "MFG:%-13.13s (0x%04X)",
                      mfg_full_name(s.company_id, s.vendor_id), static_cast<unsigned>(s.company_id));
    } else {
        std::snprintf(b2, sizeof(b2), "MFG:%-13.13s (No CID)",
                      mfg_full_name(s.company_id, s.vendor_id));
    }
    std::snprintf(b3, sizeof(b3), "SEC:%-8.8s %s %s",
                  sec_long(s.sec_code), pdu_name(s.pdu_type), bt_stack_str(s.ad_flags));

    char txbuf[10];
    if (s.tx_pwr != -128) std::snprintf(txbuf, sizeof(txbuf), "%+ddB", static_cast<int>(s.tx_pwr));
    else std::snprintf(txbuf, sizeof(txbuf), "N/A");
    std::snprintf(b4, sizeof(b4), "UUID:%04X TX:%-4.4s CH%u %ddB",
                  static_cast<unsigned>(s.svc_uuid), txbuf,
                  static_cast<unsigned>(s.ch), static_cast<int>(s.rssi));

    std::snprintf(b5, sizeof(b5), "NAME:%-12.12s %ux %us",
                  (s.name[0] != '\0') ? s.name : "(Hidden)",
                  static_cast<unsigned>(s.hits), static_cast<unsigned>(s.age_s));

    size_t pos = static_cast<size_t>(std::snprintf(b6, sizeof(b6), "HEX:"));
    const uint8_t max_hex = (s.raw_len > 7) ? 7 : s.raw_len;
    for (uint8_t k = 0; k < max_hex && pos + 3 < sizeof(b6); ++k) {
        pos += static_cast<size_t>(std::snprintf(b6 + pos, sizeof(b6) - pos, "%02X ", s.raw_ad[k]));
    }
    if (s.gps_src > 0) {
        char la[14], lo[14];
        wd_fmt_coord(la, sizeof(la), s.best_lat, 4);
        wd_fmt_coord(lo, sizeof(lo), s.best_lon, 4);
        std::snprintf(b7, sizeof(b7), "GPS:%s,%s %c", la, lo, (s.gps_src == 2) ? 'L' : 'H');
    } else {
        std::snprintf(b7, sizeof(b7), "GPS:No Fix (Plug GPS)");
    }

    painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(dy + 4)},
                        fnt, gold, dbg, b1);
    painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(dy + 21)},
                        fnt, ui::Color::cyan(), dbg, b2);
    painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(dy + 38)},
                        fnt,
                        (s.sec_code == 1) ? ui::Color(0, 224, 128) : ((s.sec_code == 3) ? ui::Color(255, 64, 144) : amber),
                        dbg, b3);
    painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(dy + 55)},
                        fnt, ui::Color::white(), dbg, b4);
    painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(dy + 72)},
                        fnt, ui::Color::light_grey(), dbg, b5);
    painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(dy + 89)},
                        fnt, ui::Color(92, 212, 255), dbg, b6);
    painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(dy + 106)},
                        fnt, (s.gps_src == 2) ? ui::Color::green() : ui::Color(150, 200, 170), dbg, b7);
}

/* WardriveHudView *******************************************************/

WardriveHudView::WardriveHudView(ui::NavigationView& nav)
    : nav_{nav} {
    baseband::run_image(portapack::spi_flash::image_tag_btle_rx);

    add_children({
        &txt_hdr,
        &field_lna,
        &field_vga,
        &field_amp,
        &txt_uniq,
        &canvas,
        &txt_status,
        &btn_csv,
        &btn_hunt,
        &btn_next,
        &btn_clr,
    });

    txt_hdr.set_style(ui::Theme::getInstance()->fg_yellow);
    txt_uniq.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_status.set_style(ui::Theme::getInstance()->fg_light);

    btn_csv.on_select = [this](ui::Button&) { export_csv(); };
    btn_hunt.on_select = [this](ui::Button&) { handoff_geiger(); };
    btn_next.on_select = [this](ui::Button&) { on_encoder(1); };
    btn_clr.on_select = [this](ui::Button&) {
        for (auto& e : emitters_) e = Emitter{};
        hist_.fill(0);
        selected_ = 0;
        total_pkts_ = 0;
        unique_cnt_ = 0;
        txt_status.set("ROSTER CLEARED");
        refresh_hud();
    };

    if (!settings_.loaded()) {
        field_lna.set_value(32);
        field_vga.set_value(32);
    }

    receiver_model.set_modulation(ReceiverModel::Mode::WidebandFMAudio);
    receiver_model.set_sampling_rate(4000000);
    receiver_model.set_baseband_bandwidth(4000000);
    receiver_model.set_target_frequency(2402000000LL);
    receiver_model.enable();
    baseband::set_btlerx(37);
    has_home_gps_ = wd_load_home(my_lat_, my_lon_);

    sig_tick_ = rtc_time::signal_tick_second += [this]() { on_tick_second(); };
    refresh_hud();
}

WardriveHudView::~WardriveHudView() {
    rtc_time::signal_tick_second -= sig_tick_;
    receiver_model.disable();
    baseband::shutdown();
}

void WardriveHudView::focus() {
    btn_csv.focus();
}

bool WardriveHudView::on_encoder(const ui::EncoderEvent delta) {
    for (size_t step = 0; step < MAX_EMITTERS; ++step) {
        if (delta > 0) selected_ = (selected_ + 1) % MAX_EMITTERS;
        else selected_ = (selected_ == 0) ? (MAX_EMITTERS - 1) : (selected_ - 1);
        if (emitters_[selected_].used) break;
    }
    refresh_hud();
    return true;
}

void WardriveHudView::on_gps(const GPSPosDataMessage* msg) {
    if (!msg) return;
    if (msg->lat < -90.0f || msg->lat > 90.0f || msg->lon < -180.0f || msg->lon > 180.0f) return;
    if (msg->lat == 0.0f && msg->lon == 0.0f) return;
    my_lat_ = msg->lat;
    my_lon_ = msg->lon;
    my_sats_ = msg->satinuse;
    has_live_gps_ = true;
    // Stamp any already-heard emitters that had no GPS yet
    for (auto& e : emitters_) {
        if (e.used && e.gps_src == 0) {
            e.best_lat = my_lat_;
            e.best_lon = my_lon_;
            e.best_rssi = e.rssi;
            e.gps_src = 2;
        }
    }
    refresh_hud();
}

void WardriveHudView::on_ble_packet(const BlePacketData* pkt) {
    if (!pkt) return;
    total_pkts_++;
    sec_pkts_++;

    Emitter* slot = nullptr;
    Emitter* empty = nullptr;
    Emitter* oldest = &emitters_[0];
    for (auto& e : emitters_) {
        if (e.used && std::memcmp(e.mac, pkt->macAddress, 6) == 0) { slot = &e; break; }
        if (!e.used && !empty) empty = &e;
        if (e.used && e.age_s > oldest->age_s) oldest = &e;
    }
    // Convert HackRF proc_btlerx normalized max_dB (-28..+13) to calibrated -dBm (-90..-49)
    const int16_t pkt_db = static_cast<int16_t>(
        std::max<int>(-98, std::min<int>(-28, static_cast<int>(pkt->max_dB) - 62)));
    if (!slot) {
        slot = empty ? empty : oldest;
        *slot = Emitter{};
        slot->used = true;
        std::memcpy(slot->mac, pkt->macAddress, 6);
        slot->rssi = pkt_db;
        unique_cnt_++;
    } else {
        slot->rssi = static_cast<int16_t>((slot->rssi * 3 + pkt_db) / 4);
    }
    slot->ch = cur_ch_;
    slot->hits++;
    slot->age_s = 0;
    parse_ble_deep(pkt, *slot);

    if (has_live_gps_) {
        if (slot->gps_src < 2 || pkt_db >= slot->best_rssi) {
            slot->best_rssi = pkt_db;
            slot->best_lat = my_lat_;
            slot->best_lon = my_lon_;
            slot->gps_src = 2;
        }
    } else if (has_home_gps_ && slot->gps_src == 0) {
        slot->best_rssi = pkt_db;
        slot->best_lat = my_lat_;
        slot->best_lon = my_lon_;
        slot->gps_src = 1;
    }

    if (!emitters_[selected_].used) {
        selected_ = static_cast<size_t>(slot - emitters_.data());
    }
}

void WardriveHudView::on_tick_second() {
    static constexpr uint8_t kChs[3] = {37, 38, 39};
    static constexpr int64_t kFreqs[3] = {2402000000LL, 2426000000LL, 2480000000LL};
    ch_idx_ = static_cast<uint8_t>((ch_idx_ + 1) % 3);
    cur_ch_ = kChs[ch_idx_];
    receiver_model.set_target_frequency(kFreqs[ch_idx_]);
    baseband::set_btlerx(cur_ch_);

    for (size_t i = 0; i + 1 < HIST_BINS; ++i) hist_[i] = hist_[i + 1];
    hist_[HIST_BINS - 1] = (sec_pkts_ > 255) ? 255 : static_cast<uint8_t>(sec_pkts_);
    sec_pkts_ = 0;

    for (auto& e : emitters_) {
        if (e.used && e.age_s < 9999) e.age_s++;
    }
    refresh_hud();
}

void WardriveHudView::export_csv() {
    ensure_directory(logs_dir);
    auto path = next_filename_matching_pattern(logs_dir / u"WARDRIVE_????.CSV");
    if (path.empty()) {
        txt_status.set("ERR: SD PATH FAILED");
        return;
    }
    File f{};
    if (f.create(path).is_valid()) {
        txt_status.set("ERR: CSV WRITE FAILED");
        return;
    }
    f.write_line("MAC,ADDR_TYPE,MFG,CID_HEX,NAME,PDU,SECURITY,BT_MODE,UUID_HEX,TX_DBM,RSSI_DBM,PEAK_DBM,PEAK_LAT,PEAK_LON,GPS_SRC,CH,HITS,RAW_HEX");
    uint32_t rows = 0;
    for (const auto& e : emitters_) {
        if (!e.used) continue;
        char hexbuf[24]{};
        size_t hp = 0;
        for (uint8_t k = 0; k < e.raw_len && hp + 3 < sizeof(hexbuf); ++k) {
            hp += static_cast<size_t>(std::snprintf(hexbuf + hp, sizeof(hexbuf) - hp, "%02X", e.raw_ad[k]));
        }
        char lat_s[16] = "0", lon_s[16] = "0";
        if (e.gps_src > 0) {
            wd_fmt_coord(lat_s, sizeof(lat_s), e.best_lat, 5);
            wd_fmt_coord(lon_s, sizeof(lon_s), e.best_lon, 5);
        }
        const char* gsrc = (e.gps_src == 2) ? "LIVE" : ((e.gps_src == 1) ? "HOME" : "NONE");
        char line[220];
        std::snprintf(line, sizeof(line),
                      "%02X:%02X:%02X:%02X:%02X:%02X,%s,%s,0x%04X,%s,%s,%s,%s,0x%04X,%d,%d,%d,%s,%s,%s,%u,%u,%s",
                      e.mac[0], e.mac[1], e.mac[2], e.mac[3], e.mac[4], e.mac[5],
                      mac_addr_type(e.mac[0]),
                      mfg_full_name(e.company_id, e.vendor_id),
                      static_cast<unsigned>(e.company_id == 0xFFFF ? 0 : e.company_id),
                      e.name,
                      pdu_name(e.pdu_type),
                      sec_long(e.sec_code),
                      bt_stack_str(e.ad_flags),
                      static_cast<unsigned>(e.svc_uuid),
                      static_cast<int>(e.tx_pwr),
                      static_cast<int>(e.rssi),
                      static_cast<int>(e.best_rssi),
                      lat_s, lon_s, gsrc,
                      static_cast<unsigned>(e.ch),
                      static_cast<unsigned>(e.hits),
                      hexbuf);
        f.write_line(line);
        rows++;
    }
    txt_status.set("SAVED " + to_string_dec_uint(rows) + " -> " + path.filename().string());
}

void WardriveHudView::handoff_geiger() {
    if (selected_ >= MAX_EMITTERS || !emitters_[selected_].used) {
        txt_status.set("WAIT FOR BLE DEVICE FIRST");
        return;
    }
    ensure_directory(u"SETTINGS");
    const auto& e = emitters_[selected_];
    File f{};
    if (!f.create(u"SETTINGS/GEIGER.TGT").is_valid()) {
        char line[64];
        std::snprintf(line, sizeof(line), "BLE,%02X:%02X:%02X:%02X:%02X:%02X,%s\r\n",
                      e.mac[0], e.mac[1], e.mac[2], e.mac[3], e.mac[4], e.mac[5],
                      vendor_tag(e.vendor_id));
        f.write(line, std::strlen(line));
    }
    txt_status.set("LOCKING MAC IN RF GEIGER...");
    ui::request_deferred_app_launch("rf_geiger");
}

void WardriveHudView::refresh_hud() {
    const char* gt = has_live_gps_ ? " GPS" : (has_home_gps_ ? " HOM" : " ---");
    txt_hdr.set("WD CH" + to_string_dec_uint(cur_ch_) + gt);
    txt_uniq.set("U:" + to_string_dec_uint(unique_cnt_, 2));
    canvas.set_data(&emitters_, &hist_, selected_, cur_ch_, total_pkts_);
}

}  // namespace ui::external_app::wardrive_hud
