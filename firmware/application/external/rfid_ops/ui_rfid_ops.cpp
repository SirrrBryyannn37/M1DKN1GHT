/*
 * HORNET-1 RFID Ops - Oscilloscope Field Analyzer, Wiegand/EM4100/NFC Card Calculator & Lab ISM TX
 */
#include "ui_rfid_ops.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "file.hpp"
#include "portapack.hpp"
#include "radio.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

using namespace portapack;

namespace ui::external_app::rfid_ops {

static constexpr RfidBand kRfidBands[12] = {
    {"13.56M NFC Rdr", "ISO14443A/B MIFARE/NTAG/15693", 13560000LL,  true},
    {"14.41M NFC+Sub", "ISO14443 +848k TAG SUBCARRIER", 14408000LL,  false},
    {"12.71M NFC-Sub", "ISO14443 -848k TAG SUBCARRIER", 12712000LL,  false},
    {"903.2M UHF C1 ", "US FCC EPC GEN2 ISO18000-6C  ", 903250000LL, true},
    {"909.2M UHF C2 ", "US FCC EPC GEN2 PORTAL HOP   ", 909250000LL, true},
    {"915.2M UHF Mid", "US FCC EPC GEN2 INVENTORY    ", 915250000LL, true},
    {"921.2M UHF C4 ", "US FCC EPC GEN2 ASSET GATE   ", 921250000LL, true},
    {"926.7M UHF C5 ", "US FCC EPC GEN2 HIGH HOP     ", 926750000LL, true},
    {"915.7M E-ZPass", "US IAG E-ZPASS / TDM TOLL    ", 915750000LL, false},
    {"912.7M SeGoTol", "US SEGO/SUNPASS/FASTRAK TOLL ", 912750000LL, false},
    {"866.3M EU UHF ", "ETSI EU 865-868M GEN2 RFID   ", 866300000LL, false},
    {"1.125M LF Harm", "125kHz HID/EM4100 9TH HARMNC ", 1125000LL,   false},
};

static std::string hex_n(uint32_t v, uint8_t n) {
    static constexpr char kH[] = "0123456789ABCDEF";
    std::string s;
    s.reserve(n);
    for (int i = n - 1; i >= 0; --i) s.push_back(kH[(v >> (i * 4)) & 0xFu]);
    return s;
}

static uint8_t popcnt16(uint16_t v) {
    uint8_t c = 0;
    while (v) { c += (v & 1u); v >>= 1; }
    return c;
}

static uint32_t encode_hid26(uint8_t fc, uint16_t cn, uint8_t& ep, uint8_t& op) {
    uint32_t payload = (static_cast<uint32_t>(fc) << 16) | static_cast<uint32_t>(cn);
    uint16_t hi12 = static_cast<uint16_t>((payload >> 12) & 0xFFFu);
    uint16_t lo12 = static_cast<uint16_t>(payload & 0xFFFu);
    ep = popcnt16(hi12) & 1u;         // even parity over upper 12 bits
    op = (popcnt16(lo12) & 1u) ^ 1u;  // odd parity over lower 12 bits
    return (static_cast<uint32_t>(ep) << 25) | (payload << 1) | static_cast<uint32_t>(op);
}

void RfidCanvasWidget::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{10, 10, 12};
    const ui::Color gold{255, 192, 0};
    const ui::Color amber{232, 128, 0};
    const ui::Color dim{128, 112, 72};
    const ui::Color bright{244, 238, 220};
    const ui::Color red{255, 58, 48};
    const ui::Color green{0, 224, 128};
    const ui::Color cyan{80, 224, 255};

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle({r.left() + 2, r.top() + 1, r.width() - 4, r.height() - 2}, amber);

    // Header Bar
    const ui::Color hbg = (tab_ == RfidTab::SCOPE && field_hot_) ? ui::Color(92, 18, 12) : ui::Color(36, 28, 12);
    painter.fill_rectangle({r.left() + 3, r.top() + 2, r.width() - 6, 16}, hbg);
    const char* htxt =
        (tab_ == RfidTab::CARD)  ? "HORNET-1 RFID // CARD CALCULATOR"
        : (tab_ == RfidTab::LABTX) ? "HORNET-1 RFID // LAB ISM TX DECK"
        : field_hot_               ? "!! RFID READER / TAG DETECTED !!"
        : sweeping_                ? "HORNET-1 RFID // 12-BAND SWEEP  "
                                   : "HORNET-1 RFID // LIVE RF SCOPE  ";
    painter.draw_string({r.left() + 6, r.top() + 6}, ui::font::fixed_5x8,
                        (tab_ == RfidTab::SCOPE && field_hot_) ? red : gold, hbg, htxt);

