/*
 * M1DKN1GHT IoT Ops - Real Sub-GHz Protocol Decoder + BLE Smart/Tracker Scanner + OOK Replay
 * Compact Thumb-1 implementation sized to fit alongside 29.7 KB PSGD baseband in 40 KiB m4_code.
 */
#include "ui_iot_ops.hpp"
#include "ui_subghzd.hpp"

#include "baseband_api.hpp"
#include "file.hpp"
#include "file_path.hpp"
#include "portapack.hpp"
#include "radio.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <cstring>

using namespace portapack;

namespace ui::external_app::iot_ops {

struct SubgBand {
    const char* label;
    int64_t freq_hz;
};

static constexpr SubgBand kSubgBands[8] = {
    {"303.8M Fan   ", 303875000LL},
    {"315.0M Gate  ", 315000000LL},
    {"318.0M Linear", 318000000LL},
    {"345.0M Alarm ", 345000000LL},
    {"390.0M Garage", 390000000LL},
    {"418.0M Blinds", 418000000LL},
    {"433.9M Smart ", 433920000LL},
    {"915.0M ISM   ", 915000000LL},
};

static constexpr uint8_t kBleAdvCh[3] = {37, 38, 39};
static constexpr int64_t kBleAdvFreq[3] = {2402000000LL, 2426000000LL, 2480000000LL};

const char* IotDeviceTableWidget::subg_proto_name(uint8_t id) {
    return SubGhzDView::getSensorTypeName(static_cast<FPROTO_SUBGHZD_SENSOR>(id));
}

static char* put_str(char* p, const char* s, size_t max_n) {
    while (*s && max_n--) *p++ = *s++;
    return p;
}

static char* put_hex(char* p, uint64_t v, int nib) {
    static constexpr char kH[] = "0123456789ABCDEF";
    for (int i = nib - 1; i >= 0; --i) *p++ = kH[(v >> (i * 4)) & 0xFu];
    return p;
}

static char* put_uint(char* p, uint32_t v, int min_w) {
    char tmp[10];
    int n = 0;
    do {
        tmp[n++] = static_cast<char>('0' + (v % 10u));
        v /= 10u;
    } while (v && n < 10);
    while (n < min_w) tmp[n++] = ' ';
    while (n--) *p++ = tmp[n];
    return p;
}

static char* put_mac(char* p, const uint8_t m[6]) {
    for (int i = 0; i < 6; ++i) {
        if (i == 3) *p++ = ':';
        p = put_hex(p, m[i], 2);
    }
    return p;
}

static void classify_ble_ad(const uint8_t* data, uint8_t len, char out_tag[10], char out_name[13]) {
    std::strcpy(out_tag, "BLE DEV");
    out_name[0] = '\0';
    size_t i = 0;
    while (i + 1 < len) {
        uint8_t flen = data[i];
        if (flen == 0 || i + 1 + flen > len) break;
        uint8_t ftype = data[i + 1];
        const uint8_t* fv = &data[i + 2];
        uint8_t vl = static_cast<uint8_t>(flen - 1);
        if ((ftype == 0x08 || ftype == 0x09) && vl > 0) {
            size_t cp = vl < 12 ? vl : 12;
            for (size_t k = 0; k < cp; ++k) out_name[k] = (fv[k] >= 32 && fv[k] <= 126) ? static_cast<char>(fv[k]) : '.';
            out_name[cp] = '\0';
        } else if (ftype == 0xFF && vl >= 2) {
            uint16_t cid = static_cast<uint16_t>(fv[0]) | (static_cast<uint16_t>(fv[1]) << 8);
            const char* tg = nullptr;
            if (cid == 0x004C) tg = (vl >= 3 && fv[2] == 0x12) ? "AIRTAG!" : "APPLE";
            else if (cid == 0x0075) tg = "SAMSUNG";
            else if (cid == 0x00E0) tg = "GOOGLE";
            else if (cid == 0x0171) tg = "AMAZON";
            else if (cid == 0x038F) tg = "XIAOMI";
            else if (cid == 0x0969) tg = "SWBOT";
            else if (cid == 0x0310) tg = "WYZE";
            if (tg) std::strcpy(out_tag, tg);
        } else if ((ftype == 0x02 || ftype == 0x03 || ftype == 0x16) && vl >= 2) {
            uint16_t u = static_cast<uint16_t>(fv[0]) | (static_cast<uint16_t>(fv[1]) << 8);
            if (u == 0xFEED || u == 0xFEEC) std::strcpy(out_tag, "TILE!");
            else if (u == 0xFD5A) std::strcpy(out_tag, "SMRTTAG!");
            else if (u == 0xFEAA || u == 0xFD44) std::strcpy(out_tag, "FINDMY!");
            else if (u == 0xFE0F) std::strcpy(out_tag, "HUE/LGT");
        }
        i += 1 + flen;
    }
}

void IotDeviceTableWidget::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{10, 10, 12};
    const ui::Color gold{92, 212, 255};
    const ui::Color amber{232, 128, 0};
    const ui::Color dim{108, 146, 204};
    const ui::Color bright{236, 244, 255};
    const ui::Color red{255, 58, 48};
    const ui::Color green{0, 224, 128};
    const ui::Color cyan{80, 224, 255};
    const ui::Color sel_bg{16, 42, 94};
    const ui::Color card_bg{10, 16, 30};
    char buf[46];

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle({r.left() + 2, r.top() + 1, r.width() - 4, r.height() - 2}, amber);

