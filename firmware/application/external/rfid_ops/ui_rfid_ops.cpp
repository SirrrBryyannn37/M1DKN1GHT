/*
 * M1DKN1GHT RFID Ops - Full Copy -> Vault -> TX/Emulate/Loop/Fuzz RFID & NFC Transceiver (Compact)
 */
#include "ui_rfid_ops.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "file.hpp"
#include "portapack.hpp"
#include "radio.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace portapack;

namespace ui::external_app::rfid_ops {

static constexpr RfidBand kRfidBands[12] = {
    {"NFC 13.56M",   "13.56M TAP CARDS / LOCK", 13560000LL},
    {"NFC Sub+",     "14.408M CARD SUBCAR (+848k)", 14408000LL},
    {"NFC Sub-",     "12.712M CARD SUBCAR (-848k)", 12712000LL},
    {"UHF Gate 1",   "903.25M US UHF GATE LOW", 903250000LL},
    {"UHF Gate 2",   "909.25M US UHF BADGE", 909250000LL},
    {"UHF Gate 3",   "915.25M US UHF ASSET", 915250000LL},
    {"UHF Gate 4",   "921.25M US UHF PARKING", 921250000LL},
    {"UHF Gate 5",   "926.75M US UHF HIGH", 926750000LL},
    {"E-ZPass",      "915.75M TOLL GANTRY", 915750000LL},
    {"Toll 912M",    "912.75M FASTRAK/SUNPASS", 912750000LL},
    {"EU UHF",       "866.30M EU UHF BADGE", 866300000LL},
    {"LF 125k 9x",   "1.125M LF HARMONIC (9x)", 1125000LL},
};

static uint8_t popcnt16(uint16_t v) {
    uint8_t c = 0;
    while (v) { c += (v & 1u); v >>= 1; }
    return c;
}

static uint32_t encode_hid26(uint8_t fc, uint16_t cn, uint8_t& ep, uint8_t& op) {
    uint32_t p = (static_cast<uint32_t>(fc) << 16) | static_cast<uint32_t>(cn);
    ep = popcnt16(static_cast<uint16_t>((p >> 12) & 0xFFFu)) & 1u;
    op = (popcnt16(static_cast<uint16_t>(p & 0xFFFu)) & 1u) ^ 1u;
    return (static_cast<uint32_t>(ep) << 25) | (p << 1) | static_cast<uint32_t>(op);
}

static void fmt_deg(float v, char* out, size_t n, int dec) {
    float s = (dec == 5) ? 100000.0f : 1000.0f;
    int32_t sc = static_cast<int32_t>(v * s + (v >= 0.0f ? 0.5f : -0.5f));
    const char* sgn = (sc < 0) ? "-" : "";
    uint32_t u = (sc < 0) ? static_cast<uint32_t>(-sc) : static_cast<uint32_t>(sc);
    if (dec == 5) std::snprintf(out, n, "%s%lu.%05lu", sgn, static_cast<unsigned long>(u / 100000u), static_cast<unsigned long>(u % 100000u));
    else std::snprintf(out, n, "%s%lu.%03lu", sgn, static_cast<unsigned long>(u / 1000u), static_cast<unsigned long>(u % 1000u));
}

void RfidCanvasWidget::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{10, 10, 12};
    const ui::Color card{16, 15, 13};
    const ui::Color gold{92, 212, 255};
    const ui::Color amber{232, 128, 0};
    const ui::Color dim{108, 146, 204};
    const ui::Color bright{236, 244, 255};
    const ui::Color red{255, 58, 48};
    const ui::Color green{0, 224, 128};
    const ui::Color cyan{80, 224, 255};
    const bool tx_now = replaying_ || tx_ook_;
    auto ds = [&](int16_t dx, int16_t dy, ui::Color fg, ui::Color bk, const char* s) {
        painter.draw_string({static_cast<ui::Coord>(r.left() + dx), static_cast<ui::Coord>(r.top() + dy)},
                            ui::font::fixed_5x8, fg, bk, s);
    };

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle({r.left() + 2, r.top() + 1, r.width() - 4, r.height() - 2}, tx_now ? red : amber);

    const ui::Color hbg = tx_now ? ui::Color(92, 16, 16) : (capturing_ ? ui::Color(24, 62, 136) : ui::Color(10, 24, 54));
    painter.fill_rectangle({r.left() + 3, r.top() + 2, r.width() - 6, 16}, hbg);
    const char* htxt =
        tx_now                     ? (loop_tx_ ? "!! TX BADGE LOOP !!" : "!! TX BADGE NOW !!")
        : capturing_               ? ">> COPYING IQ... <<"
        : (tab_ == RfidTab::HELP)  ? "RFID RTX // GUIDE"
        : (tab_ == RfidTab::BADGE) ? "RFID // BADGE CLONER"
        : (tab_ == RfidTab::VAULT) ? "RFID // BADGE VAULT"
        : field_hot_               ? "!! READER HOT -> COPY !!"
                                   : "RFID/NFC // COPY RTX";
    ds(6, 6, tx_now ? red : (capturing_ ? cyan : gold), hbg, htxt);

    char b1[52], b2[52], b3[52];