    // -----------------------------------------------------------------------
    // TAB 2: INTERACTIVE CARD CALCULATOR (WIEGAND 26b / EM4100 / ISO14443A NFC)
    // -----------------------------------------------------------------------
    if (tab_ == RfidTab::CARD) {
        const char* cname = (ctype_ == CardType::HID26)   ? "HID PROX 26-BIT (H10301)"
                            : (ctype_ == CardType::EM4100) ? "EM4100 / EM4102 (125 kHz)"
                                                           : "ISO 14443A NFC UID (4-BYTE)";
        painter.draw_string({r.left() + 8, r.top() + 24}, ui::font::fixed_5x8,
                            (edit_field_ == 0) ? gold : cyan, bg,
                            std::string(edit_field_ == 0 ? "> TYPE: " : "  TYPE: ") + cname);

        if (ctype_ == CardType::HID26) {
            uint8_t ep = 0, op = 0;
            uint32_t w26 = encode_hid26(fc_, cn_, ep, op);
            uint32_t full37 = 0x2004000000ULL ? ((1u << 26) | w26) : w26;

            std::string l_fc = std::string(edit_field_ == 1 ? "> " : "  ") +
                               "FACILITY CODE (FC): " + to_string_dec_uint(fc_, 3) +
                               " (0x" + hex_n(fc_, 2) + ")";
            std::string l_cn = std::string(edit_field_ == 2 ? "> " : "  ") +
                               "CARD NUMBER   (ID): " + to_string_dec_uint(cn_, 5) +
                               " (0x" + hex_n(cn_, 4) + ")";
            painter.draw_string({r.left() + 8, r.top() + 40}, ui::font::fixed_5x8,
                                (edit_field_ == 1) ? gold : bright, bg, l_fc);
            painter.draw_string({r.left() + 8, r.top() + 54}, ui::font::fixed_5x8,
                                (edit_field_ == 2) ? gold : bright, bg, l_cn);

            // Bit Frame Card
            const ui::Rect fbox{r.left() + 6, r.top() + 70, r.width() - 12, 118};
            painter.fill_rectangle(fbox, ui::Color(16, 15, 13));
            painter.draw_rectangle(fbox, ui::Color(78, 58, 22));

            std::string bits;
            bits.reserve(29);
            for (int b = 25; b >= 0; --b) {
                bits.push_back(((w26 >> b) & 1u) ? '1' : '0');
                if (b == 25 || b == 17 || b == 1) bits.push_back(' ');
            }
            painter.draw_string({fbox.left() + 5, fbox.top() + 6}, ui::font::fixed_5x8, dim, ui::Color(16, 15, 13),
                                "26-BIT WIEGAND FRAME (E|FC|ID|O):");
            painter.draw_string({fbox.left() + 5, fbox.top() + 20}, ui::font::fixed_5x8, green, ui::Color(16, 15, 13), bits);

            std::string par = "PARITY: EP=" + to_string_dec_uint(ep) +
                              " OP=" + to_string_dec_uint(op) +
                              " | W26: 0x" + hex_n(w26, 7);
            painter.draw_string({fbox.left() + 5, fbox.top() + 38}, ui::font::fixed_5x8, gold, ui::Color(16, 15, 13), par);

            std::string raw = "HID 37b SENTINEL: 0x0" + hex_n(full37, 7);
            painter.draw_string({fbox.left() + 5, fbox.top() + 54}, ui::font::fixed_5x8, bright, ui::Color(16, 15, 13), raw);

            std::string pm3 = "PM3: lf hid clone -w H10301";
            std::string pm3b = "     --fc " + to_string_dec_uint(fc_) + " --cn " + to_string_dec_uint(cn_);
            painter.draw_string({fbox.left() + 5, fbox.top() + 74}, ui::font::fixed_5x8, cyan, ui::Color(16, 15, 13), pm3);
            painter.draw_string({fbox.left() + 5, fbox.top() + 88}, ui::font::fixed_5x8, cyan, ui::Color(16, 15, 13), pm3b);
            painter.draw_string({fbox.left() + 5, fbox.top() + 104}, ui::font::fixed_5x8, dim, ui::Color(16, 15, 13),
                                "TAP [SAVE] -> /RFID/HID_*.RFID");
        } else if (ctype_ == CardType::EM4100) {
            uint8_t b0 = 0x10;
            uint8_t b1 = fc_;
            uint8_t b2 = static_cast<uint8_t>((cn_ >> 8) & 0xFFu);
            uint8_t b3 = static_cast<uint8_t>(cn_ & 0xFFu);
            uint8_t b4 = static_cast<uint8_t>(b0 ^ b1 ^ b2 ^ b3);
            std::string emhex = hex_n(b0, 2) + hex_n(b1, 2) + hex_n(b2, 2) + hex_n(b3, 2) + hex_n(b4, 2);

            painter.draw_string({r.left() + 8, r.top() + 40}, ui::font::fixed_5x8,
                                (edit_field_ == 1) ? gold : bright, bg,
                                std::string(edit_field_ == 1 ? "> " : "  ") + "VER/SITE BYTE: 0x" + hex_n(fc_, 2));
            painter.draw_string({r.left() + 8, r.top() + 54}, ui::font::fixed_5x8,
                                (edit_field_ == 2) ? gold : bright, bg,
                                std::string(edit_field_ == 2 ? "> " : "  ") + "CARD SERIAL  : " + to_string_dec_uint(cn_, 5));

            const ui::Rect fbox{r.left() + 6, r.top() + 70, r.width() - 12, 118};
            painter.fill_rectangle(fbox, ui::Color(16, 15, 13));
            painter.draw_rectangle(fbox, ui::Color(78, 58, 22));
            painter.draw_string({fbox.left() + 5, fbox.top() + 10}, ui::font::fixed_5x8, dim, ui::Color(16, 15, 13),
                                "40-BIT EM4100 ID (MANCHESTER 64b):");
            painter.draw_string({fbox.left() + 5, fbox.top() + 26}, ui::font::fixed_5x8, green, ui::Color(16, 15, 13),
                                "ID: " + emhex);
            painter.draw_string({fbox.left() + 5, fbox.top() + 46}, ui::font::fixed_5x8, gold, ui::Color(16, 15, 13),
                                "HEADER: 9x'1' (0x1FF) + ROW/COL PAR");
            painter.draw_string({fbox.left() + 5, fbox.top() + 68}, ui::font::fixed_5x8, cyan, ui::Color(16, 15, 13),
                                "PM3: lf em 410x clone --id");
            painter.draw_string({fbox.left() + 5, fbox.top() + 82}, ui::font::fixed_5x8, cyan, ui::Color(16, 15, 13),
                                "     " + emhex);
            painter.draw_string({fbox.left() + 5, fbox.top() + 102}, ui::font::fixed_5x8, dim, ui::Color(16, 15, 13),
                                "TAP [SAVE] -> /RFID/EM_*.RFID");
        } else {
            uint8_t u0 = 0x04;
            uint8_t u1 = fc_;
            uint8_t u2 = static_cast<uint8_t>((cn_ >> 8) & 0xFFu);
            uint8_t u3 = static_cast<uint8_t>(cn_ & 0xFFu);
            uint8_t bcc = static_cast<uint8_t>(u0 ^ u1 ^ u2 ^ u3);
            std::string uid_s = hex_n(u0, 2) + " " + hex_n(u1, 2) + " " + hex_n(u2, 2) + " " + hex_n(u3, 2);

            painter.draw_string({r.left() + 8, r.top() + 40}, ui::font::fixed_5x8,
                                (edit_field_ == 1) ? gold : bright, bg,
                                std::string(edit_field_ == 1 ? "> " : "  ") + "UID BYTE 1: 0x" + hex_n(fc_, 2));
            painter.draw_string({r.left() + 8, r.top() + 54}, ui::font::fixed_5x8,
                                (edit_field_ == 2) ? gold : bright, bg,
                                std::string(edit_field_ == 2 ? "> " : "  ") + "UID BYT2-3: 0x" + hex_n(cn_, 4));

            const ui::Rect fbox{r.left() + 6, r.top() + 70, r.width() - 12, 118};
            painter.fill_rectangle(fbox, ui::Color(16, 15, 13));
            painter.draw_rectangle(fbox, ui::Color(78, 58, 22));
            painter.draw_string({fbox.left() + 5, fbox.top() + 10}, ui::font::fixed_5x8, dim, ui::Color(16, 15, 13),
                                "ISO 14443A MIFARE CLASSIC 1K UID:");
            painter.draw_string({fbox.left() + 5, fbox.top() + 26}, ui::font::fixed_5x8, green, ui::Color(16, 15, 13),
                                "UID: " + uid_s + "  BCC: " + hex_n(bcc, 2));
            painter.draw_string({fbox.left() + 5, fbox.top() + 46}, ui::font::fixed_5x8, gold, ui::Color(16, 15, 13),
                                "ATQA: 00 04 | SAK: 08 (MF1K 4B)");
            painter.draw_string({fbox.left() + 5, fbox.top() + 68}, ui::font::fixed_5x8, cyan, ui::Color(16, 15, 13),
                                "PM3: hf mf csetuid -u " + hex_n(u0,2) + hex_n(u1,2) + hex_n(u2,2) + hex_n(u3,2));
            painter.draw_string({fbox.left() + 5, fbox.top() + 84}, ui::font::fixed_5x8, bright, ui::Color(16, 15, 13),
                                "FREQ: 13.560MHz | SUB: +-848kHz");
            painter.draw_string({fbox.left() + 5, fbox.top() + 102}, ui::font::fixed_5x8, dim, ui::Color(16, 15, 13),
                                "TAP [SAVE] -> /RFID/NFC_*.NFC");
        }

        painter.draw_string({r.left() + 8, r.top() + 196}, ui::font::fixed_5x8, dim, bg,
                            "WHEEL: ADJUST VALUE | [FIELD]: NEXT");
        painter.draw_string({r.left() + 8, r.top() + 212}, ui::font::fixed_5x8,
                            status_err_ ? red : gold, bg, status_msg_);
        return;
    }

