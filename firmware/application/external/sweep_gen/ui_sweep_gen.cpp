/*
 * ARMED-GHOST-v9 SweepGen - Visual Signal Generator & RF Sweeper Implementation
 */
#include "ui_sweep_gen.hpp"

#include "baseband_api.hpp"
#include "portapack.hpp"
#include "radio.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

using namespace portapack;

namespace ui::external_app::sweep_gen {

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

static constexpr int8_t kSin32[32] = {
    0, 6, 12, 17, 22, 26, 29, 31, 32, 31, 29, 26, 22, 17, 12, 6,
    0, -6, -12, -17, -22, -26, -29, -31, -32, -31, -29, -26, -22, -17, -12, -6};

static constexpr int64_t kPresets[6] = {
    315000000LL, 433920000LL, 146520000LL, 446000000LL, 915000000LL, 2437000000LL};

/* WavePreviewCanvas *****************************************************/

void WavePreviewCanvas::set_params(uint8_t mod, uint8_t shape, uint16_t phase, bool tx_on, int32_t sweep_pos_pct, bool sweep_on) {
    mod_ = mod;
    shape_ = shape;
    phase_ = phase;
    tx_on_ = tx_on;
    sweep_pos_pct_ = sweep_pos_pct;
    sweep_on_ = sweep_on;
    set_dirty();
}

void WavePreviewCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg(5, 12, 10);
    const ui::Color grid(14, 44, 34);
    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, tx_on_ ? ui::Color::red() : ui::Color(0, 150, 90));

    // Scope graticule (top 90 px)
    const int16_t wave_h = 88;
    const int16_t mid_y = static_cast<int16_t>(r.top() + wave_h / 2);
    for (int16_t gx = 38; gx < r.width(); gx = static_cast<int16_t>(gx + 38)) {
        painter.draw_vline({static_cast<ui::Coord>(r.left() + gx), static_cast<ui::Coord>(r.top() + 1)}, wave_h - 2, grid);
    }
    painter.draw_hline({static_cast<ui::Coord>(r.left() + 1), mid_y}, r.width() - 2, ui::Color(22, 70, 52));

    // Render live oscilloscope waveform trace across 224 pixels
    const ui::Color trace_col = tx_on_ ? ui::Color(255, 80, 60) : ui::Color(40, 255, 130);
    int16_t prev_y = mid_y;
    for (int16_t x = 0; x < r.width() - 8; ++x) {
        uint16_t p = static_cast<uint16_t>((x + phase_) & 31u);
        int16_t v = 0;

        if (mod_ == 0) {
            // Pure CW high-frequency sine
            v = kSin32[(x * 3 + phase_) & 31u];
        } else if (mod_ == 7) {
            // Pulsed CW 25%
            v = (p < 8) ? kSin32[(x * 4) & 31u] : 0;
        } else if (mod_ == 2 || mod_ == 3) {
            // BPSK / QPSK phase-flipped carrier
            uint16_t sym = static_cast<uint16_t>(((x + phase_) / 24) & 3u);
            uint16_t po = (mod_ == 2) ? ((sym & 1u) ? 16 : 0) : (sym * 8);
            v = kSin32[(x * 3 + po) & 31u];
        } else {
            // Baseband shape (Sine / Tri / SawUp / SawDown / Square / Noise)
            int16_t env = 0;
            switch (shape_) {
                case 0: env = kSin32[p]; break;
                case 1: env = (p < 16) ? static_cast<int16_t>(-32 + p * 4) : static_cast<int16_t>(32 - (p - 16) * 4); break;
                case 2: env = static_cast<int16_t>(-32 + p * 2); break;
                case 3: env = static_cast<int16_t>(32 - p * 2); break;
                case 4: env = (p < 16) ? 30 : -30; break;
                default: {
                    uint32_t h = static_cast<uint32_t>(x * 2654435761u ^ (phase_ * 1597334677u));
                    env = static_cast<int16_t>((static_cast<int32_t>(h & 63u)) - 32);
                    break;
                }
            }
            if (mod_ == 5 || mod_ == 6) {
                // AM envelope modulation
                int16_t carrier = kSin32[(x * 4) & 31u];
                int16_t depth = (mod_ == 5) ? 32 : 16;
                v = static_cast<int16_t>(((32 + (env * depth) / 32) * carrier) / 64);
            } else {
                v = env;
            }
        }

        int16_t y = static_cast<int16_t>(mid_y - v);
        int16_t draw_x = static_cast<int16_t>(r.left() + 4 + x);
        if (x > 0) {
            int16_t y0 = (y < prev_y) ? y : prev_y;
            int16_t h = (y > prev_y ? (y - prev_y) : (prev_y - y)) + 2;
            painter.fill_rectangle({draw_x, y0, 2, h}, trace_col);
        } else {
            painter.fill_rectangle({draw_x, y, 2, 2}, trace_col);
        }
        prev_y = y;
    }

    // Bottom RF Sweep Bar (y = r.top() + 90 .. r.bottom() - 2)
    int16_t bar_y = static_cast<int16_t>(r.top() + 92);
    painter.draw_hline({static_cast<ui::Coord>(r.left() + 1), static_cast<ui::Coord>(bar_y - 2)}, r.width() - 2, ui::Color(30, 80, 60));
    painter.fill_rectangle({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(bar_y + 4), r.width() - 12, 12}, ui::Color(12, 24, 20));
    painter.draw_rectangle({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(bar_y + 4), r.width() - 12, 12}, ui::Color(24, 90, 70));

    int16_t bar_w = static_cast<int16_t>(r.width() - 16);
    int16_t mx = static_cast<int16_t>(r.left() + 8 + (sweep_pos_pct_ * bar_w) / 100);
    painter.fill_rectangle({mx, static_cast<ui::Coord>(bar_y + 5), 6, 10},
                           sweep_on_ ? (tx_on_ ? ui::Color::red() : ui::Color::yellow()) : ui::Color::cyan());
    painter.draw_string({static_cast<ui::Coord>(r.left() + 8), static_cast<ui::Coord>(r.top() + 3)},
                        ui::font::fixed_5x8, tx_on_ ? ui::Color::red() : ui::Color::green(), bg,
                        tx_on_ ? "TX LIVE" : "PREVIEW");
}

