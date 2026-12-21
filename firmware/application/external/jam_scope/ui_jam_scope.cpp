/*
 * ARMED-GHOST-v9 JamScope - Visual Multi-Band RF Sweeper Implementation
 */
#include "ui_jam_scope.hpp"

#include "baseband_api.hpp"
#include "portapack.hpp"
#include "radio.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

#include <algorithm>

using namespace portapack;
using namespace jammer;

namespace ui::external_app::jam_scope {

static const char* tx_block_text(radio::ghost::Block blk) {
    switch (blk) {
        case radio::ghost::Block::ProtectedBand:
            return "TX BLOCKED: PROTECTED BAND";
        case radio::ghost::Block::DutyTimeout:
            return "TX BLOCKED: 60s DUTY LIMIT";
        case radio::ghost::Block::NotArmed:
        default:
            return "TX BLOCKED: [SAFE] TAP HOME";
    }
}

/* JamBandCanvas *********************************************************/

void JamBandCanvas::set_state(uint8_t total_ch, uint8_t active_ch, bool jamming, uint8_t mod_type, uint16_t tick,
                              int64_t f_min, int64_t f_max, int64_t f_live) {
    total_ch_ = (total_ch == 0) ? 1 : total_ch;
    active_ch_ = active_ch;
    jamming_ = jamming;
    mod_type_ = mod_type;
    tick_ = tick;
    f_min_ = f_min;
    f_max_ = f_max;
    f_live_ = f_live;
    set_dirty();
}

void JamBandCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg = jamming_ ? ui::Color(18, 5, 5) : ui::Color(8, 10, 16);
    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, jamming_ ? ui::Color::red() : ui::Color(150, 45, 45));

    // Gridlines
    for (int16_t gy = 26; gy < r.height() - 18; gy = static_cast<int16_t>(gy + 26)) {
        painter.draw_hline({static_cast<ui::Coord>(r.left() + 1), static_cast<ui::Coord>(r.top() + gy)},
                           r.width() - 2, ui::Color(35, 18, 22));
    }

    // Header tags
    const bool armed = radio::tx_allowed();
    painter.draw_string({static_cast<ui::Coord>(r.left() + 4), static_cast<ui::Coord>(r.top() + 3)},
                        ui::font::fixed_5x8,
                        jamming_ ? ui::Color::red() : (armed ? ui::Color::yellow() : ui::Color::green()),
                        bg,
                        jamming_ ? "RF ACTIVE" : (armed ? "ARMED STBY" : "[SAFE] STBY"));
    std::string live_s = to_string_short_freq(f_live_);
    painter.draw_string({static_cast<ui::Coord>(r.right() - static_cast<int>(live_s.size()) * 5 - 4),
                         static_cast<ui::Coord>(r.top() + 3)},
                        ui::font::fixed_5x8, ui::Color::cyan(), bg, live_s);

    // Draw multi-channel spectral blocks across the canvas width
    const int16_t plot_x = static_cast<int16_t>(r.left() + 8);
    const int16_t plot_w = static_cast<int16_t>(r.width() - 16);
    const int16_t base_y = static_cast<int16_t>(r.bottom() - 16);
    const int16_t max_h = 92;

    int16_t slot_w = static_cast<int16_t>(plot_w / total_ch_);
    if (slot_w < 8) slot_w = 8;

    for (uint8_t i = 0; i < total_ch_; ++i) {
        int16_t bx = static_cast<int16_t>(plot_x + i * slot_w);
        int16_t bw = static_cast<int16_t>(slot_w - 3);
        if (bw < 4) bw = 4;

        bool is_active = jamming_ && (i == (active_ch_ % total_ch_));
        uint32_t h_seed = static_cast<uint32_t>((i + 1) * 7919u ^ (tick_ * 3571u));
        int16_t bh = jamming_
                         ? (is_active ? static_cast<int16_t>(74 + (h_seed & 15u))
                                      : static_cast<int16_t>(38 + (h_seed & 23u)))
                         : 28;
        if (bh > max_h) bh = max_h;

        ui::Color bar_col;
        if (!jamming_) {
            bar_col = ui::Color(70, 34, 42);
        } else if (is_active) {
            bar_col = ui::Color::yellow();
        } else {
            bar_col = ui::Color(210, 40, 35);
        }

        painter.fill_rectangle({bx, static_cast<ui::Coord>(base_y - bh), bw, bh}, bar_col);
        painter.draw_rectangle({bx, static_cast<ui::Coord>(base_y - bh), bw, bh},
                               is_active ? ui::Color::white() : ui::Color(255, 95, 70));
    }

    // Bottom frequency axis labels
    painter.draw_hline({plot_x, base_y}, plot_w, ui::Color(120, 70, 70));
    painter.draw_string({plot_x, static_cast<ui::Coord>(base_y + 4)},
                        ui::font::fixed_5x8, ui::Color::light_grey(), bg, to_string_short_freq(f_min_));
    std::string max_s = to_string_short_freq(f_max_);
    painter.draw_string({static_cast<ui::Coord>(r.right() - static_cast<int>(max_s.size()) * 5 - 8),
                         static_cast<ui::Coord>(base_y + 4)},
                        ui::font::fixed_5x8, ui::Color::light_grey(), bg, max_s);
}

