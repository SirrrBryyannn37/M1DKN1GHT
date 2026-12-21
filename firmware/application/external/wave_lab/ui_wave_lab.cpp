/*
 * ARMED-GHOST-v8 WaveLab - Live Sub-GHz Digital Oscilloscope Implementation
 */
#include "ui_wave_lab.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "portapack.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

using namespace portapack;

namespace ui::external_app::wave_lab {

static constexpr uint16_t kZoomUsPerPx[6] = {10, 25, 50, 100, 250, 500};
static constexpr int64_t kPresetFreqs[9] = {
    300000000LL,
    315000000LL,
    318000000LL,
    345000000LL,
    390000000LL,
    418000000LL,
    433920000LL,
    868350000LL,
    915000000LL,
};

/* ScopeCanvas ***********************************************************/

void ScopeCanvas::set_trace(const int32_t* pulses, size_t count, uint16_t us_per_px, bool held) {
    pulses_ = pulses;
    count_ = count;
    us_per_px_ = (us_per_px == 0) ? 50 : us_per_px;
    held_ = held;
    set_dirty();
}

void ScopeCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg(5, 10, 14);
    const ui::Color grid_col(16, 40, 54);
    const ui::Color lane_div(28, 72, 92);

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, held_ ? ui::Color::yellow() : ui::Color(0, 130, 160));

    // Vertical timebase graticule (every 40 px = 6 divisions across 240 px)
    for (int16_t gx = 40; gx < r.width(); gx = static_cast<int16_t>(gx + 40)) {
        painter.draw_vline({static_cast<ui::Coord>(r.left() + gx), static_cast<ui::Coord>(r.top() + 1)},
                           r.height() - 2, grid_col);
    }

    // 4 stacked square-wave trace lanes (42 px each)
    const int16_t lane_h = 42;
    for (int lane = 0; lane < 4; ++lane) {
        int16_t ly = static_cast<int16_t>(r.top() + lane * lane_h);
        if (lane > 0) {
            painter.draw_hline({static_cast<ui::Coord>(r.left() + 1), ly}, r.width() - 2, lane_div);
        }
        // Baseline dotted guide
        painter.draw_hline({static_cast<ui::Coord>(r.left() + 1), static_cast<int16_t>(ly + 32)},
                           r.width() - 2, ui::Color(12, 28, 38));
        char tag[3] = {'T', static_cast<char>('1' + lane), '\0'};
        painter.draw_string({static_cast<ui::Coord>(r.left() + 3), static_cast<ui::Coord>(ly + 2)},
                            ui::font::fixed_5x8, ui::Color(70, 130, 150), bg, tag);
    }

    // Corner time-per-division badge (40 px per division)
    uint32_t div_us = static_cast<uint32_t>(us_per_px_) * 40u;
    std::string div_str = (div_us >= 1000)
                              ? (to_string_dec_uint(div_us / 1000) + "ms/div")
                              : (to_string_dec_uint(div_us) + "us/div");
    painter.draw_string({static_cast<ui::Coord>(r.right() - static_cast<int>(div_str.size()) * 5 - 3),
                         static_cast<ui::Coord>(r.top() + 2)},
                        ui::font::fixed_5x8, ui::Color::cyan(), bg, div_str);

    if (!pulses_ || count_ == 0) {
        painter.draw_string({static_cast<ui::Coord>(r.left() + 52), static_cast<ui::Coord>(r.top() + 78)},
                            ui::font::fixed_5x8, ui::Color(90, 160, 180), bg,
                            "PRESS KEYFOB / SENSOR...");
        return;
    }

    // Render crisp square-wave HIGH/LOW pulses across the 4 lanes (total 4 * 236 = 944 px)
    const int16_t left_x = static_cast<int16_t>(r.left() + 2);
    const int16_t lane_w = static_cast<int16_t>(r.width() - 4);
    int32_t total_px = 0;
    const int32_t max_total_px = static_cast<int32_t>(lane_w) * 4;
    bool prev_high = false;
    bool have_prev = false;
    uint32_t rem_us = 0;

    for (size_t i = 0; i < count_ && total_px < max_total_px; ++i) {
        int32_t raw = pulses_[i];
        bool high = (raw >= 0);
        uint32_t dur_us = static_cast<uint32_t>(high ? raw : -raw);
        if (dur_us > 25000) dur_us = 25000;  // Cap long inter-frame gap visually

        uint32_t total_us = dur_us + rem_us;
        int32_t seg_px = static_cast<int32_t>(total_us / us_per_px_);
        rem_us = total_us % us_per_px_;
        if (seg_px < 1) seg_px = 1;

        // Draw crisp vertical transition edge when level changes
        if (have_prev && high != prev_high) {
            int lane = total_px / lane_w;
            int16_t x = static_cast<int16_t>(left_x + (total_px % lane_w));
            int16_t y_hi = static_cast<int16_t>(r.top() + lane * lane_h + 10);
            painter.draw_vline({x, y_hi}, 23, ui::Color::cyan());
        }

        int32_t drawn = 0;
        while (drawn < seg_px && total_px < max_total_px) {
            int lane = total_px / lane_w;
            int16_t lx = static_cast<int16_t>(total_px % lane_w);
            int16_t avail = static_cast<int16_t>(lane_w - lx);
            int16_t chunk = (seg_px - drawn < avail) ? static_cast<int16_t>(seg_px - drawn) : avail;

            int16_t y_hi = static_cast<int16_t>(r.top() + lane * lane_h + 10);
            int16_t y_lo = static_cast<int16_t>(r.top() + lane * lane_h + 32);

            if (high) {
                // Bright phosphor green pulse top + subtle vertical fill tint
                painter.fill_rectangle({static_cast<ui::Coord>(left_x + lx), static_cast<ui::Coord>(y_hi + 2), chunk, 20},
                                       ui::Color(8, 52, 24));
                painter.fill_rectangle({static_cast<ui::Coord>(left_x + lx), y_hi, chunk, 2},
                                       ui::Color(60, 255, 120));
            } else {
                painter.fill_rectangle({static_cast<ui::Coord>(left_x + lx), y_lo, chunk, 2},
                                       ui::Color(0, 140, 175));
            }

            total_px += chunk;
            drawn += chunk;
        }

        prev_high = high;
        have_prev = true;
    }
}