    if (tab_ == RfidTab::HELP) {
        static constexpr const char* kH[6] = {
            "RFID/NFC COPY -> VAULT -> TX:",
            "1. SCAN: Pick 13.56M or 915M.",
            "2. Hold near pad -> [COPY].",
            "3. VAULT -> [ARM?] -> TX/LOOP.",
            "4. BADGE: HID26/EM/NFC/UHF TX",
            "   + [FUZ+1] | [SAVE] + GPS!"
        };
        for (size_t i = 0; i < 6; ++i) {
            ds(8, static_cast<int16_t>(28 + i * 24), (i == 0) ? gold : ((i == 3) ? cyan : bright), bg, kH[i]);
        }
        return;
    }

    if (tab_ == RfidTab::VAULT) {
        const bool armed = radio::tx_armed();
        std::snprintf(b1, sizeof(b1), "COPIES:%u TX:%u %s",
                      static_cast<unsigned>(vault_cnt_), static_cast<unsigned>(tx_cnt_),
                      armed ? "[ARM]" : "[SAFE]");
        ds(8, 22, armed ? red : cyan, bg, b1);

        if (!vault_ || vault_cnt_ == 0) {
            ds(10, 62, gold, bg, "NO COPIES IN /RFID/");
            ds(10, 82, bright, bg, "SCAN -> [COPY] near pad");
            ds(10, 100, cyan, bg, "Or BADGE -> [TX!] direct");
        } else {
            constexpr size_t kVis = 7;
            size_t start = (vault_sel_ >= kVis) ? (vault_sel_ - (kVis - 1)) : 0;
            for (size_t row = 0; row < kVis; ++row) {
                const size_t idx = start + row;
                if (idx >= vault_cnt_) break;
                const auto& it = (*vault_)[idx];
                const int16_t ry = static_cast<int16_t>(36 + row * 20);
                const bool is_sel = (idx == vault_sel_);
                const ui::Color rbg = is_sel ? ui::Color(14, 34, 74) : bg;
                painter.fill_rectangle({r.left() + 6, static_cast<ui::Coord>(r.top() + ry), 228, 18}, rbg);
                if (is_sel) painter.draw_rectangle({r.left() + 6, static_cast<ui::Coord>(r.top() + ry), 228, 18}, gold);
                std::snprintf(b2, sizeof(b2), "%-14s %3ld.%02ldM %3luK",
                              it.name, static_cast<long>(it.freq_hz / 1000000LL),
                              static_cast<long>((it.freq_hz % 1000000LL) / 10000LL),
                              static_cast<unsigned long>(it.size_kb));
                ds(10, static_cast<int16_t>(ry + 5), is_sel ? gold : bright, rbg, b2);
            }
        }
        ds(8, 186, dim, bg, "WHEEL=SEL | TX/LOOP | ARM?");
        ds(8, 202, status_err_ ? red : gold, bg, status_msg_);
        ds(8, 216, cyan, bg, armed ? "ARMED -> [TX 1x]/[LOOP]" : "LOCKED -> TAP [ARM?]");
        return;
    }

    if (tab_ == RfidTab::BADGE) {
        const char* cn = (ctype_ == CardType::HID26)     ? "HID 26b"
                         : (ctype_ == CardType::EM4100)  ? "EM4100 64b"
                         : (ctype_ == CardType::NFC_UID) ? "NFC 13.56M"
                                                         : "UHF 915.25M";
        std::snprintf(b1, sizeof(b1), "%c TYPE: %s", edit_field_ == 0 ? '>' : ' ', cn);
        std::snprintf(b2, sizeof(b2), "%c FC: %3u (0x%02X)", edit_field_ == 1 ? '>' : ' ',
                      static_cast<unsigned>(fc_), static_cast<unsigned>(fc_));
        std::snprintf(b3, sizeof(b3), "%c CN: %5u (0x%04X)", edit_field_ == 2 ? '>' : ' ',
                      static_cast<unsigned>(cn_), static_cast<unsigned>(cn_));
        ds(8, 22, edit_field_ == 0 ? gold : cyan, bg, b1);
        ds(8, 37, edit_field_ == 1 ? gold : bright, bg, b2);
        ds(8, 52, edit_field_ == 2 ? gold : bright, bg, b3);

        const ui::Rect fbox{r.left() + 6, r.top() + 68, r.width() - 12, 114};
        painter.fill_rectangle(fbox, card);
        painter.draw_rectangle(fbox, ui::Color(24, 62, 136));

        if (ctype_ == CardType::HID26) {
            uint8_t ep = 0, op = 0;
            uint32_t w26 = encode_hid26(fc_, cn_, ep, op);
            std::snprintf(b1, sizeof(b1), "W26:0x%07lX E=%u O=%u", static_cast<unsigned long>(w26), ep, op);
            std::snprintf(b2, sizeof(b2), "lf hid clone -w H10301");
            std::snprintf(b3, sizeof(b3), "--fc %u --cn %u", fc_, cn_);
        } else if (ctype_ == CardType::EM4100) {
            uint8_t b0 = 0x10, b2v = static_cast<uint8_t>(cn_ >> 8), b3v = static_cast<uint8_t>(cn_ & 0xFFu);
            uint8_t b4 = static_cast<uint8_t>(b0 ^ fc_ ^ b2v ^ b3v);
            std::snprintf(b1, sizeof(b1), "EM4100:%02X%02X%02X%02X%02X", b0, fc_, b2v, b3v, b4);
            std::snprintf(b2, sizeof(b2), "64b MANCHESTER + PARITY");
            std::snprintf(b3, sizeof(b3), "lf em 410x clone --id");
        } else if (ctype_ == CardType::NFC_UID) {
            uint8_t u0 = 0x04, u2 = static_cast<uint8_t>(cn_ >> 8), u3 = static_cast<uint8_t>(cn_ & 0xFFu);
            uint8_t bcc = static_cast<uint8_t>(u0 ^ fc_ ^ u2 ^ u3);
            std::snprintf(b1, sizeof(b1), "UID:%02X %02X %02X %02X BCC:%02X", u0, fc_, u2, u3, bcc);
            std::snprintf(b2, sizeof(b2), "ISO14443A 13.56M");
            std::snprintf(b3, sizeof(b3), "hf mf csetuid -u %02X%02X%02X%02X", u0, fc_, u2, u3);
        } else {
            std::snprintf(b1, sizeof(b1), "EPC:E200%02X%04X1001", fc_, cn_);
            std::snprintf(b2, sizeof(b2), "UHF GEN2 915.25M OOK");
            std::snprintf(b3, sizeof(b3), "NATIVE HACKRF RANGE");
        }
        ds(11, 80, green, card, b1);
        ds(11, 104, gold, card, b2);
        ds(11, 128, cyan, card, b3);
        ds(11, 158, radio::tx_armed() ? red : amber, card,
           radio::tx_armed() ? "[TX!] SEND | [FUZ+1] NEXT" : "ARM IN VAULT -> [TX!]");
        ds(8, 190, dim, bg, "WHEEL=EDIT | FIELD | SAVE");
        ds(8, 208, status_err_ ? red : gold, bg, status_msg_);
        return;
    }

