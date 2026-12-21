/*
 * ARMED-GHOST-v9 WardriveHud - Live BLE/2.4G Emitter Fingerprinting & WiGLE CSV HUD
 */
#include "ui_wardrive_hud.hpp"

#include "baseband_api.hpp"
#include "file.hpp"
#include "file_path.hpp"
#include "portapack.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <cstring>

using namespace portapack;

namespace ui::external_app::wardrive_hud {

__attribute__((optimize("no-tree-switch-conversion")))
static const char* vendor_tag(uint8_t v) {
    if (v == 1) return "AIRTAG";
    if (v == 2) return "APPLE ";
    if (v == 3) return "SAMSNG";
    if (v == 4) return "GOOGLE";
    if (v == 5) return "MSFT  ";
    if (v == 6) return "TILE  ";
    if (v == 7) return "AMAZON";
    if (v == 8) return "TESLA ";
    if (v == 9) return "FLIPPR";
    if (v == 10) return "ESP32 ";
    return "BLE   ";
}

static ui::Color vendor_col(uint8_t v) {
    if (v == 1 || v == 6) return ui::Color(255, 45, 130);  // Trackers hot magenta
    if (v == 9 || v == 10) return ui::Color(255, 210, 50); // Flipper / ESP32 yellow
    if (v == 2) return ui::Color(0, 225, 255);             // Apple cyber blue
    if (v == 3 || v == 4) return ui::Color(145, 95, 255);  // Samsung/Google violet
    return ui::Color(180, 195, 255);
}

static void parse_fingerprint(const uint8_t* data, uint8_t len, uint8_t& vid, char* name_out) {
    uint8_t i = 0;
    while (i + 1 < len) {
        uint8_t flen = data[i];
        if (flen == 0 || i + flen >= len) break;
        uint8_t ftype = data[i + 1];
        if ((ftype == 0x08 || ftype == 0x09) && flen > 1) {
            uint8_t copy = static_cast<uint8_t>(flen - 1);
            if (copy > 11) copy = 11;
            for (uint8_t k = 0; k < copy; ++k) {
                char c = static_cast<char>(data[i + 2 + k]);
                name_out[k] = (c >= 32 && c <= 126) ? c : '.';
            }
            name_out[copy] = '\0';
            if (std::strstr(name_out, "Flipper")) vid = 9;
            else if (std::strstr(name_out, "ESP") || std::strstr(name_out, "esp")) vid = 10;
            else if (std::strstr(name_out, "Tesla")) vid = 8;
        } else if (ftype == 0xFF && flen >= 4) {
            uint16_t cid = static_cast<uint16_t>(data[i + 2] | (data[i + 3] << 8));
            if (cid == 0x004C) {
                vid = (flen >= 5 && (data[i + 4] == 0x12 || data[i + 4] == 0x07)) ? 1 : 2;
            } else if (cid == 0x0075) vid = 3;
            else if (cid == 0x00E0) vid = 4;
            else if (cid == 0x0006) vid = 5;
            else if (cid == 0x0171) vid = 7;
            else if (cid == 0x02E5) vid = 10;
        } else if ((ftype == 0x02 || ftype == 0x03 || ftype == 0x16) && flen >= 3) {
            uint16_t u16 = static_cast<uint16_t>(data[i + 2] | (data[i + 3] << 8));
            if (u16 == 0xFEED) vid = 6;
            else if (u16 == 0xFD5A) vid = 3;
            else if (u16 == 0x3081 || u16 == 0x3082) vid = 9;  // Flipper Zero
        }
        i = static_cast<uint8_t>(i + flen + 1);
    }
}

/* WardriveCanvas ********************************************************/

void WardriveCanvas::set_data(const std::array<Emitter, MAX_EMITTERS>* list,
                              const std::array<uint8_t, HIST_BINS>* hist,
                              size_t scroll, uint8_t ch, uint32_t total_pkts) {
    list_ = list;
    hist_ = hist;
    scroll_ = scroll;
    ch_ = ch;
    total_pkts_ = total_pkts;
    set_dirty();
}

void WardriveCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg(6, 8, 22);
    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, ui::Color(70, 50, 185));

    // Top Sparkline Box (y+4 .. y+68): Live packets/sec blue-to-purple activity graph
    int16_t gx = static_cast<int16_t>(r.left() + 6);
    int16_t gy = static_cast<int16_t>(r.top() + 4);
    int16_t gw = 228;
    int16_t gh = 62;
    painter.fill_rectangle({gx, gy, gw, gh}, ui::Color(10, 12, 34));
    painter.draw_rectangle({gx, gy, gw, gh}, ui::Color(0, 175, 255));
    painter.draw_string({static_cast<ui::Coord>(gx + 3), static_cast<ui::Coord>(gy + 2)},
                        ui::font::fixed_5x8, ui::Color(0, 220, 255), ui::Color(10, 12, 34),
                        "2.4G ACTIVITY  PKTS:" + to_string_dec_uint(total_pkts_) + " CH" + to_string_dec_uint(ch_));

    if (hist_) {
        for (size_t i = 0; i < HIST_BINS; ++i) {
            uint8_t v = (*hist_)[i];
            int16_t bh = static_cast<int16_t>((static_cast<int32_t>(v > 48 ? 48 : v) * 46) / 48);
            if (bh > 0) {
                uint8_t cr = static_cast<uint8_t>((i * 220) / (HIST_BINS - 1));
                uint8_t cg = static_cast<uint8_t>(215 - (i * 170) / (HIST_BINS - 1));
                painter.fill_rectangle({static_cast<ui::Coord>(gx + 2 + static_cast<int16_t>(i) * 4),
                                        static_cast<ui::Coord>(gy + gh - 2 - bh), 3, bh},
                                       ui::Color(cr, cg, 255));
            }
        }
    }

    // Emitter Roster Header (y+70)
    painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(r.top() + 70)},
                        ui::font::fixed_5x8, ui::Color(180, 95, 255), bg, "VEND   MAC-TAIL   RSSI  HITS NAME");
    painter.draw_hline({static_cast<ui::Coord>(r.left() + 4), static_cast<ui::Coord>(r.top() + 79)}, 232, ui::Color(56, 40, 148));

    if (!list_) return;

    size_t drawn = 0;
    size_t active_idx = 0;
    for (size_t i = 0; i < MAX_EMITTERS; ++i) {
        const auto& e = (*list_)[i];
        if (!e.used) continue;
        if (active_idx++ < scroll_) continue;
        if (drawn >= 7) break;

        int16_t ry = static_cast<int16_t>(r.top() + 83 + static_cast<int16_t>(drawn) * 17);
        ui::Color col = vendor_col(e.vendor_id);

        std::string mac_tail = to_string_hex(e.mac[3], 2) + ":" + to_string_hex(e.mac[4], 2) + ":" + to_string_hex(e.mac[5], 2);
        std::string nm = (e.name[0] != '\0') ? std::string(e.name) : std::string("-");
        if (nm.size() > 8) nm.resize(8);
        std::string row = std::string(vendor_tag(e.vendor_id)) + " " + mac_tail + " " +
                          to_string_dec_int(e.rssi, 3) + " " + to_string_dec_uint(e.hits, 4) + " " + nm;
        painter.draw_string({static_cast<ui::Coord>(r.left() + 5), ry}, ui::font::fixed_5x8, col, bg, row);

        // Mini signal bar under row
        int32_t norm = e.rssi + 100;
        if (norm < 0) norm = 0;
        if (norm > 65) norm = 65;
        int16_t sw = static_cast<int16_t>((norm * 228) / 65);
        painter.fill_rectangle({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(ry + 10), 228, 3}, ui::Color(14, 18, 44));
        painter.fill_rectangle({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(ry + 10), sw, 3}, col);
        drawn++;
    }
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
        &btn_next,
        &btn_clr,
    });

    txt_hdr.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_uniq.set_style(ui::Theme::getInstance()->fg_magenta);
    txt_status.set_style(ui::Theme::getInstance()->fg_light);

    btn_csv.on_select = [this](ui::Button&) { export_csv(); };
    btn_next.on_select = [this](ui::Button&) { on_encoder(1); };
    btn_clr.on_select = [this](ui::Button&) {
        for (auto& e : emitters_) e = Emitter{};
        hist_.fill(0);
        scroll_ = 0;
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
    size_t active = 0;
    for (const auto& e : emitters_) if (e.used) active++;
    if (active <= 7) { scroll_ = 0; return true; }
    size_t max_sc = active - 7;
    if (delta > 0) scroll_ = (scroll_ < max_sc) ? scroll_ + 1 : 0;
    else scroll_ = (scroll_ > 0) ? scroll_ - 1 : max_sc;
    refresh_hud();
    return true;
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
    if (!slot) {
        slot = empty ? empty : oldest;
        *slot = Emitter{};
        slot->used = true;
        std::memcpy(slot->mac, pkt->macAddress, 6);
        slot->rssi = pkt->max_dB;
        unique_cnt_++;
    } else {
        slot->rssi = static_cast<int16_t>((slot->rssi * 3 + pkt->max_dB) / 4);
    }
    slot->ch = cur_ch_;
    slot->hits++;
    slot->age_s = 0;
    parse_fingerprint(pkt->data, pkt->dataLen, slot->vendor_id, slot->name);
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
        if (e.used) e.age_s++;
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
    f.write_line("MAC,VENDOR,NAME,CHANNEL,RSSI,HITS,TYPE");
    uint32_t rows = 0;
    for (const auto& e : emitters_) {
        if (!e.used) continue;
        std::string mac_s;
        for (int k = 0; k < 6; ++k) {
            if (k) mac_s += ":";
            mac_s += to_string_hex(e.mac[k], 2);
        }
        std::string vend(vendor_tag(e.vendor_id));
        while (!vend.empty() && vend.back() == ' ') vend.pop_back();
        std::string line = mac_s + "," + vend + "," +
                           std::string(e.name) + "," + to_string_dec_uint(e.ch) + "," +
                           to_string_dec_int(e.rssi) + "," + to_string_dec_uint(e.hits) + ",BLE";
        f.write_line(line);
        rows++;
    }
    txt_status.set("SAVED " + to_string_dec_uint(rows) + " -> " + path.filename().string());
}

void WardriveHudView::refresh_hud() {
    txt_hdr.set("WARDRIVE: CH" + to_string_dec_uint(cur_ch_));
    txt_uniq.set("U:" + to_string_dec_uint(unique_cnt_, 2));
    canvas.set_data(&emitters_, &hist_, scroll_, cur_ch_, total_pkts_);
}

}  // namespace ui::external_app::wardrive_hud
