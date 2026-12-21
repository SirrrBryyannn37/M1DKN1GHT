/*
 * ARMED-GHOST-v9 BleRadar - 2D BLE/AirTag Proximity Radar & Beacon Implementation
 */
#include "ui_ble_radar.hpp"

#include "baseband_api.hpp"
#include "portapack.hpp"
#include "radio.hpp"
#include "rtc_time.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <algorithm>
#include <cstring>

using namespace portapack;

namespace ui::external_app::ble_radar {

static const char* tx_block_text(radio::ghost::Block blk) {
    switch (blk) {
        case radio::ghost::Block::ProtectedBand:
            return "TX BLOCKED: PROTECTED BAND";
        case radio::ghost::Block::DutyTimeout:
            return "TX BLOCKED: 60s DUTY LIMIT";
        case radio::ghost::Block::NotArmed:
        default:
            return "TX BLOCKED: [SAFE] TAP HOME";
    }
}

static constexpr int16_t kSin10[36] = {
    0, 174, 342, 500, 643, 766, 866, 940, 985,
    1000, 985, 940, 866, 766, 643, 500, 342, 174,
    0, -174, -342, -500, -643, -766, -866, -940, -985,
    -1000, -985, -940, -866, -766, -643, -500, -342, -174};
static constexpr int16_t kCos10[36] = {
    1000, 985, 940, 866, 766, 643, 500, 342, 174,
    0, -174, -342, -500, -643, -766, -866, -940, -985,
    -1000, -985, -940, -866, -766, -643, -500, -342, -174,
    0, 174, 342, 500, 643, 766, 866, 940, 985};

static void draw_seg(ui::Painter& painter, int16_t x0, int16_t y0, int16_t x1, int16_t y1, ui::Color col) {
    int16_t dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int16_t dy = (y1 > y0) ? (y1 - y0) : (y0 - y1);
    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t sy = (y0 < y1) ? 1 : -1;
    int16_t err = dx - dy;
    for (int i = 0; i < 200; ++i) {
        painter.fill_rectangle({x0, y0, 1, 1}, col);
        if (x0 == x1 && y0 == y1) break;
        int16_t e2 = static_cast<int16_t>(err * 2);
        if (e2 > -dy) { err = static_cast<int16_t>(err - dy); x0 = static_cast<int16_t>(x0 + sx); }
        if (e2 < dx)  { err = static_cast<int16_t>(err + dx); y0 = static_cast<int16_t>(y0 + sy); }
    }
}

static void draw_circle(ui::Painter& painter, int16_t cx, int16_t cy, int16_t r, ui::Color col) {
    for (size_t i = 0; i < 36; ++i) {
        size_t j = (i + 1) % 36;
        draw_seg(painter,
                 static_cast<int16_t>(cx + (r * kSin10[i]) / 1000),
                 static_cast<int16_t>(cy - (r * kCos10[i]) / 1000),
                 static_cast<int16_t>(cx + (r * kSin10[j]) / 1000),
                 static_cast<int16_t>(cy - (r * kCos10[j]) / 1000),
                 col);
    }
}

static ui::Color vendor_color(BleVendor v) {
    switch (v) {
        case BleVendor::AIRTAG:  return ui::Color::red();
        case BleVendor::APPLE:   return ui::Color::cyan();
        case BleVendor::SAMSUNG: return ui::Color(80, 150, 255);
        case BleVendor::GOOGLE:  return ui::Color::green();
        case BleVendor::MSFT:    return ui::Color(92, 212, 255);
        case BleVendor::TILE:    return ui::Color::magenta();
        default:                 return ui::Color::white();
    }
}

std::string BleDevice::mac_str() const {
    return to_string_hex(mac[0], 2) + ":" + to_string_hex(mac[1], 2) + ":" +
           to_string_hex(mac[2], 2) + ":" + to_string_hex(mac[3], 2) + ":" +
           to_string_hex(mac[4], 2) + ":" + to_string_hex(mac[5], 2);
}

const char* BleDevice::vendor_tag() const {
    switch (vendor) {
        case BleVendor::AIRTAG:  return "AIRTAG!";
        case BleVendor::APPLE:   return "APPLE";
        case BleVendor::SAMSUNG: return "SAMSNG";
        case BleVendor::GOOGLE:  return "GOOGLE";
        case BleVendor::MSFT:    return "MSFT";
        case BleVendor::TILE:    return "TILE!";
        default:                 return "BLE";
    }
}

static void parse_ble_ad(const uint8_t* data, uint8_t len, BleVendor& out_vendor, char out_name[14]) {
    uint8_t i = 0;
    while (i + 1 < len && i < 38) {
        uint8_t flen = data[i];
        if (flen == 0 || i + flen >= len) break;
        uint8_t ad_type = data[i + 1];
        const uint8_t* payload = &data[i + 2];
        uint8_t plen = static_cast<uint8_t>(flen - 1);

        // Complete or Shortened Local Name
        if ((ad_type == 0x09 || ad_type == 0x08) && plen > 0 && out_name[0] == '\0') {
            uint8_t copy_n = (plen > 12) ? 12 : plen;
            for (uint8_t k = 0; k < copy_n; ++k) {
                char c = static_cast<char>(payload[k]);
                out_name[k] = (c >= 32 && c < 127) ? c : '.';
            }
            out_name[copy_n] = '\0';
        }
        // Manufacturer Specific Data (Company ID little-endian)
        else if (ad_type == 0xFF && plen >= 2) {
            uint16_t cid = static_cast<uint16_t>(payload[0] | (payload[1] << 8));
            if (cid == 0x004C) {
                // Apple Continuity: 0x12 = FindMy / AirTag, 0x07 = AirPods/Proximity
                if (plen >= 3 && payload[2] == 0x12) {
                    out_vendor = BleVendor::AIRTAG;
                } else if (out_vendor != BleVendor::AIRTAG) {
                    out_vendor = BleVendor::APPLE;
                }
            } else if (cid == 0x0075) {
                out_vendor = BleVendor::SAMSUNG;
            } else if (cid == 0x0006) {
                out_vendor = BleVendor::MSFT;
            } else if (cid == 0x00E0) {
                out_vendor = BleVendor::GOOGLE;
            }
        }
        // 16-bit Service UUIDs (Tile 0xFEED, Google FastPair 0xFE2C)
        else if ((ad_type == 0x02 || ad_type == 0x03 || ad_type == 0x16) && plen >= 2) {
            uint16_t uuid = static_cast<uint16_t>(payload[0] | (payload[1] << 8));
            if (uuid == 0xFEED || uuid == 0xFEEC) {
                out_vendor = BleVendor::TILE;
            } else if (uuid == 0xFE2C) {
                out_vendor = BleVendor::GOOGLE;
            }
        }

        i = static_cast<uint8_t>(i + flen + 1);
    }
}

/* BleScopeCanvas ********************************************************/

void BleScopeCanvas::set_state(const std::array<BleDevice, MAX_BLE_DEV>* devs,
                               size_t selected,
                               uint16_t sweep_idx,
                               bool tx_beacon,
                               uint8_t active_ch) {
    devs_ = devs;
    selected_ = selected;
    sweep_idx_ = sweep_idx % 36;
    tx_beacon_ = tx_beacon;
    active_ch_ = active_ch;
    set_dirty();
}

void BleScopeCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg = tx_beacon_ ? ui::Color(18, 6, 12) : ui::Color(6, 9, 16);
    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, tx_beacon_ ? ui::Color::red() : ui::Color(232, 128, 0));

    const int16_t cx = static_cast<int16_t>(r.left() + r.width() / 2);
    const int16_t cy = static_cast<int16_t>(r.top() + r.height() / 2);
    const int16_t max_r = 84;

    if (tx_beacon_) {
        // Animated expanding TX beacon waves
        int16_t r1 = static_cast<int16_t>(14 + ((sweep_idx_ * 4) % 70));
        int16_t r2 = static_cast<int16_t>(14 + (((sweep_idx_ + 12) * 4) % 70));
        int16_t r3 = static_cast<int16_t>(14 + (((sweep_idx_ + 24) * 4) % 70));
        draw_circle(painter, cx, cy, r1, ui::Color::red());
        draw_circle(painter, cx, cy, r2, ui::Color(200, 60, 40));
        draw_circle(painter, cx, cy, r3, ui::Color(120, 30, 25));
        painter.fill_rectangle({static_cast<ui::Coord>(cx - 4), static_cast<ui::Coord>(cy - 4), 9, 9}, ui::Color(92, 212, 255));
        painter.draw_string({static_cast<ui::Coord>(r.left() + 52), static_cast<ui::Coord>(r.top() + 8)},
                            ui::font::fixed_5x8, ui::Color(92, 212, 255), bg, "TX LAB BLE BEACON");
        painter.draw_string({static_cast<ui::Coord>(r.left() + 62), static_cast<ui::Coord>(r.bottom() - 14)},
                            ui::font::fixed_5x8, ui::Color::cyan(), bg,
                            "CH:" + to_string_dec_uint(active_ch_) + " M1DKN1GHT");
        return;
    }

    // Proximity rings: NEAR (28), MID (56), FAR (84)
    draw_circle(painter, cx, cy, 28, ui::Color(24, 62, 136));
    draw_circle(painter, cx, cy, 56, ui::Color(14, 34, 74));
    draw_circle(painter, cx, cy, max_r, ui::Color(28, 136, 255));
    painter.draw_hline({static_cast<ui::Coord>(cx - max_r), cy}, max_r * 2 + 1, ui::Color(14, 34, 74));
    painter.draw_vline({cx, static_cast<ui::Coord>(cy - max_r)}, max_r * 2 + 1, ui::Color(14, 34, 74));

    // Ring labels & channel badge
    painter.draw_string({static_cast<ui::Coord>(cx + 3), static_cast<ui::Coord>(cy - 26)},
                        ui::font::fixed_5x8, ui::Color(92, 212, 255), bg, "NEAR");
    painter.draw_string({static_cast<ui::Coord>(cx + 3), static_cast<ui::Coord>(cy - 54)},
                        ui::font::fixed_5x8, ui::Color(92, 212, 255), bg, "MID");
    painter.draw_string({static_cast<ui::Coord>(r.left() + 3), static_cast<ui::Coord>(r.top() + 3)},
                        ui::font::fixed_5x8, ui::Color::cyan(), bg,
                        "CH" + to_string_dec_uint(active_ch_));
    painter.draw_string({static_cast<ui::Coord>(r.right() - 40), static_cast<ui::Coord>(r.top() + 3)},
                        ui::font::fixed_5x8, ui::Color::red(), bg, "RED=TAG");

    // Rotating cyan sweep beam
    size_t tr1 = (sweep_idx_ + 35) % 36;
    draw_seg(painter, cx, cy,
             static_cast<int16_t>(cx + (max_r * kSin10[tr1]) / 1000),
             static_cast<int16_t>(cy - (max_r * kCos10[tr1]) / 1000),
             ui::Color(28, 96, 204));
    draw_seg(painter, cx, cy,
             static_cast<int16_t>(cx + (max_r * kSin10[sweep_idx_]) / 1000),
             static_cast<int16_t>(cy - (max_r * kCos10[sweep_idx_]) / 1000),
             ui::Color::cyan());

    painter.fill_rectangle({static_cast<ui::Coord>(cx - 2), static_cast<ui::Coord>(cy - 2), 5, 5}, ui::Color::white());

    if (!devs_) return;

    for (size_t i = 0; i < MAX_BLE_DEV; ++i) {
        const auto& d = (*devs_)[i];
        if (!d.used) continue;

        // Stronger RSSI -> closer to center (e.g. -30 dB => r=12, -95 dB => r=80)
        int32_t clamped = d.rssi;
        if (clamped > -30) clamped = -30;
        if (clamped < -95) clamped = -95;
        int16_t rad = static_cast<int16_t>(12 + ((-30 - clamped) * (max_r - 16)) / 65);

        size_t ang = d.angle_slot % 36;
        int16_t px = static_cast<int16_t>(cx + (rad * kSin10[ang]) / 1000);
        int16_t py = static_cast<int16_t>(cy - (rad * kCos10[ang]) / 1000);

        ui::Color col = (d.age > 25) ? ui::Color(85, 85, 95) : vendor_color(d.vendor);

        // AirTag / Tile tracker alert ring!
        if ((d.vendor == BleVendor::AIRTAG || d.vendor == BleVendor::TILE) && (sweep_idx_ & 2u)) {
            painter.draw_rectangle({static_cast<ui::Coord>(px - 5), static_cast<ui::Coord>(py - 5), 11, 11}, ui::Color::red());
        }

        painter.fill_rectangle({static_cast<ui::Coord>(px - 2), static_cast<ui::Coord>(py - 2), 5, 5}, col);

        if (i == selected_) {
            painter.draw_rectangle({static_cast<ui::Coord>(px - 4), static_cast<ui::Coord>(py - 4), 9, 9}, ui::Color::white());
        }

        const char* tag = (d.name[0] != '\0') ? d.name : d.vendor_tag();
        std::string st(tag);
        if (st.size() > 6) st.resize(6);
        int16_t tx = static_cast<int16_t>(px + 5);
        int16_t ty = static_cast<int16_t>(py - 4);
        if (tx + static_cast<int16_t>(st.size() * 5) > r.right() - 2)
            tx = static_cast<int16_t>(px - static_cast<int16_t>(st.size() * 5) - 5);
        if (ty < r.top() + 2) ty = static_cast<int16_t>(r.top() + 2);
        if (ty > r.bottom() - 10) ty = static_cast<int16_t>(r.bottom() - 10);
        painter.draw_string({tx, ty}, ui::font::fixed_5x8, (i == selected_) ? ui::Color::white() : col, bg, st);
    }
}