    const ui::Color hbg = tx_busy_ ? ui::Color(92, 22, 10) : ui::Color(10, 24, 54);
    painter.fill_rectangle({r.left() + 3, r.top() + 2, r.width() - 6, 16}, hbg);
    char* p = buf;
    if (tx_busy_) {
        p = put_str(p, "M1DKN1GHT IoT // REPLAYING OOK...", 38);
    } else if (mode_ == IotMode::SUBGHZ) {
        p = put_str(p, "REMOTES FOUND:", 24);
        p = put_uint(p, subg_cnt_, 1);
        p = put_str(p, " RX:", 4);
        p = put_uint(p, rx_total_, 1);
        if (hopping_) p = put_str(p, " HOP", 4);
    } else {
        p = put_str(p, "AIRTAGS/BLE CH", 12);
        p = put_uint(p, ble_ch_, 2);
        p = put_str(p, " | DEV:", 7);
        p = put_uint(p, ble_cnt_, 1);
        p = put_str(p, " RX:", 4);
        p = put_uint(p, rx_total_, 1);
    }
    *p = '\0';
    painter.draw_string({r.left() + 6, r.top() + 6}, ui::font::fixed_5x8, tx_busy_ ? red : gold, hbg, buf);

    painter.fill_rectangle({r.left() + 4, r.top() + 20, r.width() - 8, 11}, ui::Color(22, 19, 14));
    painter.draw_string({r.left() + 7, r.top() + 21}, ui::font::fixed_5x8, dim, ui::Color(22, 19, 14),
                        (mode_ == IotMode::SUBGHZ) ? "PROTO        HEX KEY    BITS HIT"
                                                   : "TYPE     NAME/MAC       DIST HIT");