/* SweepGenView **********************************************************/

SweepGenView::SweepGenView(ui::NavigationView& nav)
    : nav_{nav} {
    baseband::run_image(portapack::spi_flash::image_tag_siggen);

    add_children({
        &field_frequency,
        &tx_view,
        &field_preset,
        &field_mod,
        &field_shape,
        &field_tone,
        &lbl_hz,
        &field_sweep,
        &preview,
        &txt_freq_live,
        &txt_mode_info,
        &btn_mod_step,
        &btn_shp_step,
        &btn_swp_step,
        &btn_tx,
    });

    lbl_hz.set_style(ui::Theme::getInstance()->fg_light);
    txt_freq_live.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_mode_info.set_style(ui::Theme::getInstance()->fg_yellow);

    field_preset.set_selected_index(1, false);
    field_mod.set_selected_index(1, false);  // FM Mod default
    field_shape.set_selected_index(0, false);  // Sine default
    field_tone.set_value(1000);
    field_sweep.set_selected_index(0, false);
    field_frequency.set_value(center_freq_);

    field_frequency.on_edit_shown = [this]() {
        freq_editing_ = true;
    };
    field_frequency.on_edit_hidden = [this]() {
        freq_editing_ = false;
    };
    field_frequency.updated = [this](rf::Frequency f) {
        center_freq_ = f;
        if (tx_active_) {
            const auto blk = radio::tx_block_reason(f);
            if (blk != radio::ghost::Block::None) {
                stop_tx();
                txt_freq_live.set(tx_block_text(blk));
                txt_freq_live.set_style(ui::Theme::getInstance()->fg_red);
                return;
            }
        }
        txt_freq_live.set("RF: " + to_string_short_freq(f) + (tx_active_ ? " | TX LIVE!" : " | STANDBY"));
    };

    field_preset.on_change = [this](size_t idx, ui::OptionsField::value_t) { apply_preset(idx); };
    field_mod.on_change = [this](size_t, ui::OptionsField::value_t) { apply_dsp_config(); };
    field_shape.on_change = [this](size_t, ui::OptionsField::value_t) { apply_dsp_config(); };
    field_tone.on_change = [this](int32_t) { apply_dsp_config(); };
    field_sweep.on_change = [this](size_t, ui::OptionsField::value_t) {
        sweep_step_ = 20;
        apply_dsp_config();
    };

    btn_mod_step.on_select = [this](ui::Button&) {
        field_mod.set_selected_index((field_mod.selected_index() + 1) % 8);
    };
    btn_shp_step.on_select = [this](ui::Button&) {
        field_shape.set_selected_index((field_shape.selected_index() + 1) % 6);
    };
    btn_swp_step.on_select = [this](ui::Button&) {
        field_sweep.set_selected_index((field_sweep.selected_index() + 1) % 5);
    };

    btn_tx.on_select = [this](ui::Button&) {
        if (tx_active_)
            stop_tx();
        else
            start_tx();
    };

    apply_dsp_config();
}

SweepGenView::~SweepGenView() {
    stop_tx();
    baseband::shutdown();
}

void SweepGenView::focus() {
    btn_tx.focus();
}

void SweepGenView::apply_preset(size_t idx) {
    if (idx >= 6) idx = 1;
    center_freq_ = kPresets[idx];
    field_frequency.set_value(center_freq_);
    if (tx_active_) {
        const auto blk = radio::tx_block_reason(center_freq_);
        if (blk != radio::ghost::Block::None) {
            stop_tx();
            txt_freq_live.set(tx_block_text(blk));
            txt_freq_live.set_style(ui::Theme::getInstance()->fg_red);
            return;
        }
    }
    transmitter_model.set_target_frequency(center_freq_);
    txt_freq_live.set("RF: " + to_string_short_freq(center_freq_) + (tx_active_ ? " | TX LIVE!" : " | STANDBY"));
}