/* WaveLabView ***********************************************************/

WaveLabView::WaveLabView(ui::NavigationView& nav)
    : nav_{nav} {
    baseband::run_image(portapack::spi_flash::image_tag_protoview);

    add_children({
        &field_frequency,
        &field_rf_amp,
        &field_lna,
        &field_vga,
        &rssi,
        &field_volume,
        &field_preset,
        &field_zoom,
        &txt_status,
        &scope,
        &txt_metrics,
        &txt_decode,
        &btn_hold,
        &btn_zoom,
        &btn_clear,
        &btn_save,
    });

    txt_status.set_style(ui::Theme::getInstance()->fg_green);
    txt_metrics.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_decode.set_style(ui::Theme::getInstance()->fg_yellow);

    field_frequency.set_step(1000);
    field_preset.set_selected_index(6, false);  // 433.92 MHz ISM default
    field_zoom.set_selected_index(zoom_idx_, false);

    field_preset.on_change = [this](size_t idx, ui::OptionsField::value_t) {
        apply_preset(idx);
    };
    field_zoom.on_change = [this](size_t idx, ui::OptionsField::value_t) {
        zoom_idx_ = static_cast<uint8_t>(idx % 6);
        scope.set_trace(pulses_.data(), pulse_count_, kZoomUsPerPx[zoom_idx_], held_);
    };

    btn_hold.on_select = [this](ui::Button&) { toggle_hold(); };
    btn_zoom.on_select = [this](ui::Button&) { cycle_zoom(); };
    btn_clear.on_select = [this](ui::Button&) { clear_trace(); };
    btn_save.on_select = [this](ui::Button&) { save_flipper_sub(); };

    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(3'072'000);
    receiver_model.set_baseband_bandwidth(max283x::filter::bandwidth_minimum);
    baseband::set_subghzd_config(0, receiver_model.sampling_rate());
    audio::set_rate(audio::Rate::Hz_24000);
    audio::output::start();

    if (!settings_.loaded()) {
        field_lna.set_value(32);
        field_vga.set_value(24);
        field_rf_amp.set_value(0);
        apply_preset(6);  // 433.92 MHz
    } else {
        receiver_model.set_target_frequency(field_frequency.value());
    }
    receiver_model.enable();
}

