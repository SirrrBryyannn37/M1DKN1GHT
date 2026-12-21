/*
 * HORNET-1 RFID Ops - Plain-English RFID/NFC Detector, Badge Calculator & Built-in Help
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
    {"NFC / Tap Cards", "TAP CARDS, HOTEL LOCKS, PAY PADS", 13560000LL,  true},
    {"NFC Card Reply+", "DETECTS CARD REPLYING TO READER ", 14408000LL,  false},
    {"NFC Card Reply-", "DETECTS CARD REPLYING TO READER ", 12712000LL,  false},
    {"Store Gate UHF1", "US WAREHOUSE / RETAIL RFID LOW  ", 903250000LL, true},
    {"Store Gate UHF2", "US WAREHOUSE / RETAIL RFID PORTL", 909250000LL, true},
    {"Store Gate UHF3", "US INVENTORY / ASSET TAGS 915M  ", 915250000LL, true},
    {"Store Gate UHF4", "US ASSET GATE / PARKING READER  ", 921250000LL, true},
    {"Store Gate UHF5", "US WAREHOUSE / RETAIL RFID HIGH ", 926750000LL, true},
    {"E-ZPass Toll   ", "HIGHWAY E-ZPASS TOLL GANTRY     ", 915750000LL, false},
    {"Highway Toll   ", "SUNPASS / FASTRAK / SEGO TOLL   ", 912750000LL, false},
    {"EU UHF RFID    ", "EUROPEAN STORE / ASSET RFID     ", 866300000LL, false},
    {"Wall Badge 125k", "NEAR-FIELD WALL BADGE HARMONIC  ", 1125000LL,   false},
};

static int32_t db_to_pct(int32_t db) {
    if (db <= -90) return 0;
    if (db >= -15) return 100;
    return ((db + 90) * 100) / 75;
}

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
    ep = popcnt16(hi12) & 1u;
    op = (popcnt16(lo12) & 1u) ^ 1u;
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

    const ui::Color hbg = (tab_ == RfidTab::SCAN && field_hot_) ? ui::Color(92, 18, 12) : ui::Color(36, 28, 12);
    painter.fill_rectangle({r.left() + 3, r.top() + 2, r.width() - 6, 16}, hbg);
    const char* htxt =
        (tab_ == RfidTab::HELP)    ? "RFID/NFC // EASY HOW-TO GUIDE   "
        : (tab_ == RfidTab::BADGE) ? "RFID/NFC // ACCESS BADGE MAKER  "
        : (tab_ == RfidTab::TEST)  ? "RFID/NFC // LAB TEST PULSE DECK "
        : field_hot_               ? "!! READER / TAG SIGNAL FOUND !!"
        : sweeping_                ? "RFID/NFC // AUTO-SCANNING ALL 12"
                                   : "RFID/NFC // EASY READER DETECTOR";
    painter.draw_string({r.left() + 6, r.top() + 6}, ui::font::fixed_5x8,
                        (tab_ == RfidTab::SCAN && field_hot_) ? red : gold, hbg, htxt);

    // -----------------------------------------------------------------------
    // TAB 4: BUILT-IN PLAIN-ENGLISH HELP SCREEN
    // -----------------------------------------------------------------------
    if (tab_ == RfidTab::HELP) {
        static constexpr const char* kHelp[10] = {
            "HOW TO USE RFID / NFC OPS:",
            "1. Tap [NFC] for tap cards/locks,",
            "   [UHF] for store gates, or [AUTO]",
            "   to check all 12 bands for you.",
            "2. Hold antenna 1-3 in from reader.",
            "   Tap [MUTE]->[AUD*] to HEAR the",
            "   rapid ticking of NFC card pads!",
            "3. Watch STRENGTH %: 60%+ or RED",
            "   spike = active reader found!",
            "4. Tap [HELP]->[SCAN] or [BADGE]."
        };
        for (size_t i = 0; i < 10; ++i) {
            painter.draw_string({r.left() + 8, static_cast<ui::Coord>(r.top() + 24 + i * 18)},
                                ui::font::fixed_5x8, (i == 0) ? gold : (i == 7 ? cyan : bright), bg, kHelp[i]);
        }
        painter.draw_string({r.left() + 8, r.top() + 212}, ui::font::fixed_5x8, green, bg,
                            "PASSIVE SCAN IS 100% SAFE & LEGAL");
        return;
    }

    // -----------------------------------------------------------------------
    // TAB 2: PLAIN-ENGLISH ACCESS BADGE CALCULATOR & .RFID/.NFC EXPORTER
    // -----------------------------------------------------------------------
    if (tab_ == RfidTab::BADGE) {
        const char* cname = (ctype_ == CardType::HID26)   ? "HID 26-bit Office Badge"
                            : (ctype_ == CardType::EM4100) ? "EM4100 125kHz Keyfob"
                                                           : "NFC Tap Card (MIFARE 1K)";
        painter.draw_string({r.left() + 8, r.top() + 24}, ui::font::fixed_5x8,
                            (edit_field_ == 0) ? gold : cyan, bg,
                            std::string(edit_field_ == 0 ? "> FORMAT: " : "  FORMAT: ") + cname);

        if (ctype_ == CardType::HID26) {
            uint8_t ep = 0, op = 0;
            uint32_t w26 = encode_hid26(fc_, cn_, ep, op);
            uint32_t full37 = (1u << 26) | w26;

            painter.draw_string({r.left() + 8, r.top() + 40}, ui::font::fixed_5x8,
                                (edit_field_ == 1) ? gold : bright, bg,
                                std::string(edit_field_ == 1 ? "> " : "  ") +
                                "BUILDING (FC): " + to_string_dec_uint(fc_, 3) + " (0x" + hex_n(fc_, 2) + ")");
            painter.draw_string({r.left() + 8, r.top() + 54}, ui::font::fixed_5x8,
                                (edit_field_ == 2) ? gold : bright, bg,
                                std::string(edit_field_ == 2 ? "> " : "  ") +
                                "USER ID  (CN): " + to_string_dec_uint(cn_, 5) + " (0x" + hex_n(cn_, 4) + ")");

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
                                "EXACT 26-BIT BADGE BITS:");
            painter.draw_string({fbox.left() + 5, fbox.top() + 20}, ui::font::fixed_5x8, green, ui::Color(16, 15, 13), bits);
            painter.draw_string({fbox.left() + 5, fbox.top() + 38}, ui::font::fixed_5x8, gold, ui::Color(16, 15, 13),
                                "CHECK BITS: E=" + to_string_dec_uint(ep) + " O=" + to_string_dec_uint(op) + " HEX:0x" + hex_n(w26, 7));
            painter.draw_string({fbox.left() + 5, fbox.top() + 54}, ui::font::fixed_5x8, bright, ui::Color(16, 15, 13),
                                "FULL RAW HEX: 0x0" + hex_n(full37, 7));
            painter.draw_string({fbox.left() + 5, fbox.top() + 74}, ui::font::fixed_5x8, cyan, ui::Color(16, 15, 13),
                                "PM3: lf hid clone -w H10301");
            painter.draw_string({fbox.left() + 5, fbox.top() + 88}, ui::font::fixed_5x8, cyan, ui::Color(16, 15, 13),
                                "     --fc " + to_string_dec_uint(fc_) + " --cn " + to_string_dec_uint(cn_));
            painter.draw_string({fbox.left() + 5, fbox.top() + 104}, ui::font::fixed_5x8, dim, ui::Color(16, 15, 13),
                                "TAP [SAVE] TO EXPORT .RFID TO SD");
        } else if (ctype_ == CardType::EM4100) {
            uint8_t b0 = 0x10, b1 = fc_, b2 = static_cast<uint8_t>((cn_ >> 8) & 0xFFu), b3 = static_cast<uint8_t>(cn_ & 0xFFu);
            uint8_t b4 = static_cast<uint8_t>(b0 ^ b1 ^ b2 ^ b3);
            std::string emhex = hex_n(b0, 2) + hex_n(b1, 2) + hex_n(b2, 2) + hex_n(b3, 2) + hex_n(b4, 2);

            painter.draw_string({r.left() + 8, r.top() + 40}, ui::font::fixed_5x8,
                                (edit_field_ == 1) ? gold : bright, bg,
                                std::string(edit_field_ == 1 ? "> " : "  ") + "SITE BYTE : 0x" + hex_n(fc_, 2));
            painter.draw_string({r.left() + 8, r.top() + 54}, ui::font::fixed_5x8,
                                (edit_field_ == 2) ? gold : bright, bg,
                                std::string(edit_field_ == 2 ? "> " : "  ") + "FOB NUMBER: " + to_string_dec_uint(cn_, 5));

            const ui::Rect fbox{r.left() + 6, r.top() + 70, r.width() - 12, 118};
            painter.fill_rectangle(fbox, ui::Color(16, 15, 13));
            painter.draw_rectangle(fbox, ui::Color(78, 58, 22));
            painter.draw_string({fbox.left() + 5, fbox.top() + 12}, ui::font::fixed_5x8, dim, ui::Color(16, 15, 13),
                                "EM4100 125kHz KEYFOB ID:");
            painter.draw_string({fbox.left() + 5, fbox.top() + 30}, ui::font::fixed_5x8, green, ui::Color(16, 15, 13),
                                "ID: " + emhex);
            painter.draw_string({fbox.left() + 5, fbox.top() + 56}, ui::font::fixed_5x8, cyan, ui::Color(16, 15, 13),
                                "PM3: lf em 410x clone --id");
            painter.draw_string({fbox.left() + 5, fbox.top() + 72}, ui::font::fixed_5x8, cyan, ui::Color(16, 15, 13),
                                "     " + emhex);
            painter.draw_string({fbox.left() + 5, fbox.top() + 100}, ui::font::fixed_5x8, dim, ui::Color(16, 15, 13),
                                "TAP [SAVE] TO EXPORT .RFID TO SD");
        } else {
            uint8_t u0 = 0x04, u1 = fc_, u2 = static_cast<uint8_t>((cn_ >> 8) & 0xFFu), u3 = static_cast<uint8_t>(cn_ & 0xFFu);
            uint8_t bcc = static_cast<uint8_t>(u0 ^ u1 ^ u2 ^ u3);
            std::string uid_s = hex_n(u0, 2) + " " + hex_n(u1, 2) + " " + hex_n(u2, 2) + " " + hex_n(u3, 2);

            painter.draw_string({r.left() + 8, r.top() + 40}, ui::font::fixed_5x8,
                                (edit_field_ == 1) ? gold : bright, bg,
                                std::string(edit_field_ == 1 ? "> " : "  ") + "CARD BYTE 1 : 0x" + hex_n(fc_, 2));
            painter.draw_string({r.left() + 8, r.top() + 54}, ui::font::fixed_5x8,
                                (edit_field_ == 2) ? gold : bright, bg,
                                std::string(edit_field_ == 2 ? "> " : "  ") + "CARD BYT 2-3: 0x" + hex_n(cn_, 4));

            const ui::Rect fbox{r.left() + 6, r.top() + 70, r.width() - 12, 118};
            painter.fill_rectangle(fbox, ui::Color(16, 15, 13));
            painter.draw_rectangle(fbox, ui::Color(78, 58, 22));
            painter.draw_string({fbox.left() + 5, fbox.top() + 12}, ui::font::fixed_5x8, dim, ui::Color(16, 15, 13),
                                "NFC TAP CARD (MIFARE 1K):");
            painter.draw_string({fbox.left() + 5, fbox.top() + 28}, ui::font::fixed_5x8, green, ui::Color(16, 15, 13),
                                "UID: " + uid_s + "  CHK:" + hex_n(bcc, 2));
            painter.draw_string({fbox.left() + 5, fbox.top() + 50}, ui::font::fixed_5x8, gold, ui::Color(16, 15, 13),
                                "ATQA: 00 04 | SAK: 08 (13.56M)");
            painter.draw_string({fbox.left() + 5, fbox.top() + 72}, ui::font::fixed_5x8, cyan, ui::Color(16, 15, 13),
                                "PM3: hf mf csetuid -u " + hex_n(u0,2) + hex_n(u1,2) + hex_n(u2,2) + hex_n(u3,2));
            painter.draw_string({fbox.left() + 5, fbox.top() + 100}, ui::font::fixed_5x8, dim, ui::Color(16, 15, 13),
                                "TAP [SAVE] TO EXPORT .NFC TO SD");
        }

        painter.draw_string({r.left() + 8, r.top() + 196}, ui::font::fixed_5x8, dim, bg,
                            "SPIN WHEEL: CHANGE # | [FIELD]: NEXT");
        painter.draw_string({r.left() + 8, r.top() + 212}, ui::font::fixed_5x8,
                            status_err_ ? red : gold, bg, status_msg_);
        return;
    }

    // -----------------------------------------------------------------------
    // TAB 1 (SCAN) & TAB 3 (TEST): PLAIN-ENGLISH 0-100% STRENGTH + LIVE SCOPE
    // -----------------------------------------------------------------------
    const auto& b = kRfidBands[band_idx_ < 12 ? band_idx_ : 0];
    const int32_t pct = db_to_pct(live_db_);
    const int32_t pk_pct = db_to_pct(peak_db_);

    // Plain-English Headline Verdict
    const char* verdict = (pct >= 80)   ? "RIGHT NEXT TO ANTENNA!"
                          : (pct >= 58) ? "READER / TAG DETECTED!"
                          : (pct >= 35) ? "WEAK SIGNAL NEARBY"
                                        : "QUIET - NOTHING NEARBY";
    const ui::Color vcol = (pct >= 80) ? red : ((pct >= 58) ? gold : ((pct >= 35) ? amber : green));

    painter.draw_string({r.left() + 8, r.top() + 21}, ui::Style{ui::font::fixed_8x16, bg, vcol},
                        "STRENGTH: " + to_string_dec_uint(static_cast<uint32_t>(pct), 3) + "%");
    painter.draw_string({r.left() + 150, r.top() + 25}, ui::font::fixed_5x8, bright, bg,
                        "BEST:" + to_string_dec_uint(static_cast<uint32_t>(pk_pct)) + "%");
    painter.draw_string({r.left() + 8, r.top() + 39}, ui::font::fixed_5x8, vcol, bg, verdict);

    // Compact Live Waveform Box (y+52..y+142)
    const ui::Rect sbox{r.left() + 6, r.top() + 52, r.width() - 12, 90};
    painter.fill_rectangle(sbox, ui::Color(14, 13, 12));
    painter.draw_rectangle(sbox, field_hot_ ? red : ui::Color(78, 58, 22));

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

    // Plain-English Info Lines
    painter.draw_string({r.left() + 8, r.top() + 148}, ui::font::fixed_5x8, dim, bg, b.proto);
    std::string m1 = "HITS:" + to_string_dec_uint(bursts_) +
                     "  SOUND:" + (audio_on_ ? "ON " : "OFF") +
                     "  (" + to_string_dec_int(live_db_) + "dB)";
    painter.draw_string({r.left() + 8, r.top() + 162}, ui::font::fixed_5x8, bright, bg, m1);

    const bool armed = (radio::tx_block_reason(b.tx_ism_ok ? b.freq_hz : 915250000LL) == radio::ghost::Block::None);
    painter.draw_string({r.left() + 8, r.top() + 178}, ui::font::fixed_5x8, armed ? red : green, bg,
                        (tab_ == RfidTab::TEST)
                            ? (armed ? "LAB TEST READY -> TAP [FIRE]!"
                                     : "[SAFE] LISTEN-ONLY (TX LOCKED)")
                            : "[SAFE] LISTEN-ONLY | TX:" + to_string_dec_uint(tx_cnt_));
    painter.draw_string({r.left() + 8, r.top() + 194}, ui::font::fixed_5x8,
                        status_err_ ? red : gold, bg, status_msg_);
    painter.draw_string({r.left() + 8, r.top() + 210}, ui::font::fixed_5x8, cyan, bg,
                        "TAP [SCAN] -> BADGE MAKER / HELP");
}

RfidOpsView::RfidOpsView(ui::NavigationView& nav)
    : nav_{nav} {
    trace_.fill(-90);
    OptionsField::options_t opts;
    opts.reserve(kNumBands);
    for (size_t i = 0; i < kNumBands; ++i) opts.push_back({kRfidBands[i].label, static_cast<int32_t>(i)});
    field_band.set_options(std::move(opts));
    field_band.set_selected_index(band_idx_, false);

    add_children({
        &field_band, &field_lna, &field_vga, &rssi,
        &field_freq, &btn_tab, &btn_sweep, &btn_audio,
        &btn_act1, &btn_act2, &btn_act3, &btn_act4,
        &canvas,
    });

    field_band.on_change = [this](size_t idx, int32_t) {
        sweeping_ = false;
        btn_sweep.set_text("AUTO");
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
        btn_sweep.set_text(sweeping_ ? "STOP" : "AUTO");
        status_err_ = false;
        status_str_ = sweeping_ ? "AUTO-SCANNING ALL 12 RFID BANDS" : "AUTO-SCAN PAUSED";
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
        if (tab_ == RfidTab::BADGE) {
            edit_field_ = (edit_field_ + 1) % 3;
            status_err_ = false;
            status_str_ = (edit_field_ == 0) ? "WHEEL: PICK BADGE TYPE"
                          : (edit_field_ == 1) ? "WHEEL: CHANGE BUILDING #"
                                               : "WHEEL: CHANGE USER ID #";
            refresh_hud();
        } else {
            sweeping_ = false;
            btn_sweep.set_text("AUTO");
            select_band(0);
            status_err_ = false;
            status_str_ = "READY FOR NFC TAP CARDS (13.56M)";
            refresh_hud();
        }
    };

    btn_act2.on_select = [this](ui::Button&) {
        if (tab_ == RfidTab::BADGE) {
            ctype_ = static_cast<CardType>((static_cast<uint8_t>(ctype_) + 1u) % static_cast<uint8_t>(CardType::COUNT));
            status_err_ = false;
            status_str_ = "SWITCHED BADGE FORMAT";
            refresh_hud();
        } else if (tab_ == RfidTab::TEST) {
            fire_lab_tx();
        } else {
            sweeping_ = false;
            btn_sweep.set_text("AUTO");
            select_band(5);
            status_err_ = false;
            status_str_ = "READY FOR STORE / GATE UHF 915M";
            refresh_hud();
        }
    };

    btn_act3.on_select = [this](ui::Button&) { save_card_or_log(); };

    btn_act4.on_select = [this](ui::Button&) {
        if (tab_ == RfidTab::BADGE) {
            cn_ = static_cast<uint16_t>((cn_ + 100u) & 0xFFFFu);
            status_err_ = false;
            status_str_ = "USER ID STEPPED +100";
            refresh_hud();
        } else {
            peak_db_ = -90;
            bursts_ = 0;
            field_hot_ = false;
            trace_.fill(-90);
            status_err_ = false;
            status_str_ = "CLEARED";
            refresh_hud();
        }
    };

    update_tab_buttons();
    start_rx_mode();
    select_band(band_idx_);
}

RfidOpsView::~RfidOpsView() {
    if (tx_busy_) { baseband::kill_ook(); stop_ook_file_tx(); tx_busy_ = false; }
    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();
}

void RfidOpsView::focus() { field_band.focus(); }

bool RfidOpsView::on_encoder(const ui::EncoderEvent delta) {
    if (tab_ != RfidTab::BADGE) return false;
    int32_t d = (delta > 0) ? 1 : -1;
    if (edit_field_ == 0) ctype_ = static_cast<CardType>((static_cast<int32_t>(ctype_) + d + 3) % 3);
    else if (edit_field_ == 1) fc_ = static_cast<uint8_t>((static_cast<int32_t>(fc_) + d + 256) & 0xFF);
    else cn_ = static_cast<uint16_t>((static_cast<int32_t>(cn_) + d + 65536) & 0xFFFF);
    refresh_hud();
    return true;
}

void RfidOpsView::update_tab_buttons() {
    if (tab_ == RfidTab::SCAN) {
        btn_tab.set_text("SCAN");
        btn_act1.set_text("NFC");
        btn_act2.set_text("UHF");
        btn_act3.set_text(logging_ ? "LOG*" : "LOG");
        btn_act4.set_text("CLR");
    } else if (tab_ == RfidTab::BADGE) {
        btn_tab.set_text("BADGE");
        btn_act1.set_text("FIELD");
        btn_act2.set_text("TYPE");
        btn_act3.set_text("SAVE");
        btn_act4.set_text("+100");
    } else if (tab_ == RfidTab::TEST) {
        btn_tab.set_text("TEST");
        btn_act1.set_text("NFC");
        btn_act2.set_text("FIRE");
        btn_act3.set_text("SAVE");
        btn_act4.set_text("CLR");
    } else {
        btn_tab.set_text("HELP");
        btn_act1.set_text("NFC");
        btn_act2.set_text("UHF");
        btn_act3.set_text("LOG");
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
    if (tab_ == RfidTab::SCAN || tab_ == RfidTab::HELP) {
        logging_ = !logging_;
        btn_act3.set_text(logging_ ? "LOG*" : "LOG");
        status_err_ = false;
        status_str_ = logging_ ? "SAVING HITS -> /LOGS/RFID_OPS.CSV" : "LOGGING STOPPED";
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
            std::string body = "Filetype: Flipper RFID key\nVersion: 1\nKey type: H10301\nData: " +
                               hex_n(fc_, 2) + " " + hex_n((cn_ >> 8) & 0xFF, 2) + " " + hex_n(cn_ & 0xFF, 2) +
                               "\n# Wiegand26: 0x" + hex_n(w26, 7) + "\n";
            f.write(body.data(), body.size());
            status_err_ = false; status_str_ = "SAVED /RFID/" + p.filename().string();
        } else { status_err_ = true; status_str_ = "SD WRITE FAILED"; }
    } else if (ctype_ == CardType::EM4100) {
        uint8_t b0 = 0x10, b1 = fc_, b2 = static_cast<uint8_t>(cn_ >> 8), b3 = static_cast<uint8_t>(cn_ & 0xFF);
        uint8_t b4 = static_cast<uint8_t>(b0 ^ b1 ^ b2 ^ b3);
        auto p = next_filename_matching_pattern(std::filesystem::path(u"RFID") / u"EM_????.RFID");
        if (!f.create(p).is_valid()) {
            std::string body = "Filetype: Flipper RFID key\nVersion: 1\nKey type: EM4100\nData: " +
                               hex_n(b0, 2) + " " + hex_n(b1, 2) + " " + hex_n(b2, 2) + " " + hex_n(b3, 2) + " " + hex_n(b4, 2) + "\n";
            f.write(body.data(), body.size());
            status_err_ = false; status_str_ = "SAVED /RFID/" + p.filename().string();
        } else { status_err_ = true; status_str_ = "SD WRITE FAILED"; }
    } else {
        uint8_t u0 = 0x04, u1 = fc_, u2 = static_cast<uint8_t>(cn_ >> 8), u3 = static_cast<uint8_t>(cn_ & 0xFF);
        auto p = next_filename_matching_pattern(std::filesystem::path(u"RFID") / u"NFC_????.NFC");
        if (!f.create(p).is_valid()) {
            std::string body = "Filetype: Flipper NFC device\nVersion: 4\nDevice type: ISO14443-3A\nUID: " +
                               hex_n(u0, 2) + " " + hex_n(u1, 2) + " " + hex_n(u2, 2) + " " + hex_n(u3, 2) + "\nATQA: 00 04\nSAK: 08\n";
            f.write(body.data(), body.size());
            status_err_ = false; status_str_ = "SAVED /RFID/" + p.filename().string();
        } else { status_err_ = true; status_str_ = "SD WRITE FAILED"; }
    }
    refresh_hud();
}

void RfidOpsView::fire_lab_tx() {
    if (tx_busy_) return;
    const auto& b = kRfidBands[band_idx_];
    const int64_t target_freq = b.tx_ism_ok ? b.freq_hz : 915250000LL;
    if (radio::tx_block_reason(target_freq) != radio::ghost::Block::None) {
        status_err_ = true; status_str_ = "TX LOCKED: [SAFE] LISTEN-ONLY"; refresh_hud(); return;
    }
    sweeping_ = false; btn_sweep.set_text("AUTO");
    audio::output::stop(); receiver_model.disable(); baseband::shutdown();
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
        baseband::kill_ook(); stop_ook_file_tx(); tx_busy_ = false;
        status_err_ = true; status_str_ = "TX BLOCKED BY [SAFE] LOCK";
        start_rx_mode(); select_band(band_idx_);
        return;
    }
    tx_cnt_++;
    status_err_ = false; status_str_ = "LAB PULSE SENT";
    refresh_hud();
}

void RfidOpsView::finish_tx_return_rx() {
    if (!tx_busy_) return;
    baseband::kill_ook(); stop_ook_file_tx(); tx_busy_ = false;
    status_err_ = false; status_str_ = "LAB TEST DONE -> BACK TO SCAN";
    start_rx_mode(); select_band(band_idx_);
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
                                   to_string_dec_uint(static_cast<uint32_t>(db_to_pct(live_db_))) + "%," +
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
    if (sweeping_ && tab_ == RfidTab::SCAN) {
        if (++sweep_ticks_ >= 16) {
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
