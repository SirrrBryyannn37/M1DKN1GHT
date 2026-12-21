/*
 * HORNET-1 Auto Guard - Parking-Lot RollJam / Keyfob-Jammer Alarm & 315/433 MHz Monitor
 */
#include "ui_auto_guard.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "file.hpp"
#include "portapack.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

using namespace portapack;

namespace ui::external_app::auto_guard {

static constexpr int64_t kFreqs[2] = {315000000LL, 433920000LL};

void AutoGuardCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{10, 10, 12};
    const ui::Color gold{255, 192, 0};
    const ui::Color amber{232, 128, 0};
    const ui::Color bright{244, 238, 220};
    const ui::Color dim{128, 112, 72};
    const ui::Color green{0, 224, 128};
    const ui::Color red{255, 58, 48};
    const ui::Color card{16, 15, 13};

    const bool any_jam = jam315_ || jam433_;
    painter.fill_rectangle(r, bg);
    painter.draw_rectangle({r.left() + 2, r.top() + 2, r.width() - 4, r.height() - 4}, any_jam ? red : amber);

    const ui::Color hbg = any_jam ? ui::Color(112, 16, 12) : ui::Color(14, 52, 28);
    painter.fill_rectangle({r.left() + 3, r.top() + 3, r.width() - 6, 18}, hbg);
    painter.draw_string({r.left() + 8, r.top() + 7}, ui::font::fixed_5x8, any_jam ? red : green, hbg,
                        any_jam ? "!! ROLLJAM / JAMMER DETECTED !!" : "PARKING LOT SAFE - NO JAMMER");

    painter.draw_string({r.left() + 8, r.top() + 26}, ui::Style{ui::font::fixed_8x16, bg, any_jam ? red : green},
                        any_jam ? "CHECK YOUR DOORS!" : "KEYFOB BANDS CLEAN");

    auto draw_band_card = [&](int16_t y, const char* title, const char* sub, uint8_t pct, uint8_t pk, bool jam) {
        ui::Rect c{r.left() + 8, y, r.width() - 16, 62};
        painter.fill_rectangle(c, card);
        painter.draw_rectangle(c, jam ? red : ui::Color(68, 52, 22));
        painter.draw_string({c.left() + 6, c.top() + 5}, ui::font::fixed_5x8, jam ? red : gold, card, title);
        painter.draw_string({c.left() + 6, c.top() + 17}, ui::font::fixed_5x8, dim, card, sub);
        ui::Rect br{c.left() + 6, c.top() + 30, c.width() - 60, 12};
        painter.fill_rectangle(br, ui::Color(26, 22, 16));
        int16_t w = static_cast<int16_t>((static_cast<int32_t>(pct) * (br.width() - 2)) / 100);
        ui::Color bc = jam ? red : ((pct >= 52) ? gold : green);
        if (w > 0) painter.fill_rectangle({br.left() + 1, br.top() + 1, w, 10}, bc);
        painter.draw_string({static_cast<ui::Coord>(br.right() + 6), c.top() + 32}, ui::font::fixed_5x8, bc, card,
                            to_string_dec_uint(pct, 3) + "%");
        painter.draw_string({c.left() + 6, c.top() + 47}, ui::font::fixed_5x8, jam ? red : bright, card,
                            jam ? "STATUS: CONTINUOUS JAM CARRIER!"
                                : ("STATUS: NORMAL | BEST: " + to_string_dec_uint(pk) + "%"));
    };

    draw_band_card(r.top() + 48, "315.0 MHz (US CARS / GARAGES)", "Ford, GM, Toyota, Honda, Tesla, TPMS",
                   p315_, pk315_, jam315_);
    draw_band_card(r.top() + 116, "433.9 MHz (EU CARS / ALARMS)", "Euro/Aftermarket Fobs, Gates, TPMS",
                   p433_, pk433_, jam433_);

    painter.draw_string({r.left() + 8, r.top() + 188}, ui::font::fixed_5x8, bright, bg,
                        "FOB CLICKS: " + to_string_dec_uint(fob_clicks_) +
                        "   JAM ALERTS: " + to_string_dec_uint(jam_events_));
    painter.draw_string({r.left() + 8, r.top() + 204}, ui::font::fixed_5x8, dim, bg,
                        "Short press = Normal | >2.5s = RollJam");
    painter.draw_string({r.left() + 8, r.top() + 220}, ui::font::fixed_5x8, green, bg,
                        logging_ ? "SAVING -> /LOGS/AUTO_GUARD.CSV"
                                 : "[SAFE] 100% PASSIVE LISTEN-ONLY");
    painter.draw_string({r.left() + 8, r.top() + 236}, ui::font::fixed_5x8, gold, bg,
                        audio_on_ ? "AUDIO SIREN: ARMED ON JAM" : "AUDIO SIREN: MUTED");
}

AutoGuardView::AutoGuardView(ui::NavigationView& nav)
    : nav_{nav} {
    baseband::run_image(portapack::spi_flash::image_tag_capture);
    add_children({&canvas, &btn_aud, &btn_log, &btn_clr});

    btn_aud.on_select = [this](ui::Button&) {
        audio_on_ = !audio_on_;
        btn_aud.set_text(audio_on_ ? "ALARM ON" : "MUTED");
        if (!audio_on_) baseband::request_beep_stop();
        refresh();
    };
    btn_log.on_select = [this](ui::Button&) {
        logging_ = !logging_;
        btn_log.set_text(logging_ ? "SAV*" : "SAVE");
        refresh();
    };
    btn_clr.on_select = [this](ui::Button&) {
        pk_[0] = pk_[1] = 0; streak_[0] = streak_[1] = 0;
        jam_[0] = jam_[1] = false; fob_clicks_ = 0; jam_events_ = 0;
        refresh();
    };

    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(4000000);
    receiver_model.set_baseband_bandwidth(2500000);
    receiver_model.set_target_frequency(kFreqs[0]);
    receiver_model.enable();

    audio::set_rate(audio::Rate::Hz_24000);
    audio::output::start();
    refresh();
}

AutoGuardView::~AutoGuardView() {
    baseband::request_beep_stop();
    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();
}

void AutoGuardView::focus() { btn_aud.focus(); }

void AutoGuardView::on_rssi(const RSSIStatistics& st) {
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
                if (logging_) {
                    ensure_directory(u"LOGS");
                    File f{};
                    if (!f.append(u"LOGS/AUTO_GUARD.CSV").is_valid()) {
                        std::string ln = std::string(idx_ == 0 ? "315MHz," : "433.9MHz,") +
                                         to_string_dec_uint(pct) + "%,ROLLJAM_ALERT\r\n";
                        f.write(ln.data(), ln.size());
                    }
                }
            }
            if (audio_on_) baseband::request_audio_beep(1800, 24000, 80);
        }
    } else {
        if (streak_[idx_] > 0) streak_[idx_]--;
        if (streak_[idx_] == 0) jam_[idx_] = false;
    }

    idx_ = idx_ ^ 1u;
    settle_ = 0;
    receiver_model.set_target_frequency(kFreqs[idx_]);
    refresh();
}

void AutoGuardView::refresh() {
    canvas.set_state(p_[0], pk_[0], p_[1], pk_[1], jam_[0], jam_[1],
                     fob_clicks_, jam_events_, audio_on_, logging_);
}

}  // namespace ui::external_app::auto_guard