    // SCAN TAB
    const auto& b = kRfidBands[band_idx_ < 12 ? band_idx_ : 0];
    const ui::Color vcol = (capturing_ || replaying_) ? cyan
                           : ((live_pct_ >= 75) ? red : ((live_pct_ >= 50) ? gold : green));
    std::snprintf(b1, sizeof(b1), "STRENGTH: %3u%%", static_cast<unsigned>(live_pct_));
    std::snprintf(b2, sizeof(b2), "BEST:%u%%", static_cast<unsigned>(peak_pct_));
    painter.draw_string({r.left() + 8, r.top() + 21}, ui::Style{ui::font::fixed_8x16, bg, vcol}, b1);
    ds(152, 25, bright, bg, b2);

    const ui::Rect sbox{r.left() + 6, r.top() + 44, r.width() - 12, 86};
    painter.fill_rectangle(sbox, ui::Color(14, 13, 12));
    painter.draw_rectangle(sbox, field_hot_ ? red : ui::Color(24, 62, 136));
    if (trace_) {
        int16_t px = -1, py = -1;
        for (size_t k = 0; k < SCOPE_LEN; ++k) {
            uint8_t v = (*trace_)[(trace_head_ + k) % SCOPE_LEN];
            int16_t sx = static_cast<int16_t>(sbox.left() + 6 + k * 4);
            int16_t sy = static_cast<int16_t>(sbox.bottom() - 4 - ((static_cast<int32_t>(v) * (sbox.height() - 8)) / 100));
            ui::Color col = (v > 65) ? red : ((v > 40) ? gold : green);
            if (px >= 0) {
                int16_t y0 = (py < sy) ? py : sy;
                int16_t yh = (py < sy) ? (sy - py) : (py - sy);
                if (yh < 2) yh = 2;
                painter.fill_rectangle({sx, y0, 2, yh}, col);
                painter.fill_rectangle({px, py, 4, 2}, col);
            }
            px = sx; py = sy;
        }
    }

    ds(8, 136, dim, bg, b.proto);
    std::snprintf(b1, sizeof(b1), "COPY:%-14s TX:%u %s",
                  has_copied_ ? copied_name_ : "(TAP COPY)",
                  static_cast<unsigned>(tx_cnt_), radio::tx_armed() ? "ARM" : "SAF");
    ds(8, 152, has_copied_ ? green : amber, bg, b1);

    if (has_gps_) {
        char sla[14]{}, slo[14]{};
        fmt_deg(lat_, sla, sizeof(sla), 3);
        fmt_deg(lon_, slo, sizeof(slo), 3);
        std::snprintf(b2, sizeof(b2), "%s:%s,%s HITS:%lu",
                      live_gps_ ? "GPS" : "HOM", sla, slo, static_cast<unsigned long>(bursts_));
    } else {
        std::snprintf(b2, sizeof(b2), "HITS:%lu | GPS:UART/HOME", static_cast<unsigned long>(bursts_));
    }
    ds(8, 168, has_gps_ ? green : bright, bg, b2);
    ds(8, 186, status_err_ ? red : gold, bg, status_msg_);
    ds(8, 206, cyan, bg, "TAP [SCAN]->BADGE/VAULT/HELP");
}