/* BleRadarView **********************************************************/

uint64_t BleRadarView::ch_to_freq(uint8_t ch) {
    if (ch == 37) return 2402000000ULL;
    if (ch == 38) return 2426000000ULL;
    return 2480000000ULL;
}

BleRadarView::BleRadarView(ui::NavigationView& nav)
    : nav_{nav} {
    add_children({
        &lbl_top,
        &field_lna,
        &field_vga,
        &field_amp,
        &rssi,
        &txt_ch,
        &scope,
        &txt_sel1,
        &txt_sel2,
        &txt_stat,
        &btn_ch,
        &btn_next,
        &btn_beacon,
        &btn_clear,
    });

    txt_ch.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_sel1.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_sel2.set_style(ui::Theme::getInstance()->fg_yellow);
    txt_stat.set_style(ui::Theme::getInstance()->fg_green);

    // Pre-build lab BLE test beacon payload ("M1DKN1GHT-01")
    uint8_t pkt[32]{};
    const char* bname = "M1DKN1GHT";
    uint8_t nlen = static_cast<uint8_t>(std::strlen(bname));
    uint8_t idx = 0;
    pkt[idx++] = 2; pkt[idx++] = 0x01; pkt[idx++] = 0x06;
    pkt[idx++] = static_cast<uint8_t>(nlen + 1); pkt[idx++] = 0x09;
    std::memcpy(&pkt[idx], bname, nlen); idx = static_cast<uint8_t>(idx + nlen);
    pkt[idx++] = 2; pkt[idx++] = 0x0A; pkt[idx++] = 0x00;
    std::string hex = to_string_hex_array(pkt, idx);
    std::memset(tx_adv_, 0, sizeof(tx_adv_));
    std::strncpy(tx_adv_, hex.c_str(), sizeof(tx_adv_) - 1);

    if (!settings_.loaded()) {
        field_lna.set_value(32);
        field_vga.set_value(32);
    }

    btn_ch.on_select = [this](ui::Button&) { cycle_channel_mode(); };
    btn_next.on_select = [this](ui::Button&) { select_next(1); };
    btn_beacon.on_select = [this](ui::Button&) {
        if (tx_beacon_)
            enter_rx_mode();
        else
            enter_beacon_tx_mode();
    };
    btn_clear.on_select = [this](ui::Button&) { clear_devices(); };

    sig_tick_second_ = rtc_time::signal_tick_second += [this]() { on_tick_second(); };

    enter_rx_mode();
}