    const size_t cnt = (mode_ == IotMode::SUBGHZ) ? subg_cnt_ : ble_cnt_;
    if (cnt == 0) {
        painter.draw_string({r.left() + 10, r.top() + 54}, ui::font::fixed_5x8, bright, bg,
                            (mode_ == IotMode::SUBGHZ) ? "WAITING FOR SMART REMOTES..."
                                                       : "SCANNING AIRTAGS & SMART LOCKS..");
        painter.draw_string({r.left() + 10, r.top() + 72}, ui::font::fixed_5x8, gold, bg,
                            "TAP [AUTO] OR [REMOTES]->AIRTAGS");
    } else {
        const size_t rows = 8;
        size_t start = (selected_ >= rows) ? (selected_ - rows + 1) : 0;
        for (size_t row = 0; row < rows && (start + row) < cnt; ++row) {
            const size_t idx = start + row;
            const bool sel = (idx == selected_);
            const int16_t ry = static_cast<int16_t>(r.top() + 33 + row * 13);
            const ui::Color rbg = sel ? sel_bg : bg;
            if (sel) painter.fill_rectangle({r.left() + 4, ry - 1, r.width() - 8, 12}, sel_bg);
            p = buf;
            if (mode_ == IotMode::SUBGHZ && subg_) {
                const auto& d = (*subg_)[idx];
                const char* pn = subg_proto_name(d.proto_id);
                size_t k = 0;
                while (pn[k] && k < 11) *p++ = pn[k++];
                while (k++ < 12) *p++ = ' ';
                p = put_hex(p, d.code, 10);
                *p++ = ' ';
                p = put_uint(p, d.bits, 2);
                *p++ = 'b';
                *p++ = ' ';
                p = put_uint(p, d.hits, 3);
                *p = '\0';
                painter.draw_string({r.left() + 6, ry}, ui::font::fixed_5x8, sel ? gold : bright, rbg, buf);
            } else if (ble_) {
                const auto& b = (*ble_)[idx];
                size_t k = 0;
                while (b.tag[k] && k < 8) *p++ = b.tag[k++];
                while (k++ < 9) *p++ = ' ';
                if (b.name[0]) {
                    size_t n = 0;
                    while (b.name[n] && n < 13) *p++ = b.name[n++];
                    while (n++ < 14) *p++ = ' ';
                } else {
                    p = put_mac(p, b.mac);
                    *p++ = ' ';
                }
                p = put_str(p, (b.rssi >= -54) ? "CLOS" : ((b.rssi >= -72) ? "ROOM" : "FAR "), 4);
                *p++ = ' ';
                p = put_uint(p, b.hits, 3);
                *p = '\0';
                const bool trk = (std::strchr(b.tag, '!') != nullptr);
                painter.draw_string({r.left() + 6, ry}, ui::font::fixed_5x8, trk ? red : (sel ? gold : cyan), rbg, buf);
            }
        }
    }

    const ui::Rect card{r.left() + 5, r.top() + 140, r.width() - 10, 56};
    painter.fill_rectangle(card, card_bg);
    painter.draw_rectangle(card, ui::Color(24, 62, 136));
    if (mode_ == IotMode::SUBGHZ && subg_ && selected_ < subg_cnt_) {
        const auto& d = (*subg_)[selected_];
        p = put_str(buf, "SEL:", 4);
        p = put_str(p, subg_proto_name(d.proto_id), 14);
        p = put_str(p, " (", 2);
        p = put_uint(p, d.bits, 1);
        p = put_str(p, "b) ", 3);
        p = put_uint(p, static_cast<uint32_t>(d.freq_hz / 1000000LL), 3);
        *p++ = 'M'; *p = '\0';
        painter.draw_string({card.left() + 5, card.top() + 5}, ui::font::fixed_5x8, gold, card_bg, buf);

        p = put_str(buf, "KEY: 0x", 7);
        p = put_hex(p, d.code, 16);
        *p = '\0';
        painter.draw_string({card.left() + 5, card.top() + 20}, ui::font::fixed_5x8, green, card_bg, buf);
        painter.draw_string({card.left() + 5, card.top() + 36}, ui::font::fixed_5x8, dim, card_bg,
                            (d.bits <= 28) ? "FIXED CODE (Simple) | [SAVE]" : "ROLLING CODE (Encrypted)");
    } else if (mode_ == IotMode::BLE && ble_ && selected_ < ble_cnt_) {
        const auto& b = (*ble_)[selected_];
        p = put_str(buf, "SEL:", 4);
        p = put_str(p, b.tag, 9);
        p = put_str(p, " RSSI:-", 7);
        p = put_uint(p, static_cast<uint32_t>(b.rssi < 0 ? -b.rssi : 0), 2);
        p = put_str(p, "dB", 2); *p = '\0';
        painter.draw_string({card.left() + 5, card.top() + 5}, ui::font::fixed_5x8, gold, card_bg, buf);

        p = put_str(buf, "MAC:", 4);
        p = put_mac(p, b.mac);
        *p++ = ' ';
        p = put_str(p, b.name, 12); *p = '\0';
        painter.draw_string({card.left() + 5, card.top() + 20}, ui::font::fixed_5x8, cyan, card_bg, buf);
        painter.draw_string({card.left() + 5, card.top() + 36}, ui::font::fixed_5x8, dim, card_bg,
                            "TAP [SAVE] -> /LOGS/IOT_BLE.CSV");
    } else {
        painter.draw_string({card.left() + 5, card.top() + 8}, ui::font::fixed_5x8, dim, card_bg,
                            "INSPECTOR: NO DEVICE CAPTURED YET");
        painter.draw_string({card.left() + 5, card.top() + 24}, ui::font::fixed_5x8, bright, card_bg,
                            "WHEEL OR [NEXT] TO SELECT CODES");
        painter.draw_string({card.left() + 5, card.top() + 38}, ui::font::fixed_5x8, dim, card_bg,
                            "TAP [REMOTES] TO CHECK AIRTAGS!");
    }

