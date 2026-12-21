/*
 * ARMED-GHOST-v7 RF Radar Implementation (Zero-Float 360-deg Polar Scope)
 */
#include "ui_rf_radar.hpp"
#include "portapack.hpp"
#include "audio.hpp"

using namespace portapack;

namespace ui::external_app::rf_radar {

static constexpr int64_t kRadarPresetFreqs[9] = {
    315000000LL,
    433920000LL,
    915000000LL,
    1090000000LL,
    162550000LL,
    462675000LL,
    155475000LL,
    2437000000LL,
    5800000000LL,
};

// Fixed-point sin/cos table scaled by 1000 for 0..350 deg (10-deg steps; 0 deg = North/Up)
static constexpr int16_t SIN10[36] = {
    0, 174, 342, 500, 643, 766, 866, 940, 985,
    1000, 985, 940, 866, 766, 643, 500, 342, 174,
    0, -174, -342, -500, -643, -766, -866, -940, -985,
    -1000, -985, -940, -866, -766, -643, -500, -342, -174
};
static constexpr int16_t COS10[36] = {
    1000, 985, 940, 866, 766, 643, 500, 342, 174,
    0, -174, -342, -500, -643, -766, -866, -940, -985,
    -1000, -985, -940, -866, -766, -643, -500, -342, -174,
    0, 174, 342, 500, 643, 766, 866, 940, 985
};

static std::string int_to_str(int32_t v) {
    if (v == 0) return "0";
    bool neg = v < 0;
    uint32_t u = neg ? static_cast<uint32_t>(-v) : static_cast<uint32_t>(v);
    char buf[16];
    size_t n = 0;
    while (u > 0 && n < sizeof(buf)) {
        buf[n++] = static_cast<char>('0' + (u % 10));
        u /= 10;
    }
    std::string out;
    if (neg) out.push_back('-');
    while (n > 0) out.push_back(buf[--n]);
    return out;
}

static void draw_line_pts(ui::Painter& painter, int16_t x0, int16_t y0, int16_t x1, int16_t y1, ui::Color col, int16_t thick = 1) {
    int16_t dx = x1 > x0 ? (x1 - x0) : (x0 - x1);
    int16_t dy = y1 > y0 ? (y1 - y0) : (y0 - y1);
    int16_t sx = x0 < x1 ? 1 : -1;
    int16_t sy = y0 < y1 ? 1 : -1;
    int16_t err = dx - dy;
    for (int i = 0; i < 160; ++i) {
        painter.fill_rectangle({x0, y0, thick, thick}, col);
        if (x0 == x1 && y0 == y1) break;
        int16_t e2 = err * 2;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx)  { err += dx; y0 += sy; }
    }
}

static void draw_ring(ui::Painter& painter, int16_t cx, int16_t cy, int16_t r, ui::Color col) {
    for (size_t i = 0; i < 36; ++i) {
        int16_t x0 = cx + (r * SIN10[i]) / 1000;
        int16_t y0 = cy - (r * COS10[i]) / 1000;
        size_t j = (i + 1) % 36;
        int16_t x1 = cx + (r * SIN10[j]) / 1000;
        int16_t y1 = cy - (r * COS10[j]) / 1000;
        draw_line_pts(painter, x0, y0, x1, y1, col, 1);
    }
}

void RadarScopeCanvas::clear_plot() {
    sector_db_.fill(-1);
    peak_sector_ = 0;
    peak_db_ = -1;
    has_peak_ = false;
    set_dirty();
}

void RadarScopeCanvas::set_sector_db(size_t sector, int16_t db_val) {
    if (sector < 36) {
        if (db_val > sector_db_[sector] || sector_db_[sector] < 0) {
            sector_db_[sector] = db_val;
        } else {
            // Smooth decay toward live reading
            sector_db_[sector] = static_cast<int16_t>((sector_db_[sector] * 3 + db_val) / 4);
        }
        set_dirty();
    }
}

void RadarScopeCanvas::set_cursor_sector(size_t sector) {
    cursor_sector_ = sector % 36;
    set_dirty();
}

void RadarScopeCanvas::set_peak(size_t sector, int16_t db_val) {
    peak_sector_ = sector % 36;
    peak_db_ = db_val;
    has_peak_ = true;
    set_dirty();
}

void RadarScopeCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    painter.fill_rectangle(r, ui::Color(6, 12, 10));
    painter.draw_rectangle(r, ui::Color(0, 140, 100));

    const int16_t cx = r.left() + r.width() / 2;
    const int16_t cy = r.top() + r.height() / 2;
    const int16_t max_r = 68;

    // Radar concentric rings & compass crosshairs
    draw_ring(painter, cx, cy, 22, ui::Color(16, 68, 44));
    draw_ring(painter, cx, cy, 45, ui::Color(16, 82, 52));
    draw_ring(painter, cx, cy, max_r, ui::Color(0, 150, 90));
    painter.draw_hline({cx - max_r, cy}, max_r * 2 + 1, ui::Color(14, 58, 38));
    painter.draw_vline({cx, cy - max_r}, max_r * 2 + 1, ui::Color(14, 58, 38));

    // Plot measured 36-sector polar lobe from raw RSSI (0..255)
    for (size_t i = 0; i < 36; ++i) {
        int16_t val = sector_db_[i];
        if (val < 0) continue;
        int32_t norm = val;
        if (norm < 8) norm = 8;
        if (norm > 255) norm = 255;
        int16_t rad = static_cast<int16_t>((norm * max_r) / 255);
        int16_t px = cx + (rad * SIN10[i]) / 1000;
        int16_t py = cy - (rad * COS10[i]) / 1000;
        ui::Color dot_col = ui::Color::green();
        if (val >= 150) dot_col = ui::Color::red();
        else if (val >= 95) dot_col = ui::Color::yellow();
        draw_line_pts(painter, cx, cy, px, py, ui::Color(0, 95, 55), 1);
        painter.fill_rectangle({static_cast<int16_t>(px - 2), static_cast<int16_t>(py - 2), 5, 5}, dot_col);
    }

    // Current antenna pointing sweep beam (bright cyan)
    int16_t sx = cx + (max_r * SIN10[cursor_sector_]) / 1000;
    int16_t sy = cy - (max_r * COS10[cursor_sector_]) / 1000;
    draw_line_pts(painter, cx, cy, sx, sy, ui::Color::cyan(), 2);

    // Peak locked bearing vector arrow (bright red/yellow)
    if (has_peak_ && peak_db_ > 0) {
        int16_t lx = cx + (max_r * SIN10[peak_sector_]) / 1000;
        int16_t ly = cy - (max_r * COS10[peak_sector_]) / 1000;
        draw_line_pts(painter, cx, cy, lx, ly, ui::Color::red(), 2);
        painter.fill_rectangle({static_cast<int16_t>(lx - 3), static_cast<int16_t>(ly - 3), 7, 7}, ui::Color::yellow());
    }

    // Center crosshair dot
    painter.fill_rectangle({static_cast<int16_t>(cx - 2), static_cast<int16_t>(cy - 2), 5, 5}, ui::Color::white());
}

RfRadarView::RfRadarView(ui::NavigationView& nav) : nav_{nav} {
    add_children({
        &field_freq,
        &lbl_amp,
        &field_amp,
        &lbl_lna,
        &field_lna,
        &lbl_vga,
        &field_vga,
        &field_preset,
        &field_mode,
        &canvas_radar,
        &text_telemetry,
        &text_bearing,
        &text_prox,
        &btn_ccw,
        &btn_cw,
        &btn_clear,
        &btn_ping,
    });

    lbl_amp.set_style(ui::Theme::getInstance()->fg_light);
    lbl_lna.set_style(ui::Theme::getInstance()->fg_light);
    lbl_vga.set_style(ui::Theme::getInstance()->fg_light);
    text_telemetry.set_style(ui::Theme::getInstance()->fg_cyan);
    text_bearing.set_style(ui::Theme::getInstance()->fg_yellow);
    text_prox.set_style(ui::Theme::getInstance()->fg_green);

    canvas_radar.clear_plot();

    field_freq.on_change = [this](rf::Frequency f) {
        apply_freq(f);
    };
    field_freq.on_edit = [this]() {
        auto new_view = nav_.push<ui::FrequencyKeypadView>(freq_hz_);
        new_view->on_changed = [this](rf::Frequency f) {
            field_freq.set_value(f);
            apply_freq(f);
        };
    };

    field_preset.on_change = [this](size_t, ui::OptionsField::value_t v) {
        size_t idx = (v >= 0 && v < 9) ? static_cast<size_t>(v) : 1;
        int64_t hz = kRadarPresetFreqs[idx];
        field_freq.set_value(hz);
        apply_freq(hz);
    };

    field_mode.on_change = [this](size_t, ui::OptionsField::value_t v) {
        auto_sweep_ = (v == 1);
    };

    btn_ccw.on_select = [this](ui::Button&) { step_bearing(-1); };
    btn_cw.on_select = [this](ui::Button&) { step_bearing(1); };
    btn_clear.on_select = [this](ui::Button&) { reset_radar(); };
    btn_ping.on_select = [this](ui::Button&) {
        audio_ping_ = !audio_ping_;
        ping_div_ = 0;
        btn_ping.set_text(audio_ping_ ? "BEEP:1" : "BEEP:0");
        if (!audio_ping_) baseband::request_beep_stop();
    };

    field_preset.set_selected_index(1, false);  // 433.92 MHz default
    if (!settings_.loaded()) {
        field_lna.set_value(24);
        field_vga.set_value(24);
        field_amp.set_value(0);
    } else {
        freq_hz_ = receiver_model.target_frequency();
    }
    field_freq.set_value(freq_hz_);
    start_rx_engine();
}