RfidOpsView::RfidOpsView(ui::NavigationView& nav) : nav_{nav} {
    trace_.fill(0);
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
        sweeping_ = false; btn_sweep.set_text("AUTO"); select_band(idx);
    };
    btn_tab.on_select = [this](ui::Button&) {
        if (capturing_) stop_copy_capture(false);
        if (replaying_) stop_replay_tx(true);
        tab_ = static_cast<RfidTab>((static_cast<uint8_t>(tab_) + 1u) % static_cast<uint8_t>(RfidTab::COUNT));
        if (tab_ == RfidTab::VAULT) scan_vault();
        update_tab_buttons();
        refresh_hud();
    };
    btn_sweep.on_select = [this](ui::Button&) {
        if (capturing_ || replaying_ || tx_ook_) return;
        sweeping_ = !sweeping_; sweep_ticks_ = 0;
        btn_sweep.set_text(sweeping_ ? "STOP" : "AUTO");
        set_status(sweeping_ ? "AUTO-SCANNING 12 RFID BANDS" : "AUTO-SCAN PAUSED");
    };
    btn_audio.on_select = [this](ui::Button&) {
        audio_on_ = !audio_on_;
        btn_audio.set_text(audio_on_ ? "BP*" : "BEEP");
        if (!audio_on_) baseband::request_beep_stop();
        refresh_hud();
    };
    btn_act1.on_select = [this](ui::Button&) {
        if (tab_ == RfidTab::SCAN) {
            if (capturing_) stop_copy_capture(false);
            else start_copy_capture();
        } else if (tab_ == RfidTab::BADGE) {
            fire_badge_ook_tx(false);
        } else if (tab_ == RfidTab::VAULT) {
            if (replaying_) stop_replay_tx(true);
            else if (vault_cnt_ > 0 && vault_sel_ < vault_cnt_) {
                const auto& it = vault_[vault_sel_];
                start_replay_tx(it.path, {it.freq_hz, it.sample_rate}, false);
            } else set_status("NO COPIED BADGE SELECTED", true);
        } else select_band(0);
    };
    btn_act2.on_select = [this](ui::Button&) {
        if (tab_ == RfidTab::SCAN) {
            if (replaying_) stop_replay_tx(true);
            else if (!active_cap_path_.empty()) start_replay_tx(active_cap_path_, active_cap_meta_, false);
            else fire_badge_ook_tx(false);
        } else if (tab_ == RfidTab::BADGE) {
            fire_badge_ook_tx(true);
        } else if (tab_ == RfidTab::VAULT) {
            if (replaying_) stop_replay_tx(true);
            else if (vault_cnt_ > 0 && vault_sel_ < vault_cnt_) {
                const auto& it = vault_[vault_sel_];
                start_replay_tx(it.path, {it.freq_hz, it.sample_rate}, true);
            } else set_status("COPY A BADGE FIRST IN SCAN", true);
        } else select_band(5);
    };
    btn_act3.on_select = [this](ui::Button&) {
        if (tab_ == RfidTab::SCAN) {
            sweeping_ = false; btn_sweep.set_text("AUTO");
            if (band_idx_ == 0) select_band(5);
            else if (band_idx_ == 5) select_band(11);
            else select_band(0);
        } else if (tab_ == RfidTab::BADGE) {
            edit_field_ = (edit_field_ + 1) % 3;
            set_status(edit_field_ == 0 ? "WHEEL: PICK TYPE" : (edit_field_ == 1 ? "WHEEL: EDIT FC" : "WHEEL: EDIT CN"));
        } else if (tab_ == RfidTab::VAULT) {
            toggle_arm();
        } else {
            tab_ = RfidTab::SCAN; update_tab_buttons(); refresh_hud();
        }
    };
    btn_act4.on_select = [this](ui::Button&) {
        if (tab_ == RfidTab::BADGE) save_badge_file();
        else if (tab_ == RfidTab::VAULT) { scan_vault(); set_status("VAULT SYNCED"); }
        else { peak_pct_ = 0; bursts_ = 0; field_hot_ = false; trace_.fill(0); set_status("CLEARED"); }
    };

    load_home_gps();
    scan_vault();
    update_tab_buttons();
    start_rx_mode();
    select_band(band_idx_);
}

RfidOpsView::~RfidOpsView() { stop_all_radio(); }

void RfidOpsView::focus() { btn_act1.focus(); }

void RfidOpsView::set_status(const char* s, bool err) {
    status_err_ = err;
    std::snprintf(status_buf_, sizeof(status_buf_), "%.46s", s);
    refresh_hud();
}

bool RfidOpsView::on_encoder(const ui::EncoderEvent delta) {
    int32_t d = (delta > 0) ? 1 : -1;
    if (tab_ == RfidTab::BADGE) {
        if (edit_field_ == 0) ctype_ = static_cast<CardType>((static_cast<int32_t>(ctype_) + d + 4) % 4);
        else if (edit_field_ == 1) fc_ = static_cast<uint8_t>((static_cast<int32_t>(fc_) + d + 256) & 0xFF);
        else cn_ = static_cast<uint16_t>((static_cast<int32_t>(cn_) + d + 65536) & 0xFFFF);
        refresh_hud();
        return true;
    }
    if (tab_ == RfidTab::VAULT && vault_cnt_ > 0) {
        vault_sel_ = (d > 0) ? ((vault_sel_ + 1) % vault_cnt_) : ((vault_sel_ == 0) ? (vault_cnt_ - 1) : (vault_sel_ - 1));
        refresh_hud();
        return true;
    }
    return false;
}