    // -----------------------------------------------------------------------
    // TAB 1 (SCOPE) & TAB 3 (LABTX): REAL-TIME RF OSCILLOSCOPE + PROTOCOL HUD
    // -----------------------------------------------------------------------
    const auto& b = kRfidBands[band_idx_ < 12 ? band_idx_ : 0];
    painter.draw_string({r.left() + 8, r.top() + 21}, ui::Style{ui::font::fixed_8x16, bg, gold}, b.label);
    std::string pk_s = "PK:" + to_string_dec_int(peak_db_, 3) + "dB";
    painter.draw_string({r.left() + 160, r.top() + 25}, ui::font::fixed_5x8, bright, bg, pk_s);
    painter.draw_string({r.left() + 8, r.top() + 38}, ui::font::fixed_5x8, dim, bg, b.proto);

    // Live 54-Sample Oscilloscope Envelope Waveform Trace (y+50..y+152)
    const ui::Rect sbox{r.left() + 6, r.top() + 50, r.width() - 12, 102};
    painter.fill_rectangle(sbox, ui::Color(14, 13, 12));
    painter.draw_rectangle(sbox, field_hot_ ? red : ui::Color(78, 58, 22));

    // Graticule grid
    for (int16_t g = 1; g < 4; ++g) {
        painter.draw_hline({static_cast<ui::Coord>(sbox.left() + 1), static_cast<ui::Coord>(sbox.top() + (sbox.height() * g) / 4)},
                           sbox.width() - 2, ui::Color(34, 28, 14));
    }
    // Trigger line (-38 dB)
    const int16_t trig_y = static_cast<int16_t>(sbox.bottom() - 2 - (((-38 + 95) * (sbox.height() - 6)) / 90));
    for (int16_t x = sbox.left() + 2; x < sbox.right() - 2; x += 6) {
        painter.fill_rectangle({x, trig_y, 3, 1}, ui::Color(160, 60, 20));
    }