BleRadarView::~BleRadarView() {
    rtc_time::signal_tick_second -= sig_tick_second_;
    stop_all_radio();
}

void BleRadarView::focus() {
    btn_next.focus();
}

bool BleRadarView::on_encoder(const ui::EncoderEvent delta) {
    select_next(delta > 0 ? 1 : -1);
    return true;
}

void BleRadarView::stop_all_radio() {
    tx_beacon_ = false;
    receiver_model.disable();
    transmitter_model.disable();
    baseband::shutdown();
}

void BleRadarView::enter_rx_mode() {
    stop_all_radio();
    tx_beacon_ = false;
    btn_beacon.set_text("BEACON");

    baseband::run_image(portapack::spi_flash::image_tag_btle_rx);
    receiver_model.set_modulation(ReceiverModel::Mode::WidebandFMAudio);
    receiver_model.set_sampling_rate(4000000);
    receiver_model.set_baseband_bandwidth(4000000);
    receiver_model.set_lna(field_lna.value());
    receiver_model.set_vga(field_vga.value());
    receiver_model.set_rf_amp(field_amp.value() != 0);
    receiver_model.set_target_frequency(ch_to_freq(cur_ch_));
    receiver_model.enable();
    baseband::set_btlerx(cur_ch_);

    scope.set_state(&devices_, selected_, sweep_idx_, false, cur_ch_);
    update_readouts();
}