void RfidOpsView::load_home_gps() {
    File f{};
    if (!f.open(u"GPS/HOME.TXT").is_valid()) {
        char buf[64]{};
        auto res = f.read(buf, sizeof(buf) - 1);
        if (res.is_ok() && res.value() > 3) {
            buf[res.value()] = '\0';
            char* c = std::strchr(buf, ',');
            if (c) {
                *c = '\0';
                float la = std::strtof(buf, nullptr), lo = std::strtof(c + 1, nullptr);
                if (la != 0.0f || lo != 0.0f) { my_lat_ = la; my_lon_ = lo; has_home_gps_ = true; }
            }
        }
    }
}

void RfidOpsView::scan_vault() {
    ensure_directory(u"RFID");
    vault_.fill(VaultItem{});
    vault_cnt_ = 0;
    for (const auto& e : std::filesystem::directory_iterator(std::filesystem::path(u"RFID"), u"*")) {
        if (vault_cnt_ >= MAX_VAULT) break;
        if (!std::filesystem::is_regular_file(e.status())) continue;
        auto ext = e.path().extension().string();
        if (ext != ".C16" && ext != ".c16") continue;
        auto full = std::filesystem::path(u"RFID") / e.path();
        auto mp = full; mp.replace_extension(u".TXT");
        capture_metadata meta{13560000LL, 500000u};
        auto m = read_metadata_file(mp);
        if (m.is_valid()) meta = m.value();
        uint32_t kb = 0;
        File tf{};
        if (!tf.open(full).is_valid()) kb = static_cast<uint32_t>(tf.size() / 1024u);
        auto& it = vault_[vault_cnt_++];
        it.used = true; it.path = full;
        std::snprintf(it.name, sizeof(it.name), "%.18s", e.path().filename().string().c_str());
        it.freq_hz = meta.center_frequency; it.sample_rate = meta.sample_rate; it.size_kb = kb;
    }
    if (vault_sel_ >= vault_cnt_) vault_sel_ = (vault_cnt_ > 0) ? (vault_cnt_ - 1) : 0;
    if (active_cap_path_.empty() && vault_cnt_ > 0) {
        const auto& l = vault_[vault_cnt_ - 1];
        active_cap_path_ = l.path; active_cap_meta_ = {l.freq_hz, l.sample_rate};
        std::snprintf(copied_name_, sizeof(copied_name_), "%s", l.name);
    }
}

void RfidOpsView::update_tab_buttons() {
    if (tab_ == RfidTab::SCAN) {
        btn_tab.set_text("SCAN");
        btn_act1.set_text(capturing_ ? "STOP" : "COPY");
        btn_act2.set_text(replaying_ ? "STOP" : "TX CPY");
        btn_act3.set_text("UHF/HF");
        btn_act4.set_text("CLR");
    } else if (tab_ == RfidTab::BADGE) {
        btn_tab.set_text("BADGE");
        btn_act1.set_text("TX!");
        btn_act2.set_text("FUZ+1");
        btn_act3.set_text("FIELD");
        btn_act4.set_text("SAVE");
    } else if (tab_ == RfidTab::VAULT) {
        btn_tab.set_text("VAULT");
        btn_act1.set_text(replaying_ ? "STOP" : "TX 1x");
        btn_act2.set_text(replaying_ ? "STOP" : "LOOP");
        btn_act3.set_text(radio::tx_armed() ? "SAFE!" : "ARM?");
        btn_act4.set_text("SYNC");
    } else {
        btn_tab.set_text("HELP");
        btn_act1.set_text("NFC");
        btn_act2.set_text("UHF");
        btn_act3.set_text("BACK");
        btn_act4.set_text("CLR");
    }
}

void RfidOpsView::stop_all_radio() {
    capture_thread_.reset(); capturing_ = false;
    replay_thread_.reset(); replaying_ = false; loop_tx_ = false;
    if (tx_ook_) { baseband::kill_ook(); stop_ook_file_tx(); tx_ook_ = false; }
    baseband::request_beep_stop();
    audio::output::stop();
    receiver_model.disable();
    transmitter_model.disable();
    baseband::shutdown();
}

void RfidOpsView::start_rx_mode() {
    stop_all_radio();
    baseband::run_image(portapack::spi_flash::image_tag_capture);
    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(4000000);
    receiver_model.set_baseband_bandwidth(1750000);
    receiver_model.set_frequency_step(25000);
    receiver_model.enable();
    audio::set_rate(audio::Rate::Hz_24000);
    audio::output::start();
    update_tab_buttons();
}

void RfidOpsView::select_band(size_t idx) {
    if (idx >= kNumBands) idx = 0;
    band_idx_ = idx;
    field_band.set_selected_index(idx, false);
    const auto f = kRfidBands[idx].freq_hz;
    field_freq.set_value(f);
    receiver_model.set_target_frequency(f);
    peak_pct_ = 0;
    refresh_hud();
}