    const bool armed = (radio::tx_block_reason(cur_freq_) == radio::ghost::Block::None);
    painter.draw_string({r.left() + 6, r.top() + 202}, ui::font::fixed_5x8, armed ? red : green, bg,
                        armed ? "INTERLOCK: [ARMED] OOK REPLAY UNLOCKED"
                              : "INTERLOCK: [SAFE] - PASSIVE RX DECODE");
    painter.draw_string({r.left() + 6, r.top() + 215}, ui::font::fixed_5x8,
                        status_err_ ? red : gold, bg, status_msg_);
}

IotOpsView::IotOpsView(ui::NavigationView& nav)
    : nav_{nav} {
    OptionsField::options_t opts;
    opts.reserve(kNumSubgBands);
    for (size_t i = 0; i < kNumSubgBands; ++i) {
        opts.push_back({kSubgBands[i].label, static_cast<int32_t>(i)});
    }
    field_band.set_options(std::move(opts));
    field_band.set_selected_index(band_idx_, false);

    add_children({
        &field_band, &field_lna, &field_vga, &rssi,
        &field_freq, &btn_mode, &btn_hop,
        &btn_replay, &btn_save, &btn_next, &btn_clr,
        &table,
    });

    field_band.on_change = [this](size_t idx, int32_t) {
        if (mode_ != IotMode::SUBGHZ) {
            mode_ = IotMode::SUBGHZ;
            btn_mode.set_text("REMOTES");
            start_subghz_rx();
        }
        hopping_ = false;
        btn_hop.set_text("AUTO");
        select_band(idx);
    };

    btn_mode.on_select = [this](ui::Button&) {
        if (tx_busy_) return;
        selected_ = 0;
        if (mode_ == IotMode::SUBGHZ) {
            mode_ = IotMode::BLE;
            btn_mode.set_text("AIRTAGS");
            status_err_ = false;
            status_str_ = "SCANNING AIRTAGS & SMART DEVICES";
            start_ble_rx();
        } else {
            mode_ = IotMode::SUBGHZ;
            btn_mode.set_text("REMOTES");
            status_err_ = false;
            status_str_ = "LISTENING FOR SMART REMOTES";
            start_subghz_rx();
            select_band(band_idx_);
        }
        refresh_hud();
    };

    btn_hop.on_select = [this](ui::Button&) {
        if (tx_busy_) return;
        hopping_ = !hopping_;
        hop_ticks_ = 0;
        btn_hop.set_text(hopping_ ? "STOP" : "HOP");
        status_err_ = false;
        status_str_ = hopping_ ? "AUTO-HOPPING ACTIVE" : "AUTO-HOP PAUSED";
        refresh_hud();
    };

    btn_replay.on_select = [this](ui::Button&) { replay_selected(); };
    btn_save.on_select = [this](ui::Button&) { save_selected(); };
    btn_next.on_select = [this](ui::Button&) {
        const size_t cnt = (mode_ == IotMode::SUBGHZ) ? subg_cnt_ : ble_cnt_;
        if (cnt > 0) { selected_ = (selected_ + 1) % cnt; refresh_hud(); }
    };
    btn_clr.on_select = [this](ui::Button&) {
        subg_devs_.fill(SubgDevice{}); subg_cnt_ = 0;
        ble_devs_.fill(BleSmartDev{}); ble_cnt_ = 0;
        selected_ = 0; rx_total_ = 0; status_err_ = false;
        status_str_ = "DEVICE TABLE CLEARED";
        refresh_hud();
    };

    start_subghz_rx();
    select_band(band_idx_);
}