RfRadarView::~RfRadarView() {
    baseband::request_beep_stop();
    receiver_model.disable();
    audio::output::stop();
    baseband::shutdown();
}

void RfRadarView::focus() {
    btn_cw.focus();
}

bool RfRadarView::on_encoder(const ui::EncoderEvent delta) {
    step_bearing(delta > 0 ? 1 : -1);
    return true;
}

void RfRadarView::start_rx_engine() {
    receiver_model.disable();
    audio::output::stop();
    baseband::shutdown();
    baseband::run_image(portapack::spi_flash::image_tag_capture);
    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(4000000);
    receiver_model.set_baseband_bandwidth(1750000);
    receiver_model.set_target_frequency(freq_hz_);
    audio::set_rate(audio::Rate::Hz_24000);
    audio::output::start();
    receiver_model.enable();
}

void RfRadarView::apply_freq(int64_t hz) {
    if (hz < 1000000LL) hz = 1000000LL;
    if (hz > 6000000000LL) hz = 6000000000LL;
    freq_hz_ = hz;
    receiver_model.set_target_frequency(freq_hz_);
    reset_radar();
}

void RfRadarView::step_bearing(int32_t delta_steps) {
    int32_t next = (static_cast<int32_t>(cur_sector_) + delta_steps) % 36;
    if (next < 0) next += 36;
    cur_sector_ = static_cast<size_t>(next);
    canvas_radar.set_cursor_sector(cur_sector_);
    update_readouts();
}

void RfRadarView::reset_radar() {
    best_db_ = 0;
    best_sector_ = 0;
    ping_div_ = 0;
    canvas_radar.clear_plot();
    canvas_radar.set_cursor_sector(cur_sector_);
    update_readouts();
}

void RfRadarView::on_rssi_stats(const RSSIStatistics& stats) {
    live_db_ = static_cast<int16_t>(stats.max);
    if (auto_sweep_) {
        if (++tick_div_ >= 3) {
            tick_div_ = 0;
            cur_sector_ = (cur_sector_ + 1) % 36;
            canvas_radar.set_cursor_sector(cur_sector_);
        }
    }
    canvas_radar.set_sector_db(cur_sector_, live_db_);
    if (live_db_ > best_db_) {
        best_db_ = live_db_;
        best_sector_ = cur_sector_;
        canvas_radar.set_peak(best_sector_, best_db_);
    }
    if (audio_ping_ && live_db_ >= 55) {
        uint8_t period = (live_db_ >= 150) ? 1 : (live_db_ >= 105) ? 2 : (live_db_ >= 75) ? 4 : 6;
        if (++ping_div_ >= period) {
            ping_div_ = 0;
            int32_t tone = 450 + ((static_cast<int32_t>(live_db_) - 50) * 1850) / 205;
            if (tone < 450) tone = 450;
            if (tone > 2300) tone = 2300;
            baseband::request_audio_beep(tone, 24000, 45);
        }
    } else {
        ping_div_ = 0;
    }
    update_readouts();
}

void RfRadarView::update_readouts() {
    text_telemetry.set("RSSI: " + int_to_str(live_db_) + " | Pk: " + int_to_str(best_db_));
    text_bearing.set("Dir: " + int_to_str(static_cast<int32_t>(cur_sector_ * 10)) +
                     " deg | Lock: " + int_to_str(static_cast<int32_t>(best_sector_ * 10)) + " deg");
    if (live_db_ >= 150) {
        text_prox.set("PROX: [!!! TARGET LOCK !!!]");
        text_prox.set_style(ui::Theme::getInstance()->fg_red);
    } else if (live_db_ >= 100) {
        text_prox.set("PROX: [HOT - APPROACHING]");
        text_prox.set_style(ui::Theme::getInstance()->fg_yellow);
    } else if (live_db_ >= 60) {
        text_prox.set("PROX: [WARM - SIGNAL SEEN]");
        text_prox.set_style(ui::Theme::getInstance()->fg_cyan);
    } else {
        text_prox.set("PROX: [COLD - SWEEP ANT]");
        text_prox.set_style(ui::Theme::getInstance()->fg_green);
    }
}

}  // namespace ui::external_app::rf_radar