    if (trace_) {
        int16_t prev_x = -1, prev_y = -1;
        for (size_t k = 0; k < SCOPE_LEN; ++k) {
            int32_t v = (*trace_)[(trace_head_ + k) % SCOPE_LEN];
            if (v < -95) v = -95;
            if (v > -5) v = -5;
            int16_t sx = static_cast<int16_t>(sbox.left() + 6 + k * 4);
            int16_t sy = static_cast<int16_t>(sbox.bottom() - 4 - (((v + 95) * (sbox.height() - 8)) / 90));
            ui::Color col = (v > -38) ? red : ((v > -55) ? gold : green);
            if (prev_x >= 0) {
                int16_t y0 = (prev_y < sy) ? prev_y : sy;
                int16_t yh = (prev_y < sy) ? (sy - prev_y) : (prev_y - sy);
                if (yh < 2) yh = 2;
                painter.fill_rectangle({sx, y0, 2, yh}, col);
                painter.fill_rectangle({prev_x, prev_y, 4, 2}, col);
            }
            painter.fill_rectangle({sx, sy, 3, 3}, col);
            prev_x = sx;
            prev_y = sy;
        }
    }

    // Waveform Telemetry Strip (y+156..y+192)
    int32_t delta = live_db_ - floor_db_;
    if (delta < 0) delta = 0;
    std::string m1 = "LIVE:" + to_string_dec_int(live_db_, 3) + "dB  FLR:" +
                     to_string_dec_int(floor_db_, 3) + "dB  SNR:+" + to_string_dec_int(delta, 2) + "dB";
    std::string m2 = "BURSTS:" + to_string_dec_uint(bursts_) +
                     "  AUD:" + (audio_on_ ? "ON " : "OFF") +
                     "  TX:" + to_string_dec_uint(tx_cnt_) +
                     (logging_ ? " [LOG]" : "");
    painter.draw_string({r.left() + 8, r.top() + 157}, ui::font::fixed_5x8, bright, bg, m1);
    painter.draw_string({r.left() + 8, r.top() + 170}, ui::font::fixed_5x8, cyan, bg, m2);