IotOpsView::~IotOpsView() {
    if (tx_busy_) {
        baseband::kill_ook();
        stop_ook_file_tx();
        tx_busy_ = false;
    }
    receiver_model.disable();
    baseband::shutdown();
}

void IotOpsView::focus() { field_band.focus(); }

bool IotOpsView::on_encoder(const ui::EncoderEvent delta) {
    const size_t cnt = (mode_ == IotMode::SUBGHZ) ? subg_cnt_ : ble_cnt_;
    if (cnt == 0) return false;
    int32_t nxt = static_cast<int32_t>(selected_) + (delta > 0 ? 1 : -1);
    if (nxt < 0) nxt = static_cast<int32_t>(cnt - 1);
    if (nxt >= static_cast<int32_t>(cnt)) nxt = 0;
    selected_ = static_cast<size_t>(nxt);
    refresh_hud();
    return true;
}

void IotOpsView::start_subghz_rx() {
    receiver_model.disable();
    baseband::shutdown();
    baseband::run_image(portapack::spi_flash::image_tag_subghzd);
    receiver_model.set_sampling_rate(4000000);
    receiver_model.set_baseband_bandwidth(1750000);
    receiver_model.enable();
    baseband::set_subghzd_config(0, receiver_model.sampling_rate());
}

void IotOpsView::start_ble_rx() {
    receiver_model.disable();
    baseband::shutdown();
    baseband::run_image(portapack::spi_flash::image_tag_btle_rx);
    receiver_model.set_sampling_rate(4000000);
    receiver_model.set_baseband_bandwidth(1750000);
    receiver_model.set_target_frequency(kBleAdvFreq[ble_ch_idx_]);
    field_freq.set_value(kBleAdvFreq[ble_ch_idx_]);
    receiver_model.enable();
    baseband::set_btlerx(kBleAdvCh[ble_ch_idx_]);
}

void IotOpsView::select_band(size_t idx) {
    if (idx >= kNumSubgBands) idx = 0;
    band_idx_ = idx;
    field_band.set_selected_index(idx, false);
    const auto f = kSubgBands[idx].freq_hz;
    field_freq.set_value(f);
    receiver_model.set_target_frequency(f);
    refresh_hud();
}

void IotOpsView::on_subgd(const SubGhzDDataMessage* msg) {
    if (!msg || mode_ != IotMode::SUBGHZ || tx_busy_) return;
    rx_total_++;
    const int64_t f = kSubgBands[band_idx_].freq_hz;
    for (size_t i = 0; i < subg_cnt_; ++i) {
        if (subg_devs_[i].proto_id == msg->sensorType && subg_devs_[i].code == msg->data) {
            if (subg_devs_[i].hits < 9999) subg_devs_[i].hits++;
            subg_devs_[i].freq_hz = f;
            refresh_hud();
            return;
        }
    }
    size_t slot = (subg_cnt_ < MAX_SUBG_DEV) ? subg_cnt_++ : (rx_total_ % MAX_SUBG_DEV);
    subg_devs_[slot] = SubgDevice{true, msg->sensorType, msg->bits, msg->data, f, 1};
    selected_ = slot;
    status_err_ = false;
    status_str_ = IotDeviceTableWidget::subg_proto_name(msg->sensorType);
    refresh_hud();
}

