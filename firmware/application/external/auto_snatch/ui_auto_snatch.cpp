/*
 * M1DKN1GHT AutoSnatch RTX - Close-Call Auto-Snatch & Replay RTX Implementation
 */
#include "ui_auto_snatch.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "portapack.hpp"
#include "radio.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace portapack;

namespace ui::external_app::auto_snatch {

static constexpr int64_t kIsmFreqs[NUM_CH] = {
    315000000LL, 390000000LL, 418000000LL, 433920000LL, 868350000LL, 915000000LL
};
static constexpr int64_t kRadioFreqs[NUM_CH] = {
    144390000LL, 151820000LL, 162550000LL, 433920000LL, 462562500LL, 467562500LL
};

static const char* bank_name(uint8_t b) {
    if (b == 0) return "ISM-6";
    if (b == 1) return "RAD-6";
    return "CUSTM";
}

static const char* ch_short(uint8_t b, uint8_t i) {
    if (b == 0) {
        if (i == 0) return "315";
        if (i == 1) return "390";
        if (i == 2) return "418";
        if (i == 3) return "433";
        if (i == 4) return "868";
        return "915";
    }
    if (b == 1) {
        if (i == 0) return "144";
        if (i == 1) return "151";
        if (i == 2) return "162";
        if (i == 3) return "433";
        if (i == 4) return "462";
        return "467";
    }
    return "CST";
}

static void fmt_mhz(int64_t f, char* out, size_t n) {
    int64_t af = (f < 0) ? -f : f;
    long mhz = static_cast<long>(af / 1000000LL);
    long khz = static_cast<long>((af % 1000000LL) / 1000LL);
    std::snprintf(out, n, "%ld.%03ldM", mhz, khz);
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

void AutoSnatchCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{6, 9, 16};
    const ui::Color gold{92, 212, 255};
    const ui::Color amber{28, 136, 255};
    const ui::Color bright{236, 244, 255};
    const ui::Color dim{112, 148, 204};
    const ui::Color green{0, 232, 136};
    const ui::Color red{255, 58, 68};
    const ui::Color cyan{80, 224, 255};
    const ui::Color card{10, 16, 30};
    const ui::Font& f5 = ui::font::fixed_5x8;

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle({r.left() + 2, r.top() + 2, r.width() - 4, r.height() - 4},
                           replaying_ ? red : (capturing_ ? cyan : amber));

    const ui::Color hbg = replaying_ ? ui::Color(102, 16, 16)
                                     : (capturing_ ? ui::Color(12, 54, 72)
                                                   : ui::Color(10, 24, 54));
    painter.fill_rectangle({r.left() + 3, r.top() + 3, r.width() - 6, 18}, hbg);
    const char* hdr =
        replaying_ ? (loop_tx_ ? "!! TX SNATCH LOOP ACTIVE !!" : "!! REPLAYING SNATCHED IQ !!")
        : capturing_ ? ">> AUTO-SNATCHING SPIKE... <<"
        : (tab_ == SnatchTab::VAULT) ? "SAVED CAPTURES (/SNATCH/*.C16)"
        : auto_arm_ ? "CLOSE-CALL: PRESS REMOTE TO CATCH!"
                    : "AUTOSNATCH PAUSED (TAP BANK)";
    painter.draw_string({r.left() + 8, r.top() + 7}, f5,
                        replaying_ ? red : (capturing_ ? cyan : gold), hbg, hdr);

    const bool armed = radio::tx_armed();

    if (tab_ == SnatchTab::VAULT) {
        char vh[48];
        std::snprintf(vh, sizeof(vh), "SAVED:%u  TX:%u  OFF:%+ldk  %s",
                      static_cast<unsigned>(vcnt_), static_cast<unsigned>(tx_cnt_),
                      static_cast<long>(step_off_hz_ / 1000),
                      armed ? "[ARM]" : "[SAFE]");
        painter.draw_string({r.left() + 8, r.top() + 25}, f5, armed ? red : cyan, bg, vh);

        if (!vault_ || vcnt_ == 0) {
            painter.draw_string({r.left() + 10, r.top() + 68}, f5, gold, bg, "NO SNATCHES IN /SNATCH/ YET");
            painter.draw_string({r.left() + 10, r.top() + 88}, f5, bright, bg, "1. Tap [LIVE] -> AutoSnatch scans");
            painter.draw_string({r.left() + 10, r.top() + 106}, f5, bright, bg, "2. Any nearby RF burst auto-saves");
            painter.draw_string({r.left() + 10, r.top() + 124}, f5, cyan, bg, "3. Arm TX -> [TX 1x] or [LOOP]!");
        } else {
            constexpr size_t kVis = 8;
            size_t start = (vsel_ >= kVis) ? (vsel_ - (kVis - 1)) : 0;
            for (size_t row = 0; row < kVis; ++row) {
                const size_t idx = start + row;
                if (idx >= vcnt_) break;
                const auto& it = (*vault_)[idx];
                const int16_t ry = static_cast<int16_t>(r.top() + 40 + row * 20);
                const bool is_sel = (idx == vsel_);
                const ui::Color rbg = is_sel ? ui::Color(14, 34, 74) : bg;
                painter.fill_rectangle({r.left() + 6, ry, 228, 18}, rbg);
                if (is_sel) painter.draw_rectangle({r.left() + 6, ry, 228, 18}, gold);
                char fm[16], ln[48];
                fmt_mhz(it.freq_hz, fm, sizeof(fm));
                std::snprintf(ln, sizeof(ln), "%-14.14s %-8s %3luK",
                              it.name, fm, static_cast<unsigned long>(it.size_kb));
                painter.draw_string({r.left() + 10, static_cast<ui::Coord>(ry + 5)}, f5,
                                    is_sel ? gold : bright, rbg, ln);
            }
        }
        painter.draw_string({r.left() + 8, r.top() + 212}, f5, dim, bg,
                            "WHEEL=SELECT | +25k STEP | TX 1x/LOOP");
        painter.draw_string({r.left() + 8, r.top() + 230}, f5, status_err_ ? red : gold, bg, status_msg_);
        return;
    }

    // LIVE CLOSE-CALL 6-CHANNEL SPECTRUM EQUALIZER (y=24..120)
    const ui::Rect sbox{r.left() + 6, r.top() + 24, r.width() - 12, 94};
    painter.fill_rectangle(sbox, card);
    painter.draw_rectangle(sbox, ui::Color(24, 62, 136));

    char sh[46];
    char cfm[16];
    fmt_mhz(custom_freq_ + step_off_hz_, cfm, sizeof(cfm));
    std::snprintf(sh, sizeof(sh), "BANK:%-5s STEP:%+ldk SN:%u %s",
                  bank_name(bank_), static_cast<long>(step_off_hz_ / 1000),
                  static_cast<unsigned>(snatch_cnt_), armed ? "[ARM]" : "[SAFE]");
    painter.draw_string({sbox.left() + 6, sbox.top() + 4}, f5, armed ? red : gold, card, sh);

    // Threshold line at 52%
    const int16_t base_y = static_cast<int16_t>(sbox.top() + 74);
    const int16_t bar_h_max = 56;
    const int16_t trig_y = static_cast<int16_t>(base_y - (52 * bar_h_max) / 100);
    painter.fill_rectangle({sbox.left() + 4, trig_y, sbox.width() - 8, 1}, ui::Color(255, 58, 68));

    for (size_t i = 0; i < NUM_CH; ++i) {
        const uint8_t pct = pcts_ ? (*pcts_)[i] : 0;
        const uint8_t flr = flrs_ ? (*flrs_)[i] : 20;
        const int16_t bx = static_cast<int16_t>(sbox.left() + 10 + i * 36);
        const int16_t bw = 26;
        painter.fill_rectangle({bx, static_cast<int16_t>(base_y - bar_h_max), bw, bar_h_max}, ui::Color(8, 13, 26));
        const int16_t bh = static_cast<int16_t>((static_cast<int32_t>(pct) * bar_h_max) / 100);
        const bool hot = (pct >= 52 && pct >= static_cast<uint8_t>(flr + 18));
        const ui::Color bc = hot ? red : ((i == cur_idx_) ? cyan : ((pct > 38) ? gold : green));
        if (bh > 0) {
            painter.fill_rectangle({bx + 1, static_cast<int16_t>(base_y - bh), bw - 2, bh}, bc);
        }
        // Noise floor tick
        const int16_t fy = static_cast<int16_t>(base_y - (static_cast<int32_t>(flr) * bar_h_max) / 100);
        painter.fill_rectangle({bx, fy, bw, 1}, bright);

        painter.draw_string({static_cast<ui::Coord>(bx + 4), static_cast<ui::Coord>(base_y + 4)}, f5,
                            (i == cur_idx_) ? gold : dim, card, ch_short(bank_, static_cast<uint8_t>(i)));
    }

    // LAST CAPTURED SNATCH CARD (y=122..216)
    const ui::Rect cbox{r.left() + 6, r.top() + 122, r.width() - 12, 92};
    painter.fill_rectangle(cbox, card);
    painter.draw_rectangle(cbox, (capturing_ || replaying_) ? cyan : gold);

    char lf[16], c1[48], c2[48], c3[48], c4[64];
    fmt_mhz(last_freq_ + step_off_hz_, lf, sizeof(lf));
    std::snprintf(c1, sizeof(c1), "LAST: %-18.18s", last_name_);
    std::snprintf(c2, sizeof(c2), "FREQ: %-10s PK:%2u%% %u.%us",
                  lf, static_cast<unsigned>(last_rssi_),
                  static_cast<unsigned>(last_ms_ / 1000u),
                  static_cast<unsigned>((last_ms_ % 1000u) / 100u));
    if (has_gps_) {
        char la[14]{}, lo[14]{};
        fmt_deg(lat_, la, sizeof(la), 3);
        fmt_deg(lon_, lo, sizeof(lo), 3);
        std::snprintf(c3, sizeof(c3), "%s : %s,%s  TX:%u",
                      live_gps_ ? "GPS" : "HOM", la, lo, static_cast<unsigned>(tx_cnt_));
    } else {
        std::snprintf(c3, sizeof(c3), "GPS : NO FIX  |  TX:%u", static_cast<unsigned>(tx_cnt_));
    }
    std::snprintf(c4, sizeof(c4), "WHEEL=STEP +/-25k (%+ldk) | CUSTOM:%s",
                  static_cast<long>(step_off_hz_ / 1000), cfm);

    painter.draw_string({cbox.left() + 6, cbox.top() + 7}, f5, gold, card, c1);
    painter.draw_string({cbox.left() + 6, cbox.top() + 24}, f5, cyan, card, c2);
    painter.draw_string({cbox.left() + 6, cbox.top() + 41}, f5, has_gps_ ? green : dim, card, c3);
    painter.draw_string({cbox.left() + 6, cbox.top() + 58}, f5, bright, card, c4);
    painter.draw_string({cbox.left() + 6, cbox.top() + 74}, f5, dim, card,
                        "AUTO-SAVES /SNATCH/ -> 1-TAP TX/LOOP");

    painter.draw_string({r.left() + 8, r.top() + 221}, f5, status_err_ ? red : gold, bg, status_msg_);
    painter.draw_string({r.left() + 8, r.top() + 238}, f5, cyan, bg,
                        "1-TAP [TX 1x]/[LOOP] | [ARM?] IN BAR");
}

int64_t AutoSnatchView::freq_for(uint8_t bank, uint8_t idx) const {
    if (bank == 0) return kIsmFreqs[idx % NUM_CH];
    if (bank == 1) return kRadioFreqs[idx % NUM_CH];
    return custom_freq_;
}

AutoSnatchView::AutoSnatchView(ui::NavigationView& nav) : nav_{nav} {
    add_children({&canvas, &btn_b1, &btn_b2, &btn_b3, &btn_b4, &btn_b5});

    btn_b1.on_select = [this](ui::Button&) {
        if (replaying_) { stop_replay(true); return; }
        if (capturing_) { stop_snatch(false); return; }
        if (tab_ == SnatchTab::VAULT) {
            if (vcnt_ > 0 && vsel_ < vcnt_) {
                const auto& it = vault_[vsel_];
                capture_metadata m{it.freq_hz + step_off_hz_, it.sample_rate};
                start_replay(it.path, m, false);
            } else {
                status_err_ = true; status_str_ = "NO SNATCH FILE SELECTED"; refresh();
            }
        } else {
            if (!active_path_.empty()) {
                capture_metadata m = active_meta_;
                m.center_frequency += step_off_hz_;
                start_replay(active_path_, m, false);
            } else {
                // Manual instant snatch on current channel
                start_snatch(freq_for(bank_, ch_idx_) + step_off_hz_, pcts_[ch_idx_]);
            }
        }
    };

    btn_b2.on_select = [this](ui::Button&) {
        if (replaying_) { stop_replay(true); return; }
        if (capturing_) { stop_snatch(false); return; }
        if (tab_ == SnatchTab::VAULT) {
            if (vcnt_ > 0 && vsel_ < vcnt_) {
                const auto& it = vault_[vsel_];
                capture_metadata m{it.freq_hz + step_off_hz_, it.sample_rate};
                start_replay(it.path, m, true);
            } else {
                status_err_ = true; status_str_ = "VAULT EMPTY - SCAN FIRST"; refresh();
            }
        } else {
            if (!active_path_.empty()) {
                capture_metadata m = active_meta_;
                m.center_frequency += step_off_hz_;
                start_replay(active_path_, m, true);
            } else {
                status_err_ = true; status_str_ = "WAIT SPIKE OR TAP [SNTCH]"; refresh();
            }
        }
    };

    btn_b3.on_select = [this](ui::Button&) {
        if (tab_ == SnatchTab::VAULT) {
            step_off_hz_ += 25000;
            if (step_off_hz_ > 200000) step_off_hz_ = -200000;
            status_err_ = false;
            status_str_ = "TX OFFSET " + to_string_dec_int(step_off_hz_ / 1000) + " kHz";
            refresh();
        } else {
            bank_ = static_cast<uint8_t>((bank_ + 1u) % 3u);
            flrs_.fill(20);
            pcts_.fill(0);
            ch_idx_ = 0;
            settle_ = 0;
            status_err_ = false;
            status_str_ = std::string("BANK -> ") + bank_name(bank_);
            update_buttons();
            refresh();
        }
    };

    btn_b4.on_select = [this](ui::Button&) {
        if (capturing_) stop_snatch(false);
        if (replaying_) stop_replay(true);
        tab_ = (tab_ == SnatchTab::LIVE) ? SnatchTab::VAULT : SnatchTab::LIVE;
        if (tab_ == SnatchTab::VAULT) scan_vault();
        update_buttons();
        refresh();
    };

    btn_b5.on_select = [this](ui::Button&) { toggle_arm(); };

    load_home_gps();
    scan_vault();
    update_buttons();
    enter_scan_rx();
}

AutoSnatchView::~AutoSnatchView() { stop_all(); }
void AutoSnatchView::focus() { btn_b1.focus(); }

bool AutoSnatchView::on_encoder(const ui::EncoderEvent delta) {
    if (tab_ == SnatchTab::VAULT && vcnt_ > 0) {
        if (delta > 0) vsel_ = (vsel_ + 1) % vcnt_;
        else vsel_ = (vsel_ == 0) ? (vcnt_ - 1) : (vsel_ - 1);
        refresh();
        return true;
    }
    if (bank_ == 2) {
        custom_freq_ += static_cast<int64_t>(delta) * 25000LL;
        if (custom_freq_ < 10000000LL) custom_freq_ = 10000000LL;
        if (custom_freq_ > 5900000000LL) custom_freq_ = 5900000000LL;
        if (!capturing_ && !replaying_) receiver_model.set_target_frequency(custom_freq_);
    } else {
        step_off_hz_ += static_cast<int32_t>(delta) * 25000;
        if (step_off_hz_ > 500000) step_off_hz_ = 500000;
        if (step_off_hz_ < -500000) step_off_hz_ = -500000;
    }
    refresh();
    return true;
}

void AutoSnatchView::load_home_gps() {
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

void AutoSnatchView::scan_vault() {
    ensure_directory(u"SNATCH");
    vault_.fill(SnatchItem{});
    vcnt_ = 0;
    for (const auto& entry : std::filesystem::directory_iterator(std::filesystem::path(u"SNATCH"), u"*")) {
        if (vcnt_ >= MAX_SNATCH) break;
        if (!std::filesystem::is_regular_file(entry.status())) continue;
        auto ext = entry.path().extension().string();
        if (ext != ".C16" && ext != ".c16") continue;
        auto full = std::filesystem::path(u"SNATCH") / entry.path();
        auto mp = full;
        mp.replace_extension(u".TXT");
        capture_metadata meta{433920000LL, 500000u};
        auto m = read_metadata_file(mp);
        if (m.is_valid()) meta = m.value();
        uint32_t sz_kb = 0;
        File tf{};
        if (!tf.open(full).is_valid()) sz_kb = static_cast<uint32_t>(tf.size() / 1024u);

        auto& it = vault_[vcnt_++];
        it.used = true;
        it.path = full;
        std::snprintf(it.name, sizeof(it.name), "%.18s", entry.path().filename().string().c_str());
        it.freq_hz = meta.center_frequency;
        it.sample_rate = meta.sample_rate;
        it.size_kb = sz_kb;
    }
    if (vsel_ >= vcnt_) vsel_ = (vcnt_ > 0) ? (vcnt_ - 1) : 0;
    if (active_path_.empty() && vcnt_ > 0) {
        const auto& latest = vault_[vcnt_ - 1];
        active_path_ = latest.path;
        active_meta_ = {latest.freq_hz, latest.sample_rate};
        std::snprintf(last_name_, sizeof(last_name_), "%s", latest.name);
    }
}

void AutoSnatchView::update_buttons() {
    if (tab_ == SnatchTab::LIVE) {
        btn_b1.set_text(capturing_ ? "STOP" : (replaying_ ? "STOP" : (active_path_.empty() ? "SNTCH" : "TX 1x")));
        btn_b2.set_text(replaying_ ? "STOP" : "LOOP");
        btn_b3.set_text(bank_name(bank_));
        btn_b4.set_text("VAULT");
    } else {
        btn_b1.set_text(replaying_ ? "STOP" : "TX 1x");
        btn_b2.set_text(replaying_ ? "STOP" : "LOOP");
        btn_b3.set_text("+25k");
        btn_b4.set_text("LIVE");
    }
    btn_b5.set_text(radio::tx_armed() ? "SAFE!" : "ARM?");
}

void AutoSnatchView::stop_all() {
    capture_thread_.reset();
    capturing_ = false;
    replay_thread_.reset();
    replaying_ = false;
    loop_tx_ = false;
    baseband::request_beep_stop();
    audio::output::stop();
    receiver_model.disable();
    transmitter_model.disable();
    baseband::shutdown();
}

void AutoSnatchView::enter_scan_rx() {
    stop_all();
    baseband::run_image(portapack::spi_flash::image_tag_capture);
    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(4000000);
    receiver_model.set_baseband_bandwidth(2500000);
    receiver_model.set_lna(32);
    receiver_model.set_vga(24);
    receiver_model.set_rf_amp(false);
    ch_idx_ = 0;
    settle_ = 0;
    receiver_model.set_target_frequency(freq_for(bank_, 0));
    receiver_model.enable();
    audio::set_rate(audio::Rate::Hz_24000);
    audio::output::start();
    update_buttons();
    refresh();
}

void AutoSnatchView::start_snatch(int64_t freq_hz, uint8_t trigger_rssi) {
    const uint32_t sr = 500000u;
    ensure_directory(u"SNATCH");
    auto base = next_filename_matching_pattern(std::filesystem::path(u"SNATCH") / u"SNATCH_????");
    if (base.empty()) {
        status_err_ = true; status_str_ = "SD PATH ERROR"; refresh(); return;
    }

    capture_metadata meta{freq_hz, sr, my_lat_, my_lon_, static_cast<uint8_t>(has_live_gps_ ? 8 : 0)};
    if (write_metadata_file(get_metadata_path(base), meta).is_valid()) {
        status_err_ = true; status_str_ = "ERR WRITING SNATCH .TXT"; refresh(); return;
    }

    auto c16_path = base;
    c16_path.replace_extension(u".C16");
    auto writer = std::make_unique<FileConvertWriter>();
    if (writer->create(c16_path).is_valid()) {
        status_err_ = true; status_str_ = "ERR CREATING .C16"; refresh(); return;
    }

    stop_all();
    baseband::run_image(portapack::spi_flash::image_tag_capture);
    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(sr);
    receiver_model.set_baseband_bandwidth(1750000);
    receiver_model.set_lna(32);
    receiver_model.set_vga(24);
    receiver_model.set_rf_amp(false);
    receiver_model.set_target_frequency(freq_hz);
    receiver_model.enable();
    baseband::set_sample_rate(sr, OversampleRate::x8);

    active_path_ = c16_path;
    active_meta_ = meta;
    last_rssi_ = trigger_rssi;
    std::snprintf(last_name_, sizeof(last_name_), "%.22s", c16_path.filename().string().c_str());

    capturing_ = true;
    cap_ticks_ = 0;
    capture_thread_ = std::make_unique<CaptureThread>(
        std::move(writer), 0x4000, 3,
        []() {
            CaptureThreadDoneMessage msg{};
            EventDispatcher::send_message(msg);
        },
        [](File::Error e) {
            CaptureThreadDoneMessage msg{e.code()};
            EventDispatcher::send_message(msg);
        });

    status_err_ = false;
    status_str_ = std::string("SNATCHING ") + last_name_;
    update_buttons();
    refresh();
}

void AutoSnatchView::stop_snatch(bool auto_done) {
    if (!capturing_) return;
    last_ms_ = static_cast<uint16_t>(cap_ticks_ * 17u);
    capture_thread_.reset();
    capturing_ = false;
    snatch_cnt_++;
    cooldown_ticks_ = 120;  // ~2s cooldown before next auto-trigger
    log_gps_csv("SNATCH", last_name_, active_meta_.center_frequency, last_rssi_);
    scan_vault();
    enter_scan_rx();
    status_err_ = false;
    status_str_ = auto_done
                      ? (std::string("SNATCHED ") + last_name_ + " -> [TX 1x]")
                      : (std::string("SAVED ") + last_name_);
    refresh();
}

void AutoSnatchView::on_capture_done(uint32_t err) {
    if (!capturing_) return;
    capture_thread_.reset();
    capturing_ = false;
    scan_vault();
    enter_scan_rx();
    status_err_ = (err != 0);
    status_str_ = err ? "SNATCH WRITE ERROR" : (std::string("SAVED ") + last_name_);
    refresh();
}

void AutoSnatchView::start_replay(const std::filesystem::path& path, const capture_metadata& meta, bool loop) {
    if (!radio::tx_armed()) {
        status_err_ = true; status_str_ = "TX LOCKED [SAFE] -> TAP [ARM?]"; refresh(); return;
    }
    if (radio::tx_block_reason(meta.center_frequency) != radio::ghost::Block::None) {
        status_err_ = true; status_str_ = "BLOCKED BY BANDGUARD"; refresh(); return;
    }

    auto reader = std::make_unique<FileConvertReader>();
    if (reader->open(path).is_valid()) {
        status_err_ = true; status_str_ = "ERR OPENING .C16"; refresh(); return;
    }

    const auto schedule = replay::select(meta.sample_rate);
    if (!schedule.valid()) {
        status_err_ = true; status_str_ = "BAD SAMPLE RATE"; refresh(); return;
    }

    stop_all();
    active_path_ = path;
    active_meta_ = meta;
    std::snprintf(last_name_, sizeof(last_name_), "%.22s", path.filename().string().c_str());

    baseband::run_image(portapack::spi_flash::image_tag_replay);
    baseband::set_sample_rate(meta.sample_rate, static_cast<OversampleRate>(schedule.total_factor));
    transmitter_model.set_target_frequency(meta.center_frequency);
    transmitter_model.set_sampling_rate(schedule.output_rate);
    transmitter_model.set_baseband_bandwidth(1750000);
    transmitter_model.set_tx_gain(std::min<uint8_t>(28, radio::tx_gain_clamp_db()));
    transmitter_model.set_rf_amp(false);
    transmitter_model.enable();

    if (!radio::tx_active()) {
        enter_scan_rx();
        status_err_ = true; status_str_ = "TX BLOCKED BY [SAFE] / GUARD"; refresh(); return;
    }

    ready_signal_ = false;
    replaying_ = true;
    loop_tx_ = loop;
    tx_cnt_++;
    replay_thread_ = std::make_unique<ReplayThread>(
        std::move(reader), 0x4000, 3, &ready_signal_,
        [](uint32_t rc) {
            ReplayThreadDoneMessage msg{rc};
            EventDispatcher::send_message(msg);
        },
        true, false);

    log_gps_csv(loop ? "SNATCH_LOOP" : "SNATCH_TX", last_name_, meta.center_frequency, last_rssi_);
    status_err_ = false;
    status_str_ = std::string(loop ? "LOOP TX: " : "TX 1x: ") + last_name_;
    update_buttons();
    refresh();
}

void AutoSnatchView::stop_replay(bool resume_rx) {
    replay_thread_.reset();
    transmitter_model.disable();
    replaying_ = false;
    loop_tx_ = false;
    if (resume_rx) {
        enter_scan_rx();
        status_err_ = false;
        status_str_ = "TX DONE -> CLOSE-CALL LIVE";
        refresh();
    }
}

void AutoSnatchView::on_replay_done(uint32_t rc) {
    if (!replaying_) return;
    if (rc == ReplayThread::END_OF_FILE && loop_tx_ && radio::tx_armed()) {
        replay_thread_.reset();
        transmitter_model.disable();
        start_replay(active_path_, active_meta_, true);
        return;
    }
    stop_replay(true);
}

void AutoSnatchView::toggle_arm() {
    if (radio::tx_armed()) {
        radio::tx_disarm();
        status_err_ = false;
        status_str_ = "DISARMED -> [SAFE] LOCKED";
    } else if (!radio::tx_flag_present()) {
        status_err_ = true;
        status_str_ = "MISSING /SETTINGS/TX_ARM.FLAG";
    } else {
        radio::tx_arm();
        status_err_ = !radio::tx_armed();
        status_str_ = radio::tx_armed() ? "TX ARMED -> READY TO REPLAY!" : "ARM REFUSED";
    }
    update_buttons();
    refresh();
}

void AutoSnatchView::log_gps_csv(const char* kind, const char* info, int64_t f, uint8_t rssi) {
    ensure_directory(u"LOGS");
    File file{};
    if (!file.append(u"LOGS/SNATCH_GPS.CSV").is_valid()) {
        char sla[16] = "0", slo[16] = "0";
        if (has_live_gps_ || has_home_gps_) {
            fmt_deg(my_lat_, sla, sizeof(sla), 5);
            fmt_deg(my_lon_, slo, sizeof(slo), 5);
        }
        char row[120];
        std::snprintf(row, sizeof(row), "%s,%s,%ld,%u,%s,%s\r\n",
                      kind, info, static_cast<long>(f), static_cast<unsigned>(rssi), sla, slo);
        file.write(row, std::strlen(row));
    }
}

void AutoSnatchView::on_gps(const GPSPosDataMessage& msg) {
    if (msg.lat != 0.0f || msg.lon != 0.0f) {
        my_lat_ = msg.lat; my_lon_ = msg.lon; has_live_gps_ = true;
    }
}

void AutoSnatchView::on_rssi(const RSSIStatistics& st) {
    if (capturing_ || replaying_ || tab_ != SnatchTab::LIVE) return;
    if (settle_ < 2) { settle_++; return; }

    const uint8_t pct = static_cast<uint8_t>((static_cast<uint16_t>(st.max) * 100u) / 255u);
    pcts_[ch_idx_] = pct;
    const uint8_t flr = flrs_[ch_idx_];

    const bool spike = (pct >= 54 && pct >= static_cast<uint8_t>(flr + 20));
    if (auto_arm_ && spike && cooldown_ticks_ == 0) {
        baseband::request_audio_beep(1400, 24000, 60);
        start_snatch(freq_for(bank_, ch_idx_) + step_off_hz_, pct);
        return;
    }
    flrs_[ch_idx_] = static_cast<uint8_t>((static_cast<uint16_t>(flr) * 7u + pct) / 8u);

    if (bank_ < 2) {
        ch_idx_ = static_cast<uint8_t>((ch_idx_ + 1u) % NUM_CH);
        settle_ = 0;
        receiver_model.set_target_frequency(freq_for(bank_, ch_idx_));
    }
    refresh();
}

void AutoSnatchView::on_tick() {
    if (cooldown_ticks_ > 0) cooldown_ticks_--;
    if (capturing_) {
        if (++cap_ticks_ >= 105) {  // ~1.8s raw IQ close-call snatch
            stop_snatch(true);
        }
    }
}

void AutoSnatchView::refresh() {
    canvas.set_state(tab_, bank_, ch_idx_, &pcts_, &flrs_,
                     custom_freq_, step_off_hz_, auto_arm_, capturing_, replaying_, loop_tx_,
                     snatch_cnt_, tx_cnt_, last_name_, active_meta_.center_frequency, last_rssi_, last_ms_,
                     &vault_, vcnt_, vsel_,
                     has_live_gps_ || has_home_gps_, has_live_gps_, my_lat_, my_lon_,
                     status_str_.c_str(), status_err_);
}

}  // namespace ui::external_app::auto_snatch