WaveLabView::~WaveLabView() {
    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();
}

void WaveLabView::focus() {
    field_preset.focus();
}

void WaveLabView::apply_preset(size_t idx) {
    if (idx >= 9) idx = 6;
    field_frequency.set_value(kPresetFreqs[idx]);
    receiver_model.set_target_frequency(kPresetFreqs[idx]);
    clear_trace();
}

void WaveLabView::cycle_zoom() {
    zoom_idx_ = static_cast<uint8_t>((zoom_idx_ + 1) % 6);
    field_zoom.set_selected_index(zoom_idx_, false);
    scope.set_trace(pulses_.data(), pulse_count_, kZoomUsPerPx[zoom_idx_], held_);
}

void WaveLabView::toggle_hold() {
    held_ = !held_;
    btn_hold.set_text(held_ ? "RUN " : "HOLD");
    txt_status.set(held_ ? "FROZEN - INSPECT / SAVE .SUB" : "LIVE - ARMED FOR BURST");
    txt_status.set_style(held_ ? ui::Theme::getInstance()->fg_yellow
                               : ui::Theme::getInstance()->fg_green);
    scope.set_trace(pulses_.data(), pulse_count_, kZoomUsPerPx[zoom_idx_], held_);
}

void WaveLabView::clear_trace() {
    pulse_count_ = 0;
    short_us_ = 0;
    long_us_ = 0;
    decoded_bits_ = 0;
    decoded_hex_.clear();
    proto_guess_ = "ARMED";
    burst_armed_ = true;
    txt_status.set("ARMED - TRIGGER ON KEYFOB");
    txt_status.set_style(ui::Theme::getInstance()->fg_green);
    txt_metrics.set("PLS: 000 | S: ---us L: ---us");
    txt_decode.set("HEX: (awaiting pulse burst)");
    scope.set_trace(pulses_.data(), 0, kZoomUsPerPx[zoom_idx_], held_);
}

void WaveLabView::on_frame_sync() {
    if (held_) return;
    if (idle_ticks_ < 60) {
        idle_ticks_++;
        if (idle_ticks_ == 45 && pulse_count_ > 0) {
            // 0.75s quiet gap -> next incoming burst starts a clean fresh trace
            burst_armed_ = true;
        }
    }
}

void WaveLabView::analyze_pulses() {
    if (pulse_count_ < 6) return;

    int32_t min_p = 100000;
    int32_t max_p = 0;
    for (size_t i = 0; i < pulse_count_; ++i) {
        int32_t v = (pulses_[i] >= 0) ? pulses_[i] : -pulses_[i];
        if (v < 40 || v > 5000) continue;  // Filter glitches & long sync gaps
        if (v < min_p) min_p = v;
        if (v > max_p) max_p = v;
    }

    if (max_p <= min_p || min_p >= 100000) {
        short_us_ = 0;
        long_us_ = 0;
        proto_guess_ = "NOISE/CW";
        return;
    }

    int32_t split = (min_p + max_p) / 2;
    int64_t sum_s = 0, sum_l = 0;
    int32_t cnt_s = 0, cnt_l = 0;
    for (size_t i = 0; i < pulse_count_; ++i) {
        int32_t v = (pulses_[i] >= 0) ? pulses_[i] : -pulses_[i];
        if (v < 40 || v > 5000) continue;
        if (v <= split) {
            sum_s += v;
            cnt_s++;
        } else {
            sum_l += v;
            cnt_l++;
        }
    }

    short_us_ = (cnt_s > 0) ? static_cast<int32_t>(sum_s / cnt_s) : min_p;
    long_us_ = (cnt_l > 0) ? static_cast<int32_t>(sum_l / cnt_l) : max_p;
    int32_t thresh = (short_us_ + long_us_) / 2;

    if (short_us_ > 0) {
        int32_t ratio_x10 = (long_us_ * 10) / short_us_;
        if (ratio_x10 >= 25 && ratio_x10 <= 38)
            proto_guess_ = "EV1527/OOK";
        else if (ratio_x10 >= 16 && ratio_x10 < 25)
            proto_guess_ = "PWM/MANCH";
        else
            proto_guess_ = "RAW ASK";
    }

    // Decode HIGH pulse widths into bitstream -> HEX payload (up to 64 bits)
    static constexpr char kHex[] = "0123456789ABCDEF";
    uint8_t nibble = 0;
    uint8_t nbits = 0;
    decoded_bits_ = 0;
    decoded_hex_.clear();

    for (size_t i = 0; i < pulse_count_ && decoded_bits_ < 64; ++i) {
        if (pulses_[i] <= 0) continue;  // Sample HIGH pulses
        if (pulses_[i] < 40 || pulses_[i] > 5000) continue;
        uint8_t bit = (pulses_[i] > thresh) ? 1u : 0u;
        nibble = static_cast<uint8_t>((nibble << 1) | bit);
        nbits++;
        decoded_bits_++;
        if (nbits == 4) {
            decoded_hex_.push_back(kHex[nibble & 0x0F]);
            nibble = 0;
            nbits = 0;
        }
    }
    if (nbits > 0) {
        nibble = static_cast<uint8_t>(nibble << (4 - nbits));
        decoded_hex_.push_back(kHex[nibble & 0x0F]);
    }
}