void IotOpsView::on_ble(const BlePacketData* pkt) {
    if (!pkt || mode_ != IotMode::BLE || tx_busy_) return;
    rx_total_++;
    int cal = static_cast<int>(pkt->max_dB) - 62;
    if (cal < -98) cal = -98;
    if (cal > -28) cal = -28;
    const int16_t db = static_cast<int16_t>(cal);
    for (size_t i = 0; i < ble_cnt_; ++i) {
        if (std::memcmp(ble_devs_[i].mac, pkt->macAddress, 6) == 0) {
            ble_devs_[i].rssi = static_cast<int16_t>((ble_devs_[i].rssi * 3 + db) / 4);
            if (ble_devs_[i].hits < 9999) ble_devs_[i].hits++;
            if (!ble_devs_[i].name[0]) classify_ble_ad(pkt->data, pkt->dataLen, ble_devs_[i].tag, ble_devs_[i].name);
            refresh_hud();
            return;
        }
    }
    size_t slot = (ble_cnt_ < MAX_BLE_DEV) ? ble_cnt_++ : (rx_total_ % MAX_BLE_DEV);
    BleSmartDev d{};
    d.used = true;
    std::memcpy(d.mac, pkt->macAddress, 6);
    d.rssi = db;
    d.hits = 1;
    classify_ble_ad(pkt->data, pkt->dataLen, d.tag, d.name);
    ble_devs_[slot] = d;
    if (ble_cnt_ == 1) selected_ = 0;
    refresh_hud();
}

void IotOpsView::replay_selected() {
    if (tx_busy_) return;
    if (mode_ != IotMode::SUBGHZ) {
        status_err_ = true; status_str_ = "SWITCH TO SUB-GHZ TO REPLAY"; refresh_hud(); return;
    }
    int64_t target_freq = kSubgBands[band_idx_].freq_hz;
    uint32_t word = 0x555513u;
    uint8_t nbits = 24;
    if (selected_ < subg_cnt_ && subg_devs_[selected_].used) {
        target_freq = subg_devs_[selected_].freq_hz;
        word = static_cast<uint32_t>(subg_devs_[selected_].code & 0xFFFFFFFFu);
        nbits = (subg_devs_[selected_].bits > 0 && subg_devs_[selected_].bits <= 32)
                    ? static_cast<uint8_t>(subg_devs_[selected_].bits) : 24;
    }
    if (radio::tx_block_reason(target_freq) != radio::ghost::Block::None) {
        status_err_ = true; status_str_ = "TX BLOCKED: [SAFE] RX ONLY"; refresh_hud(); return;
    }
    hopping_ = false; btn_hop.set_text("AUTO");
    receiver_model.disable();
    baseband::shutdown();
    baseband::run_image(portapack::spi_flash::image_tag_ook);

    ook_data_.frequency = target_freq;
    ook_data_.sample_rate = 2280000U;
    ook_data_.symbol_rate = 2857;
    ook_data_.repeat = 6;
    ook_data_.pause_symbol_duration = 32;
    ook_data_.payload.clear();
    ook_data_.payload.reserve(static_cast<size_t>(nbits) * 4u);
    for (int bit = static_cast<int>(nbits) - 1; bit >= 0; --bit) {
        const bool one = ((word >> bit) & 1u) != 0;
        ook_data_.payload.push_back('1');
        ook_data_.payload.push_back(one ? '1' : '0');
        ook_data_.payload.push_back(one ? '1' : '0');
        ook_data_.payload.push_back('0');
    }
    tx_busy_ = true;
    start_ook_file_tx(ook_data_);
    if (!radio::tx_active()) {
        baseband::kill_ook(); stop_ook_file_tx(); tx_busy_ = false;
        status_err_ = true; status_str_ = "TX BLOCKED BY INTERLOCK";
        start_subghz_rx(); select_band(band_idx_);
        return;
    }
    status_err_ = false; status_str_ = "REPLAYING OOK CODE...";
    refresh_hud();
}

