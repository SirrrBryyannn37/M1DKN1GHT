/*
 * ARMED-GHOST-v9 RfSentry - Unattended RF Tripwire & Burst Timeline Logger
 */
#include "ui_rf_sentry.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "file.hpp"
#include "file_path.hpp"
#include "portapack.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

using namespace portapack;

namespace ui::external_app::rf_sentry {

static constexpr int64_t kSentryFreqs[9] = {
    315000000LL, 433920000LL, 836000000LL, 880000000LL,
    915000000LL, 1280000000LL, 1575420000LL, 2437000000LL, 5800000000LL};

void SentryCanvas::set_state(const std::array<uint8_t, TRACE_PTS>* trace,
                             const std::array<uint8_t, TRACE_PTS>* triggers,
                             uint8_t floor_db, uint8_t thresh_db,
                             uint8_t live_db, uint8_t peak_db,
                             bool armed, bool tripped, uint32_t event_cnt) {
    trace_ = trace;
    triggers_ = triggers;
    floor_db_ = floor_db;
    thresh_db_ = thresh_db;
    live_db_ = live_db;
    peak_db_ = peak_db;
    armed_ = armed;
    tripped_ = tripped;
    event_cnt_ = event_cnt;
    set_dirty();
}

void SentryCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg(6, 9, 16);
    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, tripped_ ? ui::Color(255, 58, 48) : (armed_ ? ui::Color(28, 136, 255) : ui::Color(48, 72, 118)));

    // Header stats
    std::string top = "LIVE:" + to_string_dec_uint(live_db_, 3) +
                      " FLR:" + to_string_dec_uint(floor_db_, 3) +
                      " THR:" + to_string_dec_uint(thresh_db_, 3) +
                      " PK:" + to_string_dec_uint(peak_db_, 3);
    painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(r.top() + 5)},
                        ui::font::fixed_5x8, tripped_ ? ui::Color(255, 72, 62) : ui::Color(92, 212, 255), bg, top);

    // Plot area (228 x 154)
    const int16_t gx = static_cast<int16_t>(r.left() + 6);
    const int16_t gy = static_cast<int16_t>(r.top() + 18);
    const int16_t gw = 228;
    const int16_t gh = 154;
    painter.fill_rectangle({gx, gy, gw, gh}, ui::Color(10, 16, 30));
    painter.draw_rectangle({gx, gy, gw, gh}, ui::Color(24, 62, 136));

    // Horizontal grid lines
    for (int16_t g = 1; g < 4; ++g) {
        painter.draw_hline({static_cast<ui::Coord>(gx + 1), static_cast<ui::Coord>(gy + (gh * g) / 4)}, gw - 2, ui::Color(16, 32, 68));
    }

    auto y_for_db = [&](uint8_t val) -> int16_t {
        int32_t v = val;
        return static_cast<int16_t>(gy + gh - 2 - (v * (gh - 4)) / 255);
    };

    // Trace bars across 114 x 2px columns (M1DKN1GHT Cobalt -> Ice Cyan, Crimson on trip)
    if (trace_ && triggers_) {
        for (size_t i = 0; i < TRACE_PTS; ++i) {
            uint8_t db = (*trace_)[i];
            bool trig = ((*triggers_)[i] != 0);
            int16_t ytop = y_for_db(db);
            int16_t bh = static_cast<int16_t>((gy + gh - 2) - ytop);
            if (bh > 0) {
                uint8_t cr = trig ? 255 : static_cast<uint8_t>(18 + (i * 74) / (TRACE_PTS - 1));
                uint8_t cg = trig ? 58  : static_cast<uint8_t>(104 + (i * 116) / (TRACE_PTS - 1));
                uint8_t cb = trig ? 48  : 255;
                painter.fill_rectangle({static_cast<ui::Coord>(gx + static_cast<int16_t>(i) * 2), ytop, 2, bh}, ui::Color(cr, cg, cb));
            }
        }
    }

    // Baseline & tripwire threshold lines
    int16_t fy = y_for_db(floor_db_);
    int16_t ty = y_for_db(thresh_db_);
    painter.draw_hline({static_cast<ui::Coord>(gx + 1), fy}, gw - 2, ui::Color(92, 212, 255));
    painter.draw_hline({static_cast<ui::Coord>(gx + 1), ty}, gw - 2, ui::Color(255, 58, 48));

    // Bottom legend
    painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(r.bottom() - 12)},
                        ui::font::fixed_5x8, ui::Color(92, 212, 255), bg,
                        "CYAN=FLOOR  RED=TRIPWIRE  EV:" + to_string_dec_uint(event_cnt_));
}