void BleRadarView::enter_beacon_tx_mode() {
    const auto target_freq = static_cast<int64_t>(ch_to_freq(cur_ch_));
    const auto blk = radio::tx_block_reason(target_freq);
    if (blk != radio::ghost::Block::None) {
        txt_sel1.set(tx_block_text(blk));
        txt_sel1.set_style(ui::Theme::getInstance()->fg_red);
        tx_block_hold_s_ = 3;
        return;
    }

    stop_all_radio();
    baseband::run_image(portapack::spi_flash::image_tag_btle_tx);
    transmitter_model.set_sampling_rate(4000000);
    transmitter_model.set_baseband_bandwidth(4000000);
    transmitter_model.set_tx_gain(std::min<uint8_t>(20, radio::tx_gain_clamp_db()));
    transmitter_model.set_rf_amp(false);
    transmitter_model.set_target_frequency(ch_to_freq(cur_ch_));
    transmitter_model.enable();

    if (!radio::tx_active()) {
        const auto post_blk = radio::tx_block_reason(target_freq);
        enter_rx_mode();
        txt_sel1.set(post_blk != radio::ghost::Block::None ? tx_block_text(post_blk) : "TX BLOCKED: [SAFE]");
        txt_sel1.set_style(ui::Theme::getInstance()->fg_red);
        tx_block_hold_s_ = 3;
        return;
    }

    tx_block_hold_s_ = 0;
    tx_beacon_ = true;
    tx_pkts_ = 0;
    btn_beacon.set_text("STOPTX");
    txt_sel1.set_style(ui::Theme::getInstance()->fg_red);

    send_next_beacon();
    scope.set_state(&devices_, selected_, sweep_idx_, true, cur_ch_);
    update_readouts();
}