void IotOpsView::finish_tx_return_rx() {
    if (!tx_busy_) return;
    baseband::kill_ook(); stop_ook_file_tx(); tx_busy_ = false;
    status_err_ = false; status_str_ = "REPLAY DONE -> RX RESUMED";
    start_subghz_rx(); select_band(band_idx_);
}

void IotOpsView::save_selected() {
    char out[220];
    char* p = out;
    if (mode_ == IotMode::SUBGHZ) {
        if (selected_ >= subg_cnt_) { status_err_ = true; status_str_ = "NO DEVICE TO SAVE"; refresh_hud(); return; }
        const auto& d = subg_devs_[selected_];
        ensure_directory(u"SUBGHZ");
        auto path = next_filename_matching_pattern(std::filesystem::path(u"SUBGHZ") / u"IOT_????.SUB");
        File f{};
        if (!f.create(path).is_valid()) {
            p = put_str(p, "Filetype: Flipper SubGhz Key File\nVersion: 1\nFrequency: ", 64);
            p = put_uint(p, static_cast<uint32_t>(d.freq_hz), 1);
            p = put_str(p, "\nPreset: FuriHalSubGhzPresetOok650Async\nProtocol: ", 64);
            p = put_str(p, IotDeviceTableWidget::subg_proto_name(d.proto_id), 24);
            p = put_str(p, "\nBit: ", 6);
            p = put_uint(p, d.bits, 1);
            p = put_str(p, "\nKey: ", 6);
            p = put_hex(p, d.code, 16);
            *p++ = '\n';
            f.write(out, static_cast<size_t>(p - out));
            status_err_ = false; status_str_ = "SAVED -> /SUBGHZ/IOT_*.SUB";
        } else { status_err_ = true; status_str_ = "SD WRITE FAILED"; }
    } else {
        if (selected_ >= ble_cnt_) { status_err_ = true; status_str_ = "NO BLE DEV TO SAVE"; refresh_hud(); return; }
        const auto& b = ble_devs_[selected_];
        ensure_directory(u"LOGS");
        File f{};
        if (!f.append(u"LOGS/IOT_BLE.CSV").is_valid()) {
            p = put_str(p, b.tag, 10); *p++ = ',';
            p = put_mac(p, b.mac); *p++ = ',';
            p = put_str(p, b.name, 12); *p++ = '\r'; *p++ = '\n';
            f.write(out, static_cast<size_t>(p - out));
            status_err_ = false; status_str_ = "SAVED -> /LOGS/IOT_BLE.CSV";
        } else { status_err_ = true; status_str_ = "SD WRITE FAILED"; }
    }
    refresh_hud();
}

void IotOpsView::on_frame_tick() {
    if (tx_busy_ || !hopping_) return;
    if (++hop_ticks_ >= 45) {
        hop_ticks_ = 0;
        if (mode_ == IotMode::SUBGHZ) select_band((band_idx_ + 1) % kNumSubgBands);
        else {
            ble_ch_idx_ = (ble_ch_idx_ + 1) % 3;
            receiver_model.set_target_frequency(kBleAdvFreq[ble_ch_idx_]);
            field_freq.set_value(kBleAdvFreq[ble_ch_idx_]);
            baseband::set_btlerx(kBleAdvCh[ble_ch_idx_]);
            refresh_hud();
        }
    }
}

void IotOpsView::refresh_hud() {
    table.set_state(mode_, &subg_devs_, subg_cnt_, &ble_devs_, ble_cnt_,
                    selected_, hopping_, tx_busy_, rx_total_,
                    (mode_ == IotMode::SUBGHZ) ? kSubgBands[band_idx_].freq_hz : kBleAdvFreq[ble_ch_idx_],
                    kBleAdvCh[ble_ch_idx_], status_str_, status_err_);
}

}  // namespace ui::external_app::iot_ops