void RfidOpsView::start_copy_capture() {
    sweeping_ = false; btn_sweep.set_text("AUTO");
    const int64_t f = field_freq.value();
    const uint32_t sr = 500000u;
    ensure_directory(u"RFID");
    auto base = next_filename_matching_pattern(std::filesystem::path(u"RFID") / u"BADGE_????");
    if (base.empty()) { set_status("SD PATH ERR", true); return; }
    capture_metadata meta{f, sr, my_lat_, my_lon_, static_cast<uint8_t>(has_live_gps_ ? 8 : 0)};
    if (write_metadata_file(get_metadata_path(base), meta).is_valid()) { set_status("META WRITE ERR", true); return; }
    auto c16 = base; c16.replace_extension(u".C16");
    auto writer = std::make_unique<FileConvertWriter>();
    if (writer->create(c16).is_valid()) { set_status("C16 CREATE ERR", true); return; }

    stop_all_radio();
    baseband::run_image(portapack::spi_flash::image_tag_capture);
    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(sr);
    receiver_model.set_baseband_bandwidth(1750000);
    receiver_model.set_target_frequency(f);
    receiver_model.enable();
    baseband::set_sample_rate(sr, OversampleRate::x8);

    active_cap_path_ = c16; active_cap_meta_ = meta;
    std::snprintf(copied_name_, sizeof(copied_name_), "%.22s", c16.filename().string().c_str());
    capturing_ = true; cap_ticks_ = 0;
    capture_thread_ = std::make_unique<CaptureThread>(
        std::move(writer), 0x4000, 3,
        []() { CaptureThreadDoneMessage m{}; EventDispatcher::send_message(m); },
        [](File::Error e) { CaptureThreadDoneMessage m{e.code()}; EventDispatcher::send_message(m); });
    update_tab_buttons();
    set_status("COPYING BADGE IQ (1.6s)...");
}

void RfidOpsView::stop_copy_capture(bool auto_finished) {
    if (!capturing_) return;
    capture_thread_.reset(); capturing_ = false;
    log_badge_gps("COPY_IQ", copied_name_);
    scan_vault();
    start_rx_mode(); select_band(band_idx_);
    set_status(auto_finished ? "COPIED -> TAP [TX CPY] TO TX!" : "SAVED COPY -> READY!");
}

void RfidOpsView::on_capture_done(uint32_t err) {
    if (!capturing_) return;
    capture_thread_.reset(); capturing_ = false;
    scan_vault(); start_rx_mode(); select_band(band_idx_);
    set_status(err ? "CAPTURE WRITE ERR" : "COPIED BADGE OK!", err != 0);
}

void RfidOpsView::start_replay_tx(const std::filesystem::path& path, const capture_metadata& meta, bool loop) {
    if (!radio::tx_armed()) { set_status("LOCKED [SAFE] -> VAULT [ARM?]", true); return; }
    if (radio::tx_block_reason(meta.center_frequency) != radio::ghost::Block::None) {
        set_status("BLOCKED BY BANDGUARD", true); return;
    }
    auto reader = std::make_unique<FileConvertReader>();
    if (reader->open(path).is_valid()) { set_status("ERR OPEN .C16", true); return; }
    const auto sched = replay::select(meta.sample_rate);
    if (!sched.valid()) { set_status("BAD SAMPLE RATE", true); return; }

    stop_all_radio();
    active_cap_path_ = path; active_cap_meta_ = meta;
    std::snprintf(copied_name_, sizeof(copied_name_), "%.22s", path.filename().string().c_str());

    baseband::run_image(portapack::spi_flash::image_tag_replay);
    baseband::set_sample_rate(meta.sample_rate, static_cast<OversampleRate>(sched.total_factor));
    transmitter_model.set_target_frequency(meta.center_frequency);
    transmitter_model.set_sampling_rate(sched.output_rate);
    transmitter_model.set_baseband_bandwidth(1750000);
    transmitter_model.set_tx_gain(std::min<uint8_t>(28, radio::tx_gain_clamp_db()));
    transmitter_model.set_rf_amp(false);
    transmitter_model.enable();
    if (!radio::tx_active()) {
        start_rx_mode(); select_band(band_idx_);
        set_status("TX BLOCKED BY [SAFE]", true); return;
    }
    ready_signal_ = false; replaying_ = true; loop_tx_ = loop; tx_cnt_++;
    replay_thread_ = std::make_unique<ReplayThread>(
        std::move(reader), 0x4000, 3, &ready_signal_,
        [](uint32_t rc) { ReplayThreadDoneMessage m{rc}; EventDispatcher::send_message(m); },
        true, false);
    log_badge_gps(loop ? "TX_LOOP" : "TX_COPY", copied_name_);
    update_tab_buttons();
    set_status(loop ? "EMULATING BADGE (LOOP)..." : "TX COPIED BADGE NOW!");
}

void RfidOpsView::stop_replay_tx(bool resume_rx) {
    replay_thread_.reset(); transmitter_model.disable();
    replaying_ = false; loop_tx_ = false;
    if (resume_rx) { start_rx_mode(); select_band(band_idx_); set_status("BADGE TX DONE -> SCAN"); }
}

void RfidOpsView::on_replay_done(uint32_t rc) {
    if (!replaying_) return;
    if (rc == ReplayThread::END_OF_FILE && loop_tx_ && radio::tx_armed()) {
        replay_thread_.reset(); transmitter_model.disable();
        start_replay_tx(active_cap_path_, active_cap_meta_, true);
        return;
    }
    stop_replay_tx(true);
}