void WaveLabView::on_data(const ProtoViewDataMessage* message) {
    if (held_) return;

    uint16_t start = 0;
    uint16_t stop = 0;
    bool has_valid = false;
    for (uint16_t i = 0; i <= message->maxptr; ++i) {
        if (message->times[i] >= 30000 || message->times[i] <= -30000) {
            if (!has_valid) start = i;
        } else {
            has_valid = true;
            stop = i;
        }
    }
    if (!has_valid) return;

    if (burst_armed_) {
        pulse_count_ = 0;
        burst_armed_ = false;
        burst_count_++;
    }
    idle_ticks_ = 0;

    for (uint16_t i = start; i <= stop && pulse_count_ < MAX_PULSES; ++i) {
        pulses_[pulse_count_++] = message->times[i];
    }

    analyze_pulses();

    txt_status.set("BURST #" + to_string_dec_uint(burst_count_) + " [" + std::string(proto_guess_) + "]");
    txt_status.set_style(ui::Theme::getInstance()->fg_cyan);

    txt_metrics.set("PLS:" + to_string_dec_uint(pulse_count_, 3, '0') +
                    " S:" + to_string_dec_int(short_us_) + "us" +
                    " L:" + to_string_dec_int(long_us_) + "us");

    if (!decoded_hex_.empty()) {
        txt_decode.set("HEX:" + decoded_hex_ + " (" + to_string_dec_uint(decoded_bits_) + "b)");
    } else {
        txt_decode.set("HEX: (short burst)");
    }

    scope.set_trace(pulses_.data(), pulse_count_, kZoomUsPerPx[zoom_idx_], held_);
}

void WaveLabView::save_flipper_sub() {
    if (pulse_count_ == 0) {
        txt_status.set("NOTHING TO SAVE YET!");
        txt_status.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }

    ensure_directory(u"/SUBGHZ");
    auto path = next_filename_matching_pattern(u"/SUBGHZ/WAVE_????.SUB");
    if (path.empty()) {
        txt_status.set("SD ERR: NO PATH");
        txt_status.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }

    File f{};
    auto err = f.create(path);
    if (err.is_valid()) {
        txt_status.set("SD ERR: CREATE FAIL");
        txt_status.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }

    f.write_line("Filetype: Flipper SubGhz RAW File");
    f.write_line("Version: 1");
    f.write_line("Frequency: " + to_string_dec_uint(static_cast<uint32_t>(field_frequency.value())));
    f.write_line("Preset: FuriHalSubGhzPresetOok650Async");
    f.write_line("Protocol: RAW");

    std::string raw_line = "RAW_Data:";
    size_t in_line = 0;
    for (size_t i = 0; i < pulse_count_; ++i) {
        raw_line += " " + to_string_dec_int(pulses_[i]);
        in_line++;
        if (in_line >= 32) {
            f.write_line(raw_line);
            raw_line = "RAW_Data:";
            in_line = 0;
        }
    }
    if (in_line > 0) {
        f.write_line(raw_line);
    }
    f.close();

    txt_status.set("SAVED: " + path.filename().string());
    txt_status.set_style(ui::Theme::getInstance()->fg_yellow);
}

}  // namespace ui::external_app::wave_lab