RfSentryView::RfSentryView(ui::NavigationView& nav)
    : nav_{nav} {
    baseband::run_image(portapack::spi_flash::image_tag_capture);

    add_children({
        &field_frequency,
        &field_lna,
        &field_vga,
        &field_amp,
        &lbl_m,
        &field_margin,
        &field_preset,
        &txt_ev,
        &canvas,
        &txt_status,
        &btn_arm,
        &btn_calib,
        &btn_hunt,
        &btn_beep,
        &btn_clr,
    });

    lbl_m.set_style(ui::Theme::getInstance()->fg_light);
    txt_ev.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_status.set_style(ui::Theme::getInstance()->fg_cyan);

    field_preset.set_selected_index(1, false);
    if (!settings_.loaded()) {
        field_frequency.set_value(433920000LL);
        field_lna.set_value(32);
        field_vga.set_value(32);
    }
    field_frequency.set_step(10000);
    field_margin.set_value(10);

    ensure_directory(logs_dir);
    log_file_.append(logs_dir / u"RF_SENTRY.TXT");

    field_preset.on_change = [this](size_t idx, ui::OptionsField::value_t) { apply_preset(idx); };
    field_margin.on_change = [this](int32_t v) { margin_db_ = static_cast<uint8_t>(v); };

    btn_arm.on_select = [this](ui::Button&) {
        armed_ = !armed_;
        btn_arm.set_text(armed_ ? "ARMED" : "PAUSED");
        txt_status.set(armed_ ? "ARMED: WATCHING FOR RF BURSTS" : "SENTRY PAUSED");
    };
    btn_calib.on_select = [this](ui::Button&) { calibrate_floor(); };
    btn_hunt.on_select = [this](ui::Button&) { handoff_geiger(); };
    btn_beep.on_select = [this](ui::Button&) {
        beep_ = !beep_;
        btn_beep.set_text(beep_ ? "BEEP" : "MUTE");
        if (!beep_) baseband::request_beep_stop();
    };
    btn_clr.on_select = [this](ui::Button&) {
        trace_.fill(0);
        triggers_.fill(0);
        peak_db_ = 0;
        events_ = 0;
        tripped_ = false;
        txt_ev.set("EVENTS: 0");
        txt_status.set("TIMELINE CLEARED");
    };

    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(4000000);
    receiver_model.set_baseband_bandwidth(1750000);
    receiver_model.set_target_frequency(field_frequency.value());
    audio::set_rate(audio::Rate::Hz_24000);
    audio::output::start();
    receiver_model.enable();
}

RfSentryView::~RfSentryView() {
    baseband::request_beep_stop();
    receiver_model.disable();
    audio::output::stop();
    baseband::shutdown();
}

void RfSentryView::focus() {
    btn_calib.focus();
}

void RfSentryView::apply_preset(size_t idx) {
    if (idx >= 9) idx = 1;
    field_frequency.set_value(kSentryFreqs[idx]);
    receiver_model.set_target_frequency(kSentryFreqs[idx]);
    peak_db_ = 0;
    txt_status.set("TUNED: " + to_string_short_freq(kSentryFreqs[idx]));
}

void RfSentryView::handoff_geiger() {
    ensure_directory(u"SETTINGS");
    File f{};
    if (!f.create(u"SETTINGS/GEIGER.TGT").is_valid()) {
        char line[64];
        std::snprintf(line, sizeof(line), "RF,%lld,SENTRY TRIP\r\n",
                      static_cast<long long>(field_frequency.value()));
        f.write(line, std::strlen(line));
    }
    txt_status.set("HUNTING IN RF GEIGER...");
    ui::request_deferred_app_launch("rf_geiger");
}

void RfSentryView::calibrate_floor() {
    floor_db_ = (live_db_ > 4) ? live_db_ : 16;
    peak_db_ = live_db_;
    tripped_ = false;
    txt_status.set("FLOOR LOCKED AT " + to_string_dec_uint(floor_db_) + " RSSI");
}

void RfSentryView::on_rssi_stats(const RSSIStatistics& stats) {
    live_db_ = stats.max;
    if (live_db_ > peak_db_) peak_db_ = live_db_;

    if (++div_ < 2) return;
    div_ = 0;

    uint8_t thresh = static_cast<uint8_t>(std::min<uint16_t>(255, static_cast<uint16_t>(floor_db_) + margin_db_));
    bool now_trip = armed_ && (live_db_ >= thresh);

    if (now_trip && !tripped_) {
        events_++;
        txt_ev.set("EVENTS: " + to_string_dec_uint(events_));
        txt_status.set("BURST! " + to_string_short_freq(field_frequency.value()) + " R:" + to_string_dec_uint(live_db_));
        log_file_.write_entry(rtc_time::now(), "TRIP " + to_string_short_freq(field_frequency.value()) +
                              " LIVE:" + to_string_dec_uint(live_db_) + " FLR:" + to_string_dec_uint(floor_db_));
        if (beep_) baseband::request_audio_beep(1600, 24000, 50);
    }
    tripped_ = now_trip;

    for (size_t i = 0; i + 1 < TRACE_PTS; ++i) {
        trace_[i] = trace_[i + 1];
        triggers_[i] = triggers_[i + 1];
    }
    trace_[TRACE_PTS - 1] = live_db_;
    triggers_[TRACE_PTS - 1] = now_trip ? 1 : 0;

    canvas.set_state(&trace_, &triggers_, floor_db_, thresh, live_db_, peak_db_, armed_, tripped_, events_);
}

}  // namespace ui::external_app::rf_sentry