void BleRadarView::send_next_beacon() {
    if (!tx_beacon_) return;
    static constexpr uint8_t kChs[3] = {37, 38, 39};
    const uint8_t next_ch = kChs[tx_pkts_ % 3];
    const auto next_freq = static_cast<int64_t>(ch_to_freq(next_ch));
    const auto blk = radio::tx_block_reason(next_freq);
    if (!radio::tx_active() || blk != radio::ghost::Block::None) {
        enter_rx_mode();
        txt_sel1.set(blk != radio::ghost::Block::None ? tx_block_text(blk) : "TX BLOCKED: [SAFE]");
        txt_sel1.set_style(ui::Theme::getInstance()->fg_red);
        tx_block_hold_s_ = 3;
        return;
    }
    cur_ch_ = next_ch;
    transmitter_model.set_target_frequency(ch_to_freq(cur_ch_));
    baseband::set_btletx(cur_ch_, tx_mac_, tx_adv_, 0);
    tx_pkts_++;
}

void BleRadarView::on_ble_packet(const BlePacketData* pkt) {
    if (tx_beacon_ || !pkt) return;
    rx_pkts_++;

    // Find matching MAC or allocate slot
    BleDevice* slot = nullptr;
    BleDevice* free_slot = nullptr;
    BleDevice* oldest = &devices_[0];
    for (auto& d : devices_) {
        if (d.used && std::memcmp(d.mac, pkt->macAddress, 6) == 0) {
            slot = &d;
            break;
        }
        if (!d.used && !free_slot) free_slot = &d;
        if (d.used && d.age > oldest->age) oldest = &d;
    }

    const int16_t cal_db = static_cast<int16_t>(
        std::max<int>(-98, std::min<int>(-28, static_cast<int>(pkt->max_dB) - 62)));
    if (!slot) {
        slot = free_slot ? free_slot : oldest;
        *slot = BleDevice{};
        slot->used = true;
        std::memcpy(slot->mac, pkt->macAddress, 6);
        uint32_t h = (slot->mac[0] * 31u + slot->mac[2] * 17u + slot->mac[4] * 7u + slot->mac[5]);
        slot->angle_slot = static_cast<uint8_t>(h % 36);
        slot->rssi = cal_db;
    } else {
        slot->rssi = static_cast<int16_t>((slot->rssi * 3 + cal_db) / 4);
    }

    slot->hits++;
    slot->age = 0;
    slot->channel = cur_ch_;
    parse_ble_ad(pkt->data, pkt->dataLen, slot->vendor, slot->name);

    if (!devices_[selected_].used) {
        selected_ = static_cast<size_t>(slot - devices_.data());
    }
}