void SweepGenView::apply_dsp_config() {
    uint32_t mod = static_cast<uint32_t>(field_mod.selected_index_value());
    uint32_t shp = static_cast<uint32_t>(field_shape.selected_index_value());
    uint32_t tone = static_cast<uint32_t>(field_tone.value());

    if (tx_active_) {
        transmitter_model.set_channel_bandwidth(10000);
        baseband::set_siggen_tone(tone);
        baseband::set_siggen_config(transmitter_model.channel_bandwidth(), (mod << 4) + shp, 0);
    }

    txt_mode_info.set("M:" + field_mod.selected_index_name().substr(0, 6) +
                      " S:" + field_shape.selected_index_name().substr(0, 5) +
                      " " + to_string_dec_uint(tone) + "Hz");

    preview.set_params(static_cast<uint8_t>(mod), static_cast<uint8_t>(shp),
                       anim_phase_, tx_active_, (sweep_step_ * 100) / 40,
                       field_sweep.selected_index_value() > 0);
}

void SweepGenView::start_tx() {
    center_freq_ = field_frequency.value();
    const auto blk = radio::tx_block_reason(center_freq_);
    if (blk != radio::ghost::Block::None) {
        txt_freq_live.set(tx_block_text(blk));
        txt_freq_live.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }

    sweep_step_ = 0;
    transmitter_model.set_target_frequency(center_freq_);
    transmitter_model.set_sampling_rate(1536000);
    transmitter_model.set_baseband_bandwidth(1750000);
    transmitter_model.set_channel_bandwidth(10000);
    transmitter_model.enable();

    if (!radio::tx_active()) {
        transmitter_model.disable();
        const auto post_blk = radio::tx_block_reason(center_freq_);
        txt_freq_live.set(post_blk != radio::ghost::Block::None ? tx_block_text(post_blk) : "TX BLOCKED: [SAFE]");
        txt_freq_live.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }

    tx_active_ = true;
    btn_tx.set_text("STOP SIGNAL GEN");
    txt_freq_live.set("RF: " + to_string_short_freq(center_freq_) + " | TX LIVE!");
    txt_freq_live.set_style(ui::Theme::getInstance()->fg_red);
    apply_dsp_config();
}

void SweepGenView::stop_tx() {
    tx_active_ = false;
    baseband::set_siggen_config(0, 0, 0);
    transmitter_model.disable();
    transmitter_model.set_target_frequency(center_freq_);
    btn_tx.set_text("START SIGNAL GEN");
    txt_freq_live.set("RF: " + to_string_short_freq(center_freq_) + " | STANDBY");
    txt_freq_live.set_style(ui::Theme::getInstance()->fg_cyan);
    apply_dsp_config();
}

void SweepGenView::on_frame_sync() {
    if (freq_editing_) return;
    if (++anim_div_ < 4) return;
    anim_div_ = 0;

    if (tx_active_) {
        if (!radio::tx_active()) {
            const auto blk = radio::tx_block_reason(center_freq_);
            stop_tx();
            txt_freq_live.set(blk != radio::ghost::Block::None ? tx_block_text(blk) : "TX BLOCKED: [SAFE]");
            txt_freq_live.set_style(ui::Theme::getInstance()->fg_red);
            return;
        }

        anim_phase_ = static_cast<uint16_t>((anim_phase_ + 2) & 31u);
        int32_t span = field_sweep.selected_index_value();
        if (span > 0) {
            sweep_step_ = (sweep_step_ + 1) % 41;
            int64_t offset = (static_cast<int64_t>(sweep_step_ - 20) * span) / 20;
            int64_t f = center_freq_ + offset;
            if (f < 1000000LL) f = 1000000LL;
            const auto blk = radio::tx_block_reason(f);
            if (blk == radio::ghost::Block::None) {
                transmitter_model.set_target_frequency(f);
                txt_freq_live.set("SWEEP: " + to_string_short_freq(f));
            } else if (blk == radio::ghost::Block::ProtectedBand) {
                txt_freq_live.set("SKIP PROT: " + to_string_short_freq(f));
            } else {
                stop_tx();
                txt_freq_live.set(tx_block_text(blk));
                txt_freq_live.set_style(ui::Theme::getInstance()->fg_red);
                return;
            }
        }
        preview.set_params(static_cast<uint8_t>(field_mod.selected_index_value()),
                           static_cast<uint8_t>(field_shape.selected_index_value()),
                           anim_phase_, true, (sweep_step_ * 100) / 40, span > 0);
    }
}

}  // namespace ui::external_app::sweep_gen