/* JamScopeView **********************************************************/

JamScopeView::JamScopeView(ui::NavigationView& nav)
    : nav_{nav} {
    baseband::run_image(portapack::spi_flash::image_tag_jammer);

    add_children({
        &field_frequency,
        &lbl_g,
        &field_gain,
        &lbl_a,
        &field_amp,
        &txt_state,
        &field_profile,
        &field_type,
        &canvas,
        &lbl_spd,
        &field_speed,
        &lbl_hop,
        &field_hop,
        &txt_band,
        &txt_live,
        &btn_prof,
        &btn_mod,
        &btn_tx,
    });

    lbl_g.set_style(ui::Theme::getInstance()->fg_light);
    lbl_a.set_style(ui::Theme::getInstance()->fg_light);
    lbl_spd.set_style(ui::Theme::getInstance()->fg_light);
    lbl_hop.set_style(ui::Theme::getInstance()->fg_light);
    txt_state.set_style(ui::Theme::getInstance()->fg_green);
    txt_band.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_live.set_style(ui::Theme::getInstance()->fg_yellow);

    field_gain.set_value(std::min<int32_t>(35, radio::tx_gain_clamp_db()), false);
    field_amp.set_value(0, false);
    field_profile.set_selected_index(1, false);
    field_type.set_selected_index(3, false);   // Noise default
    field_speed.set_selected_index(2, false);  // 10kHz default
    field_hop.set_selected_index(1, false);    // 50ms default

    field_gain.on_change = [this](int32_t v) {
        const int32_t max_g = static_cast<int32_t>(radio::tx_gain_clamp_db());
        if (v > max_g) {
            field_gain.set_value(max_g, false);
            v = max_g;
        }
        transmitter_model.set_tx_gain(static_cast<uint8_t>(v));
    };
    field_amp.on_change = [this](int32_t v) {
        if (v != 0 && !radio::tx_allowed()) {
            field_amp.set_value(0, false);
            v = 0;
        }
        transmitter_model.set_rf_amp(v != 0);
        if (v != 0 && !transmitter_model.rf_amp()) {
            field_amp.set_value(0, false);
        }
    };

    field_profile.on_change = [this](size_t idx, ui::OptionsField::value_t) {
        apply_profile(idx);
    };
    field_frequency.updated = [this](rf::Frequency) {
        if (profile_idx_ == 7) configure_channels();
    };
    field_type.on_change = [this](size_t, ui::OptionsField::value_t) {
        if (jamming_) {
            baseband::set_jammer(true, static_cast<JammerType>(field_type.selected_index_value()),
                                 static_cast<uint32_t>(field_speed.selected_index_value()));
        }
    };
    field_speed.on_change = [this](size_t, ui::OptionsField::value_t) {
        if (jamming_) {
            baseband::set_jammer(true, static_cast<JammerType>(field_type.selected_index_value()),
                                 static_cast<uint32_t>(field_speed.selected_index_value()));
        }
    };
    field_hop.on_change = [this](size_t, ui::OptionsField::value_t) {
        configure_channels();
    };

    btn_prof.on_select = [this](ui::Button&) {
        field_profile.set_selected_index((field_profile.selected_index() + 1) % 8);
    };
    btn_mod.on_select = [this](ui::Button&) {
        field_type.set_selected_index((field_type.selected_index() + 1) % 8);
    };
    btn_tx.on_select = [this](ui::Button&) {
        if (jamming_)
            stop_tx();
        else
            start_tx();
    };

    apply_profile(1);
}

JamScopeView::~JamScopeView() {
    stop_tx();
    baseband::shutdown();
}

void JamScopeView::focus() {
    btn_tx.focus();
}

void JamScopeView::apply_profile(size_t idx) {
    profile_idx_ = idx % 8;
    bool was_on = jamming_;
    if (was_on) stop_tx();
    configure_channels();
    if (was_on) start_tx();
}