void BleRadarView::on_frame_sync() {
    if (++sweep_div_ >= 5) {
        sweep_div_ = 0;
        sweep_idx_ = (sweep_idx_ + 1) % 36;
        scope.set_state(&devices_, selected_, sweep_idx_, tx_beacon_, cur_ch_);
    }
}

void BleRadarView::on_tick_second() {
    if (tx_beacon_) {
        if (!radio::tx_active()) {
            const auto blk = radio::tx_block_reason(static_cast<int64_t>(ch_to_freq(cur_ch_)));
            enter_rx_mode();
            txt_sel1.set(blk != radio::ghost::Block::None ? tx_block_text(blk) : "TX BLOCKED: [SAFE]");
            txt_sel1.set_style(ui::Theme::getInstance()->fg_red);
            tx_block_hold_s_ = 3;
            return;
        }
    } else {
        if (tx_block_hold_s_ > 0) {
            tx_block_hold_s_--;
        }
        for (auto& d : devices_) {
            if (!d.used) continue;
            d.age++;
            if (d.age > 90) d.used = false;
        }
        if (ch_mode_ == 0) {
            if (++hop_div_ >= 2) {
                hop_div_ = 0;
                cur_ch_ = (cur_ch_ == 37) ? 38 : (cur_ch_ == 38 ? 39 : 37);
                receiver_model.set_target_frequency(ch_to_freq(cur_ch_));
                baseband::set_btlerx(cur_ch_);
            }
        }
    }
    update_readouts();
}

