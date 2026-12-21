/*
 * M1DKN1GHT AutoGuard & Keyfob RTX - RollJam Alarm + Keyfob Copy -> Vault -> Replay/Loop TX
 */
#include "ui_auto_guard.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "file.hpp"
#include "portapack.hpp"
#include "radio.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace portapack;

namespace ui::external_app::auto_guard {

static constexpr int64_t kGuardFreqs[2] = {315000000LL, 433920000LL};
static constexpr int64_t kCopyFreqs[5] = {
    315000000LL, 433920000LL, 390000000LL, 868350000LL, 915000000LL
};

static const char* copy_band_lbl(uint8_t b) {
    if (b == 0) return "315M";
    if (b == 1) return "433M";
    if (b == 2) return "390M";
    if (b == 3) return "868M";
    return "915M";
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

void AutoGuardCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{10, 10, 12};
    const ui::Color gold{92, 212, 255};
    const ui::Color amber{232, 128, 0};
    const ui::Color bright{236, 244, 255};
    const ui::Color dim{108, 146, 204};
    const ui::Color green{0, 224, 128};
    const ui::Color red{255, 58, 48};
    const ui::Color cyan{80, 224, 255};
    const ui::Color card{16, 15, 13};

    const bool any_jam = jam315_ || jam433_;
    painter.fill_rectangle(r, bg);
    painter.draw_rectangle({r.left() + 2, r.top() + 2, r.width() - 4, r.height() - 4},
                           (replaying_ || any_jam) ? red : amber);

    const ui::Color hbg = replaying_ ? ui::Color(102, 16, 16)
                                     : (capturing_ ? ui::Color(24, 62, 136)
                                                   : (any_jam ? ui::Color(112, 16, 12) : ui::Color(18, 44, 28)));
    painter.fill_rectangle({r.left() + 3, r.top() + 3, r.width() - 6, 18}, hbg);
    const char* hdr =
        replaying_  ? (loop_tx_ ? "!! TX KEYFOB LOOP EMULATING !!" : "!! TRANSMITTING COPIED FOB !!")
        : capturing_ ? ">> COPYING KEYFOB IQ (2.0s)... <<"
        : (tab_ == FobTab::VAULT) ? "KEYFOB VAULT (/KEYFOBS/*.C16)   "
        : any_jam   ? "!! ROLLJAM / JAMMER DETECTED !!"
                    : "KEYFOB RTX + ROLLJAM SHIELD OK";
    painter.draw_string({r.left() + 8, r.top() + 7}, ui::font::fixed_5x8,
                        (replaying_ || any_jam) ? red : (capturing_ ? cyan : green), hbg, hdr);

    if (tab_ == FobTab::VAULT) {
        const bool armed = radio::tx_armed();
        char vh[46];
        std::snprintf(vh, sizeof(vh), "SAVED FOBS:%u  TX:%u  %s",
                      static_cast<unsigned>(vault_cnt_), static_cast<unsigned>(tx_cnt_),
                      armed ? "[ARMED]" : "[SAFE]");
        painter.draw_string({r.left() + 8, r.top() + 26}, ui::font::fixed_5x8,
                            armed ? red : cyan, bg, vh);

        if (!vault_ || vault_cnt_ == 0) {
            painter.draw_string({r.left() + 10, r.top() + 70}, ui::font::fixed_5x8, gold, bg,
                                "NO COPIED KEYFOBS IN /KEYFOBS/");
            painter.draw_string({r.left() + 10, r.top() + 92}, ui::font::fixed_5x8, bright, bg,
                                "1. Tap [GUARD] -> pick 315M/433M");
            painter.draw_string({r.left() + 10, r.top() + 110}, ui::font::fixed_5x8, bright, bg,
                                "2. Tap [COPY] & press your keyfob");
            painter.draw_string({r.left() + 10, r.top() + 128}, ui::font::fixed_5x8, cyan, bg,
                                "3. Arm TX -> tap [TX!] or [LOOP]!");
        } else {
            constexpr size_t kVis = 8;
            size_t start = (vault_sel_ >= kVis) ? (vault_sel_ - (kVis - 1)) : 0;
            for (size_t row = 0; row < kVis; ++row) {
                const size_t idx = start + row;
                if (idx >= vault_cnt_) break;
                const auto& it = (*vault_)[idx];
                const int16_t ry = static_cast<int16_t>(r.top() + 42 + row * 20);
                const bool is_sel = (idx == vault_sel_);
                const ui::Color rbg = is_sel ? ui::Color(14, 34, 74) : bg;
                painter.fill_rectangle({r.left() + 6, ry, 228, 18}, rbg);
                if (is_sel) painter.draw_rectangle({r.left() + 6, ry, 228, 18}, gold);

                char ln[46];
                const int32_t mhz = static_cast<int32_t>(it.freq_hz / 1000000LL);
                const int32_t khz = static_cast<int32_t>((it.freq_hz % 1000000LL) / 10000LL);
                std::snprintf(ln, sizeof(ln), "%-14s %3ld.%02ldM %3luK",
                              it.name, static_cast<long>(mhz), static_cast<long>(khz),
                              static_cast<unsigned long>(it.size_kb));
                painter.draw_string({r.left() + 10, static_cast<ui::Coord>(ry + 5)}, ui::font::fixed_5x8,
                                    is_sel ? gold : bright, rbg, ln);
            }
        }
        painter.draw_string({r.left() + 8, r.top() + 212}, ui::font::fixed_5x8, dim, bg,
                            "WHEEL=SELECT | TX 1x / LOOP | ARM?");
        painter.draw_string({r.left() + 8, r.top() + 230}, ui::font::fixed_5x8,
                            status_err_ ? red : gold, bg, status_msg_);
        return;
    }

    // GUARD + COPY->TX TAB
    auto draw_band = [&](int16_t y, const char* title, uint8_t pct, uint8_t pk, bool jam) {
        ui::Rect c{r.left() + 8, y, r.width() - 16, 48};
        painter.fill_rectangle(c, card);
        painter.draw_rectangle(c, jam ? red : ui::Color(24, 62, 136));
        painter.draw_string({c.left() + 6, c.top() + 5}, ui::font::fixed_5x8, jam ? red : gold, card, title);
        ui::Rect br{c.left() + 6, c.top() + 18, c.width() - 56, 11};
        painter.fill_rectangle(br, ui::Color(26, 22, 16));
        int16_t w = static_cast<int16_t>((static_cast<int32_t>(pct) * (br.width() - 2)) / 100);
        ui::Color bc = jam ? red : ((pct >= 52) ? gold : green);
        if (w > 0) painter.fill_rectangle({br.left() + 1, br.top() + 1, w, 9}, bc);
        painter.draw_string({static_cast<ui::Coord>(br.right() + 6), c.top() + 19}, ui::font::fixed_5x8, bc, card,
                            to_string_dec_uint(pct, 3) + "%");
        painter.draw_string({c.left() + 6, c.top() + 34}, ui::font::fixed_5x8, jam ? red : bright, card,
                            jam ? "!! CONTINUOUS JAMMER CARRIER !!"
                                : ("PEAK: " + to_string_dec_uint(pk) + "% | CLICK=NORMAL | >2.5s=JAM"));
    };

    draw_band(r.top() + 26, "315.00M (US CARS / GARAGES / TPMS)", p315_, pk315_, jam315_);
    draw_band(r.top() + 78, "433.92M (EU CARS / GATES / ALARMS)", p433_, pk433_, jam433_);

    // Keyfob Copy->TX Deck Card (y=132..216)
    const ui::Rect kbox{r.left() + 8, r.top() + 132, r.width() - 16, 84};
    painter.fill_rectangle(kbox, card);
    painter.draw_rectangle(kbox, (capturing_ || replaying_) ? cyan : amber);

    char k1[48], k2[48], k3[64];
    std::snprintf(k1, sizeof(k1), "COPY BAND: %-4s | TX:%u  %s",
                  copy_band_lbl(copy_band_), static_cast<unsigned>(tx_cnt_),
                  radio::tx_armed() ? "[ARMED]" : "[SAFE]");
    std::snprintf(k2, sizeof(k2), "ACTIVE FOB: %-18s",
                  has_copied_ ? copied_name_ : "(NONE - TAP COPY)");
    if (has_gps_) {
        char sla[14]{}, slo[14]{};
        fmt_deg(lat_, sla, sizeof(sla), 3);
        fmt_deg(lon_, slo, sizeof(slo), 3);
        std::snprintf(k3, sizeof(k3), "%s:%s,%s  FOBS:%u JAM:%u",
                      live_gps_ ? "GPS" : "HOM", sla, slo,
                      static_cast<unsigned>(fob_clicks_), static_cast<unsigned>(jam_events_));
    } else {
        std::snprintf(k3, sizeof(k3), "CLICKS:%u  JAM ALERTS:%u",
                      static_cast<unsigned>(fob_clicks_), static_cast<unsigned>(jam_events_));
    }
    painter.draw_string({kbox.left() + 6, kbox.top() + 7}, ui::font::fixed_5x8, gold, card, k1);
    painter.draw_string({kbox.left() + 6, kbox.top() + 23}, ui::font::fixed_5x8,
                        has_copied_ ? green : amber, card, k2);
    painter.draw_string({kbox.left() + 6, kbox.top() + 39}, ui::font::fixed_5x8,
                        has_gps_ ? green : bright, card, k3);
    painter.draw_string({kbox.left() + 6, kbox.top() + 55}, ui::font::fixed_5x8, cyan, card,
                        "1:[COPY]+PRESS FOB  2:[TX!] REPLAY");
    painter.draw_string({kbox.left() + 6, kbox.top() + 69}, ui::font::fixed_5x8, dim, card,
                        "WORKS ON OOK/FSK/GARAGE/CAR FOBS!");

    painter.draw_string({r.left() + 8, r.top() + 223}, ui::font::fixed_5x8,
                        status_err_ ? red : gold, bg, status_msg_);
    painter.draw_string({r.left() + 8, r.top() + 239}, ui::font::fixed_5x8, cyan, bg,
                        "TAP [VAULT] FOR ALL COPIES & [ARM?]");
}

AutoGuardView::AutoGuardView(ui::NavigationView& nav) : nav_{nav} {
    add_children({&canvas, &btn_b1, &btn_b2, &btn_b3, &btn_b4, &btn_b5});

    btn_b1.on_select = [this](ui::Button&) {
        if (tab_ == FobTab::GUARD) {
            if (capturing_) stop_copy(false);
            else start_copy();
        } else {
            if (replaying_) stop_replay(true);
            else if (vault_cnt_ > 0 && vault_sel_ < vault_cnt_) {
                const auto& it = vault_[vault_sel_];
                start_replay(it.path, {it.freq_hz, it.sample_rate}, false);
            } else {
                status_err_ = true; status_str_ = "NO COPIED FOB SELECTED"; refresh();
            }
        }
    };

    btn_b2.on_select = [this](ui::Button&) {
        if (tab_ == FobTab::GUARD) {
            if (replaying_) stop_replay(true);
            else if (!active_path_.empty()) start_replay(active_path_, active_meta_, false);
            else {
                status_err_ = true; status_str_ = "TAP [COPY] + PRESS FOB FIRST!"; refresh();
            }
        } else {
            if (replaying_) stop_replay(true);
            else if (vault_cnt_ > 0 && vault_sel_ < vault_cnt_) {
                const auto& it = vault_[vault_sel_];
                start_replay(it.path, {it.freq_hz, it.sample_rate}, true);
            } else {
                status_err_ = true; status_str_ = "COPY A KEYFOB FIRST IN GUARD"; refresh();
            }
        }
    };

    btn_b3.on_select = [this](ui::Button&) {
        if (tab_ == FobTab::GUARD) {
            copy_band_ = static_cast<uint8_t>((copy_band_ + 1u) % 5u);
            update_buttons();
            status_err_ = false;
            status_str_ = std::string("COPY BAND -> ") + copy_band_lbl(copy_band_);
            refresh();
        } else {
            toggle_arm();
        }
    };

    btn_b4.on_select = [this](ui::Button&) {
        if (capturing_) stop_copy(false);
        if (replaying_) stop_replay(true);
        tab_ = (tab_ == FobTab::GUARD) ? FobTab::VAULT : FobTab::GUARD;
        if (tab_ == FobTab::VAULT) scan_vault();
        update_buttons();
        refresh();
    };

    btn_b5.on_select = [this](ui::Button&) {
        if (tab_ == FobTab::VAULT) {
            scan_vault();
            status_err_ = false; status_str_ = "RESCANNED /KEYFOBS/ VAULT";
        } else {
            pk_[0] = pk_[1] = 0; streak_[0] = streak_[1] = 0;
            jam_[0] = jam_[1] = false; fob_clicks_ = 0; jam_events_ = 0;
            status_err_ = false; status_str_ = "COUNTERS CLEARED";
        }
        refresh();
    };

    load_home_gps();
    scan_vault();
    update_buttons();
    enter_guard_rx();
}

AutoGuardView::~AutoGuardView() {
    stop_all();
}

void AutoGuardView::focus() { btn_b1.focus(); }

bool AutoGuardView::on_encoder(const ui::EncoderEvent delta) {
    if (tab_ == FobTab::VAULT && vault_cnt_ > 0) {
        if (delta > 0) vault_sel_ = (vault_sel_ + 1) % vault_cnt_;
        else vault_sel_ = (vault_sel_ == 0) ? (vault_cnt_ - 1) : (vault_sel_ - 1);
        refresh();
        return true;
    }
    return false;
}

void AutoGuardView::load_home_gps() {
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

void AutoGuardView::scan_vault() {
    ensure_directory(u"KEYFOBS");
    vault_.fill(FobEntry{});
    vault_cnt_ = 0;
    for (const auto& entry : std::filesystem::directory_iterator(std::filesystem::path(u"KEYFOBS"), u"*")) {
        if (vault_cnt_ >= MAX_FOBS) break;
        if (!std::filesystem::is_regular_file(entry.status())) continue;
        auto ext = entry.path().extension().string();
        if (ext != ".C16" && ext != ".c16") continue;
        auto full = std::filesystem::path(u"KEYFOBS") / entry.path();
        auto mp = full;
        mp.replace_extension(u".TXT");
        capture_metadata meta{315000000LL, 500000u};
        auto m = read_metadata_file(mp);
        if (m.is_valid()) meta = m.value();

        uint32_t sz_kb = 0;
        File tf{};
        if (!tf.open(full).is_valid()) sz_kb = static_cast<uint32_t>(tf.size() / 1024u);

        auto& it = vault_[vault_cnt_++];
        it.used = true;
        it.path = full;
        std::snprintf(it.name, sizeof(it.name), "%.18s", entry.path().filename().string().c_str());
        it.freq_hz = meta.center_frequency;
        it.sample_rate = meta.sample_rate;
        it.size_kb = sz_kb;
    }
    if (vault_sel_ >= vault_cnt_) vault_sel_ = (vault_cnt_ > 0) ? (vault_cnt_ - 1) : 0;
    if (active_path_.empty() && vault_cnt_ > 0) {
        const auto& latest = vault_[vault_cnt_ - 1];
        active_path_ = latest.path;
        active_meta_ = {latest.freq_hz, latest.sample_rate};
        std::snprintf(copied_name_, sizeof(copied_name_), "%s", latest.name);
    }
}

void AutoGuardView::update_buttons() {
    if (tab_ == FobTab::GUARD) {
        btn_b1.set_text(capturing_ ? "STOP" : "COPY");
        btn_b2.set_text(replaying_ ? "STOP" : "TX!");
        btn_b3.set_text(copy_band_lbl(copy_band_));
        btn_b4.set_text("VAULT");
        btn_b5.set_text("CLR");
    } else {
        btn_b1.set_text(replaying_ ? "STOP" : "TX 1x");
        btn_b2.set_text(replaying_ ? "STOP" : "LOOP");
        btn_b3.set_text(radio::tx_armed() ? "SAFE!" : "ARM?");
        btn_b4.set_text("GUARD");
        btn_b5.set_text("SYNC");
    }
}

void AutoGuardView::stop_all() {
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

void AutoGuardView::enter_guard_rx() {
    stop_all();
    baseband::run_image(portapack::spi_flash::image_tag_capture);
    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(4000000);
    receiver_model.set_baseband_bandwidth(2500000);
    receiver_model.set_lna(32);
    receiver_model.set_vga(24);
    receiver_model.set_rf_amp(false);
    idx_ = 0;
    settle_ = 0;
    receiver_model.set_target_frequency(kGuardFreqs[0]);
    receiver_model.enable();
    audio::set_rate(audio::Rate::Hz_24000);
    audio::output::start();
    update_buttons();
    refresh();
}

void AutoGuardView::start_copy() {
    const int64_t f = kCopyFreqs[copy_band_ % 5u];
    const uint32_t sr = 500000u;

    ensure_directory(u"KEYFOBS");
    auto base = next_filename_matching_pattern(std::filesystem::path(u"KEYFOBS") / u"FOB_????");
    if (base.empty()) {
        status_err_ = true; status_str_ = "SD PATH ERROR"; refresh(); return;
    }

    capture_metadata meta{f, sr, my_lat_, my_lon_, static_cast<uint8_t>(has_live_gps_ ? 8 : 0)};
    if (write_metadata_file(get_metadata_path(base), meta).is_valid()) {
        status_err_ = true; status_str_ = "ERR WRITING FOB .TXT"; refresh(); return;
    }

    auto c16_path = base;
    c16_path.replace_extension(u".C16");
    auto writer = std::make_unique<FileConvertWriter>();
    if (writer->create(c16_path).is_valid()) {
        status_err_ = true; status_str_ = "ERR CREATING FOB .C16"; refresh(); return;
    }

    stop_all();
    baseband::run_image(portapack::spi_flash::image_tag_capture);
    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(sr);
    receiver_model.set_baseband_bandwidth(1750000);
    receiver_model.set_lna(32);
    receiver_model.set_vga(24);
    receiver_model.set_rf_amp(false);
    receiver_model.set_target_frequency(f);
    receiver_model.enable();
    baseband::set_sample_rate(sr, OversampleRate::x8);

    active_path_ = c16_path;
    active_meta_ = meta;
    std::snprintf(copied_name_, sizeof(copied_name_), "%.22s", c16_path.filename().string().c_str());

    capturing_ = true;
    cap_ticks_ = 0;
    capture_thread_ = std::make_unique<CaptureThread>(
        std::move(writer),
        0x4000,
        3,
        []() {
            CaptureThreadDoneMessage msg{};
            EventDispatcher::send_message(msg);
        },
        [](File::Error e) {
            CaptureThreadDoneMessage msg{e.code()};
            EventDispatcher::send_message(msg);
        });

    status_err_ = false;
    status_str_ = std::string("PRESS FOB NOW! REC ") + copied_name_;
    update_buttons();
    refresh();
}

void AutoGuardView::stop_copy(bool auto_done) {
    if (!capturing_) return;
    capture_thread_.reset();
    capturing_ = false;
    log_gps_csv("COPY_FOB", copied_name_, active_meta_.center_frequency);
    scan_vault();
    enter_guard_rx();
    status_err_ = false;
    status_str_ = auto_done
                      ? (std::string("COPIED ") + copied_name_ + " -> TAP [TX!]")
                      : (std::string("SAVED ") + copied_name_ + " READY!");
    refresh();
}

void AutoGuardView::on_capture_done(uint32_t err) {
    if (!capturing_) return;
    capture_thread_.reset();
    capturing_ = false;
    scan_vault();
    enter_guard_rx();
    status_err_ = (err != 0);
    status_str_ = err ? "FOB COPY WRITE ERROR" : (std::string("COPIED ") + copied_name_ + " OK!");
    refresh();
}

void AutoGuardView::start_replay(const std::filesystem::path& path, const capture_metadata& meta, bool loop) {
    if (!radio::tx_armed()) {
        status_err_ = true;
        status_str_ = "TX LOCKED [SAFE] -> VAULT [ARM?]";
        refresh();
        return;
    }
    if (radio::tx_block_reason(meta.center_frequency) != radio::ghost::Block::None) {
        status_err_ = true;
        status_str_ = "BLOCKED BY BANDGUARD";
        refresh();
        return;
    }

    auto reader = std::make_unique<FileConvertReader>();
    if (reader->open(path).is_valid()) {
        status_err_ = true;
        status_str_ = "ERR OPENING COPIED .C16";
        refresh();
        return;
    }

    const auto schedule = replay::select(meta.sample_rate);
    if (!schedule.valid()) {
        status_err_ = true;
        status_str_ = "BAD FOB SAMPLE RATE";
        refresh();
        return;
    }

    stop_all();
    active_path_ = path;
    active_meta_ = meta;
    std::snprintf(copied_name_, sizeof(copied_name_), "%.22s", path.filename().string().c_str());

    baseband::run_image(portapack::spi_flash::image_tag_replay);
    baseband::set_sample_rate(meta.sample_rate, static_cast<OversampleRate>(schedule.total_factor));
    transmitter_model.set_target_frequency(meta.center_frequency);
    transmitter_model.set_sampling_rate(schedule.output_rate);
    transmitter_model.set_baseband_bandwidth(1750000);
    transmitter_model.set_tx_gain(std::min<uint8_t>(28, radio::tx_gain_clamp_db()));
    transmitter_model.set_rf_amp(false);
    transmitter_model.enable();

    if (!radio::tx_active()) {
        enter_guard_rx();
        status_err_ = true;
        status_str_ = "TX BLOCKED BY [SAFE] / GUARD";
        refresh();
        return;
    }

    ready_signal_ = false;
    replaying_ = true;
    loop_tx_ = loop;
    tx_cnt_++;
    replay_thread_ = std::make_unique<ReplayThread>(
        std::move(reader),
        0x4000,
        3,
        &ready_signal_,
        [](uint32_t rc) {
            ReplayThreadDoneMessage msg{rc};
            EventDispatcher::send_message(msg);
        },
        true,
        false);

    log_gps_csv(loop ? "TX_FOB_LOOP" : "TX_FOB", copied_name_, meta.center_frequency);
    status_err_ = false;
    status_str_ = std::string(loop ? "LOOP TX: " : "TX FOB: ") + copied_name_;
    update_buttons();
    refresh();
}

void AutoGuardView::stop_replay(bool resume_rx) {
    replay_thread_.reset();
    transmitter_model.disable();
    replaying_ = false;
    loop_tx_ = false;
    if (resume_rx) {
        enter_guard_rx();
        status_err_ = false;
        status_str_ = "FOB TX DONE -> GUARD LIVE";
        refresh();
    }
}

void AutoGuardView::on_replay_done(uint32_t rc) {
    if (!replaying_) return;
    if (rc == ReplayThread::END_OF_FILE && loop_tx_ && radio::tx_armed()) {
        replay_thread_.reset();
        transmitter_model.disable();
        start_replay(active_path_, active_meta_, true);
        return;
    }
    stop_replay(true);
}

void AutoGuardView::toggle_arm() {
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
        status_str_ = radio::tx_armed() ? "TX ARMED -> READY TO TX FOB!" : "ARM REFUSED";
    }
    update_buttons();
    refresh();
}

void AutoGuardView::log_gps_csv(const char* kind, const char* info, int64_t f) {
    ensure_directory(u"LOGS");
    File file{};
    if (!file.append(u"LOGS/KEYFOB_GPS.CSV").is_valid()) {
        char sla[16] = "0", slo[16] = "0";
        if (has_live_gps_ || has_home_gps_) {
            fmt_deg(my_lat_, sla, sizeof(sla), 5);
            fmt_deg(my_lon_, slo, sizeof(slo), 5);
        }
        char row[110];
        std::snprintf(row, sizeof(row), "%s,%s,%ld,%s,%s\r\n",
                      kind, info, static_cast<long>(f), sla, slo);
        file.write(row, std::strlen(row));
    }
}

void AutoGuardView::on_gps(const GPSPosDataMessage& msg) {
    if (msg.lat != 0.0f || msg.lon != 0.0f) {
        my_lat_ = msg.lat; my_lon_ = msg.lon; has_live_gps_ = true;
    }
}

void AutoGuardView::on_rssi(const RSSIStatistics& st) {
    if (capturing_ || replaying_) return;
    if (settle_ < 2) { settle_++; return; }
    uint8_t pct = static_cast<uint8_t>((static_cast<uint16_t>(st.max) * 100u) / 255u);
    p_[idx_] = pct;
    if (pct > pk_[idx_]) pk_[idx_] = pct;
    flr_[idx_] = static_cast<uint8_t>((static_cast<uint16_t>(flr_[idx_]) * 7u + pct) / 8u);

    const bool high = (pct >= 54 && pct > static_cast<uint8_t>(flr_[idx_] + 18));
    if (high) {
        if (streak_[idx_] < 25) streak_[idx_]++;
        if (streak_[idx_] == 1) fob_clicks_++;
        if (streak_[idx_] >= 8) {
            if (!jam_[idx_]) {
                jam_[idx_] = true;
                jam_events_++;
                log_gps_csv("ROLLJAM", idx_ == 0 ? "315MHz" : "433.9MHz", kGuardFreqs[idx_]);
            }
            baseband::request_audio_beep(1800, 24000, 80);
        }
    } else {
        if (streak_[idx_] > 0) streak_[idx_]--;
        if (streak_[idx_] == 0) jam_[idx_] = false;
    }

    idx_ = idx_ ^ 1u;
    settle_ = 0;
    receiver_model.set_target_frequency(kGuardFreqs[idx_]);
    refresh();
}

void AutoGuardView::on_tick() {
    if (capturing_) {
        if (++cap_ticks_ >= 115) {  // ~2.0s crisp keyfob burst capture
            stop_copy(true);
        }
    }
}

void AutoGuardView::refresh() {
    canvas.set_state(tab_, p_[0], pk_[0], p_[1], pk_[1], jam_[0], jam_[1],
                     fob_clicks_, jam_events_, copy_band_, capturing_, replaying_, loop_tx_,
                     tx_cnt_, copied_name_, !active_path_.empty(),
                     &vault_, vault_cnt_, vault_sel_,
                     has_live_gps_ || has_home_gps_, has_live_gps_, my_lat_, my_lon_,
                     status_str_.c_str(), status_err_);
}

}  // namespace ui::external_app::auto_guard