void JamScopeView::configure_channels() {
    for (uint32_t c = 0; c < JAMMER_MAX_CH; ++c) {
        jammer_channels_[c].enabled = false;
    }

    uint32_t hop = static_cast<uint32_t>(field_hop.selected_index_value());
    uint32_t dur = hop ? (30720u * hop) : 3000u;

    auto add_ch = [&](uint8_t idx, uint64_t center, uint32_t width_hz) {
        if (idx >= JAMMER_MAX_CH) return;
        jammer_channels_[idx].enabled = true;
        jammer_channels_[idx].center = center;
        jammer_channels_[idx].width = static_cast<uint32_t>((static_cast<uint64_t>(width_hz) * 0xFFFFFFULL) / 1536000ULL);
        jammer_channels_[idx].duration = dur;
    };

    total_ch_ = 0;
    switch (profile_idx_) {
        case 0:  // 315M SubGHz Lab
            f_min_ = 314000000LL; f_max_ = 316000000LL;
            add_ch(0, 315000000ULL, 2000000u);
            total_ch_ = 1;
            break;
        case 1:  // 433.9M ISM Lab
            f_min_ = 433000000LL; f_max_ = 435000000LL;
            add_ch(0, 433920000ULL, 2000000u);
            total_ch_ = 1;
            break;
        case 2:  // 915M US ISM (10 x 2.6MHz)
            f_min_ = 902000000LL; f_max_ = 928000000LL;
            for (uint8_t i = 0; i < 10; ++i) {
                add_ch(i, 903300000ULL + i * 2600000ULL, 2600000u);
            }
            total_ch_ = 10;
            break;
        case 3:  // 2.4G WiFi Ch 1/6/11
            f_min_ = 2402000000LL; f_max_ = 2472000000LL;
            add_ch(0, 2412000000ULL, 3000000u);
            add_ch(1, 2437000000ULL, 3000000u);
            add_ch(2, 2462000000ULL, 3000000u);
            total_ch_ = 3;
            break;
        case 4:  // 2.4G BLE Adv 37/38/39
            f_min_ = 2402000000LL; f_max_ = 2480000000LL;
            add_ch(0, 2402000000ULL, 2000000u);
            add_ch(1, 2426000000ULL, 2000000u);
            add_ch(2, 2480000000ULL, 2000000u);
            total_ch_ = 3;
            break;
        case 5: {  // 5.8G FPV RaceBand R1-R8
            static constexpr uint64_t kRace[8] = {
                5658000000ULL, 5695000000ULL, 5732000000ULL, 5769000000ULL,
                5806000000ULL, 5843000000ULL, 5880000000ULL, 5917000000ULL};
            f_min_ = 5658000000LL; f_max_ = 5917000000LL;
            for (uint8_t i = 0; i < 8; ++i) add_ch(i, kRace[i], 3000000u);
            total_ch_ = 8;
            break;
        }
        case 6:  // 1.575G GPS L1 Lab
            f_min_ = 1574420000LL; f_max_ = 1576420000LL;
            add_ch(0, 1575420000ULL, 2000000u);
            total_ch_ = 1;
            break;
        default: {  // CUSTOM +-5 MHz (4 x 2.5 MHz)
            int64_t c = field_frequency.value();
            if (c < 10000000LL) c = 433920000LL;
            f_min_ = c - 5000000LL;
            f_max_ = c + 5000000LL;
            for (uint8_t i = 0; i < 4; ++i) {
                add_ch(i, static_cast<uint64_t>(f_min_ + 1250000LL + i * 2500000LL), 2500000u);
            }
            total_ch_ = 4;
            break;
        }
    }

    f_live_ = (f_min_ + f_max_) / 2;
    if (profile_idx_ != 7) {
        field_frequency.set_value(f_live_);
    }

    txt_band.set(to_string_short_freq(f_min_) + "-" + to_string_short_freq(f_max_) +
                 " (" + to_string_dec_uint(total_ch_, 2, '0') + " CH)");
    canvas.set_state(total_ch_, active_ch_, jamming_,
                     static_cast<uint8_t>(field_type.selected_index_value()),
                     anim_tick_, f_min_, f_max_, f_live_);
}