    const bool armed = (radio::tx_block_reason(b.tx_ism_ok ? b.freq_hz : 915250000LL) == radio::ghost::Block::None);
    painter.draw_string({r.left() + 8, r.top() + 185}, ui::font::fixed_5x8, armed ? red : green, bg,
                        (tab_ == RfidTab::LABTX)
                            ? (armed ? "LAB TX READY -> TAP [FIRE] FOR ISM PULSE"
                                     : "INTERLOCK: [SAFE] (ARM FOR LAB ISM TX)")
                            : (armed ? "INTERLOCK: [ARMED] | [TAB] FOR CARD CALC"
                                     : "INTERLOCK: [SAFE]  | [TAB] FOR CARD CALC"));
    painter.draw_string({r.left() + 8, r.top() + 199}, ui::font::fixed_5x8,
                        status_err_ ? red : gold, bg, status_msg_);
    const char* cls = (field_hot_ && band_idx_ == 0) ? "DETECT: 13.56M NFC READER CARRIER!"
                      : (field_hot_ && (band_idx_ == 1 || band_idx_ == 2)) ? "DETECT: ISO14443 TAG SUBCARRIER!"
                      : (field_hot_ && band_idx_ >= 3 && band_idx_ <= 7)   ? "DETECT: UHF GEN2 PORTAL/READER!"
                      : (field_hot_ && (band_idx_ == 8 || band_idx_ == 9)) ? "DETECT: HIGHWAY TOLL GANTRY!"
                      : (field_hot_ && band_idx_ == 11)                    ? "DETECT: 125kHz LF READER FIELD!"
                                                                           : "TAP [TAB]: WIEGAND/EM4100/NFC CALC";
    painter.draw_string({r.left() + 8, r.top() + 214}, ui::font::fixed_5x8,
                        field_hot_ ? red : cyan, bg, cls);
}