void BleRadarView::cycle_channel_mode() {
    ch_mode_ = static_cast<uint8_t>((ch_mode_ + 1) & 3u);
    static constexpr const char* kChBtns[4] = {"CH:AU", "CH:37", "CH:38", "CH:39"};
    static constexpr const char* kChHdr[4] = {"AUTO", "CH37", "CH38", "CH39"};
    btn_ch.set_text(kChBtns[ch_mode_]);
    txt_ch.set(kChHdr[ch_mode_]);

    if (ch_mode_ == 1) cur_ch_ = 37;
    else if (ch_mode_ == 2) cur_ch_ = 38;
    else if (ch_mode_ == 3) cur_ch_ = 39;

    if (!tx_beacon_) {
        receiver_model.set_target_frequency(ch_to_freq(cur_ch_));
        baseband::set_btlerx(cur_ch_);
    }
}

void BleRadarView::select_next(int32_t delta) {
    for (size_t step = 1; step <= MAX_BLE_DEV; ++step) {
        int32_t cand = (static_cast<int32_t>(selected_) + delta * static_cast<int32_t>(step)) % static_cast<int32_t>(MAX_BLE_DEV);
        if (cand < 0) cand += static_cast<int32_t>(MAX_BLE_DEV);
        if (devices_[cand].used) {
            selected_ = static_cast<size_t>(cand);
            break;
        }
    }
    scope.set_state(&devices_, selected_, sweep_idx_, tx_beacon_, cur_ch_);
    update_readouts();
}

void BleRadarView::clear_devices() {
    for (auto& d : devices_) d.used = false;
    selected_ = 0;
    rx_pkts_ = 0;
    scope.set_state(&devices_, selected_, sweep_idx_, tx_beacon_, cur_ch_);
    update_readouts();
}

void BleRadarView::update_readouts() {
    if (tx_beacon_) {
        txt_sel1.set("LAB BEACON TX: M1DKN1GHT");
        txt_sel2.set("MAC: DE:AD:BE:EF:13:37 | CH:" + to_string_dec_uint(cur_ch_));
        txt_stat.set("TX PKTS: " + to_string_dec_uint(tx_pkts_) + " (TAP STOPTX)");
        return;
    }

    size_t count = 0;
    size_t trackers = 0;
    for (const auto& d : devices_) {
        if (!d.used) continue;
        count++;
        if (d.vendor == BleVendor::AIRTAG || d.vendor == BleVendor::TILE) trackers++;
    }

    txt_stat.set("DEV:" + to_string_dec_uint(count, 2, '0') +
                 " TAG:" + to_string_dec_uint(trackers, 2, '0') +
                 " PKT:" + to_string_dec_uint(rx_pkts_));

    const auto& sel = devices_[selected_];
    if (!sel.used) {
        if (tx_block_hold_s_ == 0) {
            txt_sel1.set_style(ui::Theme::getInstance()->fg_cyan);
            txt_sel1.set("SCANNING BLE CH 37/38/39...");
        }
        txt_sel2.set("MAC: --:--:--:--:--:-- | -- dB");
        return;
    }

    std::string nm = (sel.name[0] != '\0') ? std::string(sel.name) : std::string(sel.vendor_tag());
    if (tx_block_hold_s_ == 0) {
        txt_sel1.set_style(ui::Theme::getInstance()->fg_cyan);
        txt_sel1.set("[" + std::string(sel.vendor_tag()) + "] " + nm + " H:" + to_string_dec_uint(sel.hits));
    }
    txt_sel2.set(sel.mac_str() + " " + to_string_dec_int(sel.rssi) + "dB C" + to_string_dec_uint(sel.channel));
}

}  // namespace ui::external_app::ble_radar