void RfidOpsView::fire_badge_ook_tx(bool inc_cn) {
    if (capturing_ || replaying_ || tx_ook_) return;
    if (inc_cn) cn_ = static_cast<uint16_t>((cn_ + 1u) & 0xFFFFu);
    int64_t f = field_freq.value();
    if (ctype_ == CardType::NFC_UID) f = 13560000LL;
    else if (ctype_ == CardType::UHF_EPC) f = 915250000LL;
    else if (f < 1000000LL) f = 1125000LL;

    if (!radio::tx_armed()) { set_status("LOCKED [SAFE] -> VAULT [ARM?]", true); return; }
    if (radio::tx_block_reason(f) != radio::ghost::Block::None) { set_status("BLOCKED BY BANDGUARD", true); return; }

    stop_all_radio();
    baseband::run_image(portapack::spi_flash::image_tag_ook);
    ook_data_.frequency = f;
    ook_data_.sample_rate = 2280000u;
    ook_data_.repeat = 6;
    ook_data_.pause_symbol_duration = 20;
    ook_data_.payload.clear();

    if (ctype_ == CardType::HID26) {
        uint8_t ep = 0, op = 0;
        uint32_t w26 = encode_hid26(fc_, cn_, ep, op);
        ook_data_.symbol_rate = 4000;
        for (int bit = 25; bit >= 0; --bit) ook_data_.payload += (((w26 >> bit) & 1u) ? "1110" : "1000");
    } else if (ctype_ == CardType::EM4100) {
        uint8_t b0 = 0x10, b2v = static_cast<uint8_t>(cn_ >> 8), b3v = static_cast<uint8_t>(cn_ & 0xFFu);
        uint8_t b4 = static_cast<uint8_t>(b0 ^ fc_ ^ b2v ^ b3v);
        uint8_t nb[10] = {1, 0, static_cast<uint8_t>(fc_ >> 4), static_cast<uint8_t>(fc_ & 0xF),
                          static_cast<uint8_t>(b2v >> 4), static_cast<uint8_t>(b2v & 0xF),
                          static_cast<uint8_t>(b3v >> 4), static_cast<uint8_t>(b3v & 0xF),
                          static_cast<uint8_t>(b4 >> 4), static_cast<uint8_t>(b4 & 0xF)};
        ook_data_.symbol_rate = 3906;
        for (int i = 0; i < 9; ++i) ook_data_.payload += "10";
        uint8_t cp = 0;
        for (int r = 0; r < 10; ++r) {
            cp ^= nb[r];
            uint8_t rp = 0;
            for (int k = 3; k >= 0; --k) { bool bt = ((nb[r] >> k) & 1u) != 0; if (bt) rp ^= 1u; ook_data_.payload += bt ? "10" : "01"; }
            ook_data_.payload += rp ? "10" : "01";
        }
        for (int k = 3; k >= 0; --k) ook_data_.payload += (((cp >> k) & 1u) ? "10" : "01");
        ook_data_.payload += "01";
    } else if (ctype_ == CardType::NFC_UID) {
        uint8_t u0 = 0x04, u2 = static_cast<uint8_t>(cn_ >> 8), u3 = static_cast<uint8_t>(cn_ & 0xFFu);
        uint8_t fr[5] = {u0, fc_, u2, u3, static_cast<uint8_t>(u0 ^ fc_ ^ u2 ^ u3)};
        ook_data_.symbol_rate = 10600;
        ook_data_.payload = "10101010";
        for (int i = 0; i < 5; ++i)
            for (int b = 7; b >= 0; --b) ook_data_.payload += (((fr[i] >> b) & 1u) ? "10" : "01");
    } else {
        uint32_t w1 = 0xE2000000u | (static_cast<uint32_t>(fc_) << 16) | cn_;
        ook_data_.symbol_rate = 16000;
        ook_data_.payload = "11110010";
        for (int b = 31; b >= 0; --b) ook_data_.payload += (((w1 >> b) & 1u) ? "1110" : "10");
    }

    tx_ook_ = true;
    start_ook_file_tx(ook_data_);
    if (!radio::tx_active()) {
        baseband::kill_ook(); stop_ook_file_tx(); tx_ook_ = false;
        start_rx_mode(); select_band(band_idx_);
        set_status("TX BLOCKED BY [SAFE]", true); return;
    }
    tx_cnt_++;
    char ib[16]; std::snprintf(ib, sizeof(ib), "CN%u", cn_);
    log_badge_gps(inc_cn ? "TX_FUZ" : "TX_BADGE", ib);
    char sb[40]; std::snprintf(sb, sizeof(sb), "%s CN=%u", inc_cn ? "FUZ+1 TX" : "BADGE TX", cn_);
    set_status(sb);
}

void RfidOpsView::finish_ook_tx_return_rx() {
    if (!tx_ook_) return;
    baseband::kill_ook(); stop_ook_file_tx(); tx_ook_ = false;
    start_rx_mode(); select_band(band_idx_);
    set_status("BADGE TX COMPLETE!");
}

void RfidOpsView::toggle_arm() {
    if (radio::tx_armed()) {
        radio::tx_disarm(); update_tab_buttons(); set_status("DISARMED -> [SAFE]");
    } else if (!radio::tx_flag_present()) {
        set_status("NEED /SETTINGS/TX_ARM.FLAG", true);
    } else {
        radio::tx_arm(); update_tab_buttons();
        set_status(radio::tx_armed() ? "TX ARMED -> READY TO TX!" : "ARM REFUSED", !radio::tx_armed());
    }
}