RfidOpsView::RfidOpsView(ui::NavigationView& nav)
    : nav_{nav} {
    trace_.fill(-90);

    OptionsField::options_t opts;
    opts.reserve(kNumBands);
    for (size_t i = 0; i < kNumBands; ++i) {
        opts.push_back({kRfidBands[i].label, static_cast<int32_t>(i)});
    }
    field_band.set_options(std::move(opts));
    field_band.set_selected_index(band_idx_, false);

    add_children({
        &field_band,
        &field_lna,
        &field_vga,
        &rssi,
        &field_freq,
        &btn_tab,
        &btn_sweep,
        &btn_audio,
        &btn_act1,
        &btn_act2,
        &btn_act3,
        &btn_act4,
        &canvas,
    });

    field_band.on_change = [this](size_t idx, int32_t) {
        sweeping_ = false;
        btn_sweep.set_text("SWP");
        select_band(idx);
    };


    btn_tab.on_select = [this](ui::Button&) {
        tab_ = static_cast<RfidTab>((static_cast<uint8_t>(tab_) + 1u) % static_cast<uint8_t>(RfidTab::COUNT));
        update_tab_buttons();
        refresh_hud();
    };

    btn_sweep.on_select = [this](ui::Button&) {
        if (tx_busy_) return;
        sweeping_ = !sweeping_;
        sweep_ticks_ = 0;
        btn_sweep.set_text(sweeping_ ? "STOP" : "SWP");
        status_err_ = false;
        status_str_ = sweeping_ ? "SWEEPING 12 RFID/NFC/TOLL BANDS" : "SWEEP PAUSED";
        refresh_hud();
    };

    btn_audio.on_select = [this](ui::Button&) {
        audio_on_ = !audio_on_;
        btn_audio.set_text(audio_on_ ? "AUD*" : "MUTE");
        if (audio_on_) audio::output::unmute();
        else audio::output::mute();
        refresh_hud();
    };

    btn_act1.on_select = [this](ui::Button&) {
        if (tab_ == RfidTab::CARD) {
            edit_field_ = (edit_field_ + 1) % 3;
            status_err_ = false;
            status_str_ = (edit_field_ == 0) ? "WHEEL: CHANGE CARD FORMAT"
                          : (edit_field_ == 1) ? "WHEEL: ADJUST FC / BYTE 1"
                                               : "WHEEL: ADJUST CARD ID";
            refresh_hud();
        } else {
            sweeping_ = false;
            btn_sweep.set_text("SWP");
            select_band(0);
            status_err_ = false;
            status_str_ = "TUNED 13.56MHz NFC READER FIELD";
            refresh_hud();
        }
    };

    btn_act2.on_select = [this](ui::Button&) {
        if (tab_ == RfidTab::CARD) {
            ctype_ = static_cast<CardType>((static_cast<uint8_t>(ctype_) + 1u) % static_cast<uint8_t>(CardType::COUNT));
            status_err_ = false;
            status_str_ = "SWITCHED CARD FORMAT";
            refresh_hud();
        } else if (tab_ == RfidTab::LABTX) {
            fire_lab_tx();
        } else {
            sweeping_ = false;
            btn_sweep.set_text("SWP");
            select_band(5);
            status_err_ = false;
            status_str_ = "TUNED 915.25MHz US UHF GEN2";
            refresh_hud();
        }
    };

    btn_act3.on_select = [this](ui::Button&) { save_card_or_log(); };

    btn_act4.on_select = [this](ui::Button&) {
        if (tab_ == RfidTab::CARD) {
            cn_ = static_cast<uint16_t>((cn_ + 100u) & 0xFFFFu);
            status_err_ = false;
            status_str_ = "CARD ID STEPPED +100";
            refresh_hud();
        } else {
            peak_db_ = -90;
            bursts_ = 0;
            field_hot_ = false;
            trace_.fill(-90);
            status_err_ = false;
            status_str_ = "SCOPE TRACE & BURSTS CLEARED";
            refresh_hud();
        }
    };

    update_tab_buttons();
    start_rx_mode();
    select_band(band_idx_);
}

RfidOpsView::~RfidOpsView() {
    if (tx_busy_) {
        baseband::kill_ook();
        stop_ook_file_tx();
        tx_busy_ = false;
    }
    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();
}

void RfidOpsView::focus() {
    field_band.focus();
}

bool RfidOpsView::on_encoder(const ui::EncoderEvent delta) {
    if (tab_ != RfidTab::CARD) return false;
    int32_t d = (delta > 0) ? 1 : -1;
    if (edit_field_ == 0) {
        int32_t nt = (static_cast<int32_t>(ctype_) + d + 3) % 3;
        ctype_ = static_cast<CardType>(nt);
    } else if (edit_field_ == 1) {
        fc_ = static_cast<uint8_t>((static_cast<int32_t>(fc_) + d + 256) & 0xFF);
    } else {
        cn_ = static_cast<uint16_t>((static_cast<int32_t>(cn_) + d + 65536) & 0xFFFF);
    }
    refresh_hud();
    return true;
}

void RfidOpsView::update_tab_buttons() {
    if (tab_ == RfidTab::SCOPE) {
        btn_tab.set_text("SCOPE");
        btn_act1.set_text("13.56M");
        btn_act2.set_text("UHF915");
        btn_act3.set_text(logging_ ? "LOG*" : "LOG");
        btn_act4.set_text("CLR");
    } else if (tab_ == RfidTab::CARD) {
        btn_tab.set_text("CARD");
        btn_act1.set_text("FIELD");
        btn_act2.set_text("TYPE");
        btn_act3.set_text("SAVE");
        btn_act4.set_text("+100");
    } else {
        btn_tab.set_text("LABTX");
        btn_act1.set_text("13.56M");
        btn_act2.set_text("FIRE!");
        btn_act3.set_text("SAVE");
        btn_act4.set_text("CLR");
    }
}