void JamScopeView::start_tx() {
    configure_channels();

    auto blk = radio::tx_block_reason(f_min_);
    if (blk == radio::ghost::Block::None) {
        blk = radio::tx_block_reason(f_max_);
    }
    for (uint8_t c = 0; blk == radio::ghost::Block::None && c < total_ch_ && c < JAMMER_MAX_CH; ++c) {
        if (jammer_channels_[c].enabled) {
            blk = radio::tx_block_reason(static_cast<int64_t>(jammer_channels_[c].center));
        }
    }
    if (blk != radio::ghost::Block::None) {
        txt_state.set("BLOCKED");
        txt_state.set_style(ui::Theme::getInstance()->fg_red);
        txt_live.set(tx_block_text(blk));
        txt_live.set_style(ui::Theme::getInstance()->fg_red);
        canvas.set_state(total_ch_, 0, false,
                         static_cast<uint8_t>(field_type.selected_index_value()),
                         anim_tick_, f_min_, f_max_, f_live_);
        return;
    }

    const uint8_t tx_g = std::min<uint8_t>(static_cast<uint8_t>(field_gain.value()), radio::tx_gain_clamp_db());
    if (field_gain.value() != tx_g) {
        field_gain.set_value(tx_g, false);
    }
    transmitter_model.set_rf_amp(field_amp.value() != 0);
    if (field_amp.value() != 0 && !transmitter_model.rf_amp()) {
        field_amp.set_value(0, false);
    }
    transmitter_model.set_tx_gain(tx_g);
    transmitter_model.set_baseband_bandwidth(28'000'000);
    transmitter_model.set_target_frequency(jammer_channels_[0].center);
    transmitter_model.enable();

    if (!radio::tx_active()) {
        transmitter_model.disable();
        baseband::set_jammer(false, JammerType::TYPE_FSK, 0);
        const auto post_blk = radio::tx_block_reason(static_cast<int64_t>(jammer_channels_[0].center));
        txt_state.set("BLOCKED");
        txt_state.set_style(ui::Theme::getInstance()->fg_red);
        txt_live.set(post_blk != radio::ghost::Block::None ? tx_block_text(post_blk) : "TX BLOCKED: [SAFE]");
        txt_live.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }

    jamming_ = true;
    baseband::set_jammer(true,
                         static_cast<JammerType>(field_type.selected_index_value()),
                         static_cast<uint32_t>(field_speed.selected_index_value()));

    btn_tx.set_text("STOP LAB SWEEP");
    txt_state.set("TX LIVE!");
    txt_state.set_style(ui::Theme::getInstance()->fg_red);
    txt_live.set("ACTIVE: " + field_type.selected_index_name());
    txt_live.set_style(ui::Theme::getInstance()->fg_red);
}

void JamScopeView::stop_tx() {
    jamming_ = false;
    baseband::set_jammer(false, JammerType::TYPE_FSK, 0);
    transmitter_model.disable();
    btn_tx.set_text("START LAB SWEEP");
    txt_state.set("STANDBY");
    txt_state.set_style(ui::Theme::getInstance()->fg_green);
    txt_live.set("LAB/FARADAY ONLY - READY");
    txt_live.set_style(ui::Theme::getInstance()->fg_yellow);
    canvas.set_state(total_ch_, 0, false,
                     static_cast<uint8_t>(field_type.selected_index_value()),
                     anim_tick_, f_min_, f_max_, f_live_);
}

void JamScopeView::on_retune(rf::Frequency freq, uint32_t range_idx) {
    if (!jamming_) return;
    if (!radio::tx_active()) {
        const auto blk = radio::tx_block_reason(freq ? static_cast<int64_t>(freq) : f_live_);
        stop_tx();
        txt_state.set("BLOCKED");
        txt_state.set_style(ui::Theme::getInstance()->fg_red);
        txt_live.set(blk != radio::ghost::Block::None ? tx_block_text(blk) : "TX BLOCKED: [SAFE]");
        txt_live.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }
    if (freq) {
        const auto blk = radio::tx_block_reason(static_cast<int64_t>(freq));
        if (blk != radio::ghost::Block::None) {
            stop_tx();
            txt_state.set("BLOCKED");
            txt_state.set_style(ui::Theme::getInstance()->fg_red);
            txt_live.set(tx_block_text(blk));
            txt_live.set_style(ui::Theme::getInstance()->fg_red);
            return;
        }
        transmitter_model.set_target_frequency(freq);
        f_live_ = freq;
        active_ch_ = static_cast<uint8_t>(range_idx);
    }
}

void JamScopeView::on_frame_sync() {
    if (!jamming_) return;
    if (!radio::tx_active()) {
        const auto blk = radio::tx_block_reason(f_live_);
        stop_tx();
        txt_state.set("BLOCKED");
        txt_state.set_style(ui::Theme::getInstance()->fg_red);
        txt_live.set(blk != radio::ghost::Block::None ? tx_block_text(blk) : "TX BLOCKED: [SAFE]");
        txt_live.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }
    if (++anim_div_ >= 4) {
        anim_div_ = 0;
        anim_tick_++;
        canvas.set_state(total_ch_, active_ch_, true,
                         static_cast<uint8_t>(field_type.selected_index_value()),
                         anim_tick_, f_min_, f_max_, f_live_);
    }
}

}  // namespace ui::external_app::jam_scope