void RfidOpsView::save_badge_file() {
    ensure_directory(u"RFID");
    File f{};
    char body[160];
    auto p = next_filename_matching_pattern(std::filesystem::path(u"RFID") /
                                            (ctype_ == CardType::NFC_UID ? u"NFC_????.NFC" : u"RFID_????.RFID"));
    if (ctype_ == CardType::HID26) {
        uint8_t ep = 0, op = 0; uint32_t w26 = encode_hid26(fc_, cn_, ep, op);
        std::snprintf(body, sizeof(body), "Filetype: Flipper RFID key\nVersion: 1\nKey type: H10301\nData: %02X %02X %02X\n# W26:0x%07lX\n",
                      fc_, (cn_ >> 8) & 0xFF, cn_ & 0xFF, static_cast<unsigned long>(w26));
    } else if (ctype_ == CardType::EM4100) {
        uint8_t b0 = 0x10, b2v = static_cast<uint8_t>(cn_ >> 8), b3v = static_cast<uint8_t>(cn_ & 0xFFu);
        uint8_t b4 = static_cast<uint8_t>(b0 ^ fc_ ^ b2v ^ b3v);
        std::snprintf(body, sizeof(body), "Filetype: Flipper RFID key\nVersion: 1\nKey type: EM4100\nData: %02X %02X %02X %02X %02X\n",
                      b0, fc_, b2v, b3v, b4);
    } else {
        std::snprintf(body, sizeof(body), "Filetype: Flipper NFC device\nVersion: 4\nDevice type: ISO14443-3A\nUID: 04 %02X %02X %02X\nATQA: 00 04\nSAK: 08\n",
                      fc_, (cn_ >> 8) & 0xFF, cn_ & 0xFF);
    }
    if (!f.create(p).is_valid()) {
        f.write(body, std::strlen(body));
        log_badge_gps("SAVE_BADGE", p.filename().string().c_str());
        char sb[44]; std::snprintf(sb, sizeof(sb), "SAVED /RFID/%.26s", p.filename().string().c_str());
        set_status(sb);
    } else set_status("SD WRITE ERR", true);
}

void RfidOpsView::log_badge_gps(const char* action, const char* detail) {
    ensure_directory(u"LOGS");
    File f{};
    if (!f.append(u"LOGS/RFID_BADGES_GPS.CSV").is_valid()) {
        char sla[16] = "0", slo[16] = "0";
        if (has_live_gps_ || has_home_gps_) {
            fmt_deg(my_lat_, sla, sizeof(sla), 5);
            fmt_deg(my_lon_, slo, sizeof(slo), 5);
        }
        char row[110];
        std::snprintf(row, sizeof(row), "%s,%s,%ld,%s,%s\r\n",
                      action, detail, static_cast<long>(field_freq.value()), sla, slo);
        f.write(row, std::strlen(row));
    }
}

void RfidOpsView::on_gps(const GPSPosDataMessage& msg) {
    if (msg.lat != 0.0f || msg.lon != 0.0f) { my_lat_ = msg.lat; my_lon_ = msg.lon; has_live_gps_ = true; }
}

void RfidOpsView::on_rssi(const RSSIStatistics& stats) {
    if (capturing_ || replaying_ || tx_ook_) return;
    uint8_t pct = static_cast<uint8_t>((static_cast<uint16_t>(stats.max) * 100u) / 255u);
    live_pct_ = pct;
    if (pct > peak_pct_) peak_pct_ = pct;
    floor_pct_ = static_cast<uint8_t>((static_cast<uint16_t>(floor_pct_) * 7u + pct) / 8u);
    trace_[trace_head_] = pct;
    trace_head_ = (trace_head_ + 1u) % SCOPE_LEN;

    if (pct >= 58 || pct > static_cast<uint8_t>(floor_pct_ + 20)) {
        field_hot_ = true;
        bursts_++;
        if (audio_on_) baseband::request_audio_beep(600u + static_cast<uint32_t>(pct) * 14u, 24000, 30);
    } else if (pct < 45) {
        field_hot_ = false;
    }
    refresh_hud();
}

void RfidOpsView::on_frame_tick() {
    if (capturing_) {
        if (++cap_ticks_ >= 95) stop_copy_capture(true);
        return;
    }
    if (replaying_ || tx_ook_) return;
    if (sweeping_ && tab_ == RfidTab::SCAN) {
        if (++sweep_ticks_ >= 16) { sweep_ticks_ = 0; select_band((band_idx_ + 1) % kNumBands); }
    }
}

void RfidOpsView::refresh_hud() {
    canvas.set_scope_state(tab_, band_idx_, live_pct_, peak_pct_, bursts_, field_hot_,
                           &trace_, trace_head_, sweeping_, capturing_, replaying_, loop_tx_,
                           tx_ook_, tx_cnt_, ctype_, fc_, cn_, edit_field_, copied_name_,
                           !active_cap_path_.empty(), &vault_, vault_cnt_, vault_sel_,
                           has_live_gps_ || has_home_gps_, has_live_gps_, my_lat_, my_lon_,
                           status_buf_, status_err_);
}

}  // namespace ui::external_app::rfid_ops