void RfidOpsView::start_rx_mode() {
    receiver_model.disable();
    baseband::shutdown();
    baseband::run_image(portapack::spi_flash::image_tag_am_audio);
    receiver_model.set_modulation(ReceiverModel::Mode::AMAudio);
    receiver_model.set_hidden_offset(0);
    receiver_model.set_sampling_rate(3072000);
    receiver_model.set_baseband_bandwidth(1750000);
    receiver_model.set_am_configuration(0, AMConfigureMessage::Zoom_waterfall::ZOOM_x_1);
    receiver_model.set_frequency_step(25000);
    receiver_model.enable();
    baseband::set_audio_ddc_frequency(0);
    audio::set_rate(audio::Rate::Hz_24000);
    audio::output::start();
    if (!audio_on_) audio::output::mute();
}

void RfidOpsView::select_band(size_t idx) {
    if (idx >= kNumBands) idx = 0;
    band_idx_ = idx;
    field_band.set_selected_index(idx, false);
    const auto f = kRfidBands[idx].freq_hz;
    field_freq.set_value(f);
    receiver_model.set_target_frequency(f);
    peak_db_ = -90;
    refresh_hud();
}

void RfidOpsView::save_card_or_log() {
    if (tab_ == RfidTab::SCOPE) {
        logging_ = !logging_;
        btn_act3.set_text(logging_ ? "LOG*" : "LOG");
        status_err_ = false;
        status_str_ = logging_ ? "LOGGING -> /LOGS/RFID_OPS.CSV" : "LOGGING STOPPED";
        refresh_hud();
        return;
    }

    ensure_directory(u"RFID");
    File f{};
    if (ctype_ == CardType::HID26) {
        uint8_t ep = 0, op = 0;
        uint32_t w26 = encode_hid26(fc_, cn_, ep, op);
        auto p = next_filename_matching_pattern(std::filesystem::path(u"RFID") / u"HID_????.RFID");
        if (!f.create(p).is_valid()) {
            std::string body =
                "Filetype: Flipper RFID key\n"
                "Version: 1\n"
                "Key type: H10301\n"
                "Data: " + hex_n(fc_, 2) + " " + hex_n((cn_ >> 8) & 0xFF, 2) + " " + hex_n(cn_ & 0xFF, 2) + "\n"
                "# Wiegand26: 0x" + hex_n(w26, 7) + " FC=" + to_string_dec_uint(fc_) + " ID=" + to_string_dec_uint(cn_) + "\n";
            f.write(body.data(), body.size());
            status_err_ = false;
            status_str_ = "EXPORTED /RFID/" + p.filename().string();
        } else {
            status_err_ = true;
            status_str_ = "SD WRITE FAILED (/RFID)";
        }
    } else if (ctype_ == CardType::EM4100) {
        uint8_t b0 = 0x10, b1 = fc_, b2 = static_cast<uint8_t>(cn_ >> 8), b3 = static_cast<uint8_t>(cn_ & 0xFF);
        uint8_t b4 = static_cast<uint8_t>(b0 ^ b1 ^ b2 ^ b3);
        auto p = next_filename_matching_pattern(std::filesystem::path(u"RFID") / u"EM_????.RFID");
        if (!f.create(p).is_valid()) {
            std::string body =
                "Filetype: Flipper RFID key\n"
                "Version: 1\n"
                "Key type: EM4100\n"
                "Data: " + hex_n(b0, 2) + " " + hex_n(b1, 2) + " " + hex_n(b2, 2) + " " + hex_n(b3, 2) + " " + hex_n(b4, 2) + "\n";
            f.write(body.data(), body.size());
            status_err_ = false;
            status_str_ = "EXPORTED /RFID/" + p.filename().string();
        } else {
            status_err_ = true;
            status_str_ = "SD WRITE FAILED (/RFID)";
        }
    } else {
        uint8_t u0 = 0x04, u1 = fc_, u2 = static_cast<uint8_t>(cn_ >> 8), u3 = static_cast<uint8_t>(cn_ & 0xFF);
        auto p = next_filename_matching_pattern(std::filesystem::path(u"RFID") / u"NFC_????.NFC");
        if (!f.create(p).is_valid()) {
            std::string body =
                "Filetype: Flipper NFC device\n"
                "Version: 4\n"
                "Device type: ISO14443-3A\n"
                "UID: " + hex_n(u0, 2) + " " + hex_n(u1, 2) + " " + hex_n(u2, 2) + " " + hex_n(u3, 2) + "\n"
                "ATQA: 00 04\n"
                "SAK: 08\n";
            f.write(body.data(), body.size());
            status_err_ = false;
            status_str_ = "EXPORTED /RFID/" + p.filename().string();
        } else {
            status_err_ = true;
            status_str_ = "SD WRITE FAILED (/RFID)";
        }
    }
    refresh_hud();
}

void RfidOpsView::fire_lab_tx() {
    if (tx_busy_) return;
    const auto& b = kRfidBands[band_idx_];
    const int64_t target_freq = b.tx_ism_ok ? b.freq_hz : 915250000LL;

    const auto blk = radio::tx_block_reason(target_freq);
    if (blk != radio::ghost::Block::None) {
        status_err_ = true;
        status_str_ = "TX BLOCKED: [SAFE] (PASSIVE RX ONLY)";
        refresh_hud();
        return;
    }

    sweeping_ = false;
    btn_sweep.set_text("SWP");
    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();
    baseband::run_image(portapack::spi_flash::image_tag_ook);

    uint8_t ep = 0, op = 0;
    uint32_t w26 = encode_hid26(fc_, cn_, ep, op);
    ook_data_.frequency = target_freq;
    ook_data_.sample_rate = 2280000U;
    ook_data_.symbol_rate = 4000;
    ook_data_.repeat = 4;
    ook_data_.pause_symbol_duration = 24;
    ook_data_.payload.clear();
    ook_data_.payload.reserve(104);
    for (int bit = 25; bit >= 0; --bit) {
        const bool one = ((w26 >> bit) & 1u) != 0;
        ook_data_.payload.push_back('1');
        ook_data_.payload.push_back(one ? '1' : '0');
        ook_data_.payload.push_back(one ? '1' : '0');
        ook_data_.payload.push_back('0');
    }

    tx_busy_ = true;
    start_ook_file_tx(ook_data_);

    if (!radio::tx_active()) {
        baseband::kill_ook();
        stop_ook_file_tx();
        tx_busy_ = false;
        status_err_ = true;
        status_str_ = "TX BLOCKED BY INTERLOCK [SAFE]";
        start_rx_mode();
        select_band(band_idx_);
        return;
    }

    tx_cnt_++;
    status_err_ = false;
    status_str_ = "LAB ISM PULSE @ " + to_string_dec_uint(static_cast<uint32_t>(target_freq / 1000000LL)) + "M";
    refresh_hud();
}

void RfidOpsView::finish_tx_return_rx() {
    if (!tx_busy_) return;
    baseband::kill_ook();
    stop_ook_file_tx();
    tx_busy_ = false;
    status_err_ = false;
    status_str_ = "LAB PULSE COMPLETE -> RX RESUMED";
    start_rx_mode();
    select_band(band_idx_);
}

void RfidOpsView::on_stats(const ChannelStatistics& stats) {
    if (tx_busy_) return;
    live_db_ = stats.max_db;
    if (live_db_ > peak_db_) peak_db_ = live_db_;
    floor_db_ = (floor_db_ * 7 + live_db_) / 8;

    int32_t clamped = live_db_;
    if (clamped < -95) clamped = -95;
    if (clamped > -5) clamped = -5;
    trace_[trace_head_] = static_cast<int8_t>(clamped);
    trace_head_ = (trace_head_ + 1u) % SCOPE_LEN;

    if (live_db_ > -38 || (live_db_ - floor_db_) > 16) {
        field_hot_ = true;
        bursts_++;
        if (logging_) {
            ensure_directory(u"LOGS");
            File f{};
            if (!f.append(u"LOGS/RFID_OPS.CSV").is_valid()) {
                std::string line = std::string(kRfidBands[band_idx_].label) + "," +
                                   to_string_dec_uint(static_cast<uint32_t>(kRfidBands[band_idx_].freq_hz / 1000LL)) + "kHz," +
                                   to_string_dec_int(live_db_) + "dB\r\n";
                f.write(line.data(), line.size());
            }
        }
    } else if (live_db_ < -46) {
        field_hot_ = false;
    }
    refresh_hud();
}

void RfidOpsView::on_frame_tick() {
    if (tx_busy_) return;
    if (sweeping_ && tab_ == RfidTab::SCOPE) {
        sweep_ticks_++;
        if (sweep_ticks_ >= 16) {
            sweep_ticks_ = 0;
            select_band((band_idx_ + 1) % kNumBands);
        }
    }
}

void RfidOpsView::refresh_hud() {
    canvas.set_scope_state(tab_, band_idx_, live_db_, peak_db_, floor_db_, bursts_,
                           field_hot_, &trace_, trace_head_, sweeping_, audio_on_,
                           logging_, tx_busy_, tx_cnt_, ctype_, fc_, cn_, edit_field_,
                           status_str_.c_str(), status_err_);
}

}  // namespace ui::external_app::rfid_ops
