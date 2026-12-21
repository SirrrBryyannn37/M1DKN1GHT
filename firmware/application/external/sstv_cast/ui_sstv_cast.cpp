/*
 * ARMED-GHOST-v9 SstvCast - Full-Color SSTV Image & Test-Card Transmitter
 */
#include "ui_sstv_cast.hpp"

#include "baseband_api.hpp"
#include "portapack.hpp"
#include "radio.hpp"
#include "string_format.hpp"
#include "transmitter_model.hpp"

#include <algorithm>
#include <cstring>

using namespace portapack;
using namespace sstv;

namespace ui::external_app::sstv_cast {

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

static constexpr int64_t kSstvTxFreqs[5] = {
    145500000LL, 433400000LL, 14230000LL, 462562500LL, 433920000LL};

SstvCastView::SstvCastView(ui::NavigationView& nav)
    : nav_{nav} {
    baseband::run_image(portapack::spi_flash::image_tag_sstv_tx);

    add_children({
        &field_frequency,
        &lbl_g,
        &field_gain,
        &lbl_a,
        &field_amp,
        &txt_mod,
        &field_preset,
        &field_mode,
        &txt_src,
        &txt_status,
        &progressbar,
        &btn_card,
        &btn_bmp,
        &btn_tx,
    });

    lbl_g.set_style(ui::Theme::getInstance()->fg_light);
    lbl_a.set_style(ui::Theme::getInstance()->fg_light);
    txt_mod.set_style(ui::Theme::getInstance()->fg_orange);
    txt_src.set_style(ui::Theme::getInstance()->fg_yellow);
    txt_status.set_style(ui::Theme::getInstance()->fg_cyan);

    field_gain.set_value(std::min<int32_t>(35, radio::tx_gain_clamp_db()), false);
    field_amp.set_value(0, false);
    field_preset.set_selected_index(0, false);
    field_mode.set_selected_index(1, false);  // Scottie 2
    field_frequency.set_value(145500000LL);
    field_frequency.set_step(12500);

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

    field_frequency.on_edit_shown = [this]() {
        editing_freq_ = true;
    };
    field_frequency.on_edit_hidden = [this]() {
        editing_freq_ = false;
    };
    field_frequency.updated = [this](rf::Frequency f) {
        txt_mod.set(f < 30'000'000LL ? "USB TX" : "FM TX");
    };
    field_preset.on_change = [this](size_t idx, ui::OptionsField::value_t) { apply_preset(idx); };
    field_mode.on_change = [this](size_t, ui::OptionsField::value_t v) {
        sstv_idx_ = static_cast<size_t>(v);
    };

    btn_card.on_select = [this](ui::Button&) {
        if (active_) stop_tx();
        use_bmp_ = false;
        bmp_.close();
        card_idx_ = static_cast<uint8_t>((card_idx_ + 1) & 3u);
        txt_src.set("CARD");
        update_source_status();
        render_preview();
    };

    btn_bmp.on_select = [this](ui::Button&) {
        if (active_) stop_tx();
        auto open_view = nav_.push<ui::FileLoadView>(".BMP");
        open_view->on_changed = [this](std::filesystem::path p) {
            nav_.set_on_pop([this, p]() {
                load_bmp_file(p);
            });
        };
    };

    btn_tx.on_select = [this](ui::Button&) {
        if (active_) {
            stop_tx();
            update_source_status();
        } else {
            start_tx();
        }
    };
}

SstvCastView::~SstvCastView() {
    stop_tx();
    bmp_.close();
    baseband::shutdown();
}

void SstvCastView::focus() {
    btn_tx.focus();
}

void SstvCastView::paint(ui::Painter& painter) {
    View::paint(painter);
    const ui::Coord top_abs = static_cast<ui::Coord>(screen_rect().top() + IMG_VIEW_Y);
    painter.draw_rectangle({0, top_abs, IMG_W, IMG_H}, active_ ? ui::Color::red() : ui::Color::orange());
    render_preview();
}

void SstvCastView::apply_preset(size_t idx) {
    if (idx >= 5) idx = 0;
    field_frequency.set_value(kSstvTxFreqs[idx]);
    transmitter_model.set_target_frequency(kSstvTxFreqs[idx]);
    txt_mod.set(kSstvTxFreqs[idx] < 30'000'000LL ? "USB TX" : "FM TX");
}

void SstvCastView::load_bmp_file(const std::filesystem::path& path) {
    bmp_.close();
    if (!bmp_.open(path, true)) {
        use_bmp_ = false;
        txt_src.set("CARD");
        txt_status.set("ERR: BAD BMP -> CARD MODE");
        render_preview();
        return;
    }
    bmp_w_ = bmp_.get_width();
    bmp_h_ = bmp_.get_real_height();
    if (bmp_w_ == 0 || bmp_h_ == 0) {
        bmp_.close();
        use_bmp_ = false;
        txt_status.set("ERR: EMPTY BMP");
        render_preview();
        return;
    }
    use_bmp_ = true;
    bmp_name_ = path.filename().string();
    txt_src.set("BMP ");
    update_source_status();
    render_preview();
}

void SstvCastView::generate_card_row(uint8_t card, uint16_t y, uint8_t* rgb320) const {
    for (uint16_t x = 0; x < 320; ++x) {
        uint8_t r = 0, g = 0, b = 0;
        if (card == 0) {
            if (y < 192) {
                static constexpr uint8_t kBars[7][3] = {
                    {220, 220, 220}, {235, 235, 20}, {20, 235, 235}, {20, 225, 20},
                    {230, 20, 230},  {235, 20, 20},  {20, 40, 235}};
                uint8_t bi = static_cast<uint8_t>((x * 7) / 320);
                if (bi > 6) bi = 6;
                r = kBars[bi][0]; g = kBars[bi][1]; b = kBars[bi][2];
            } else {
                uint8_t v = static_cast<uint8_t>((x * 255) / 319);
                r = v; g = v; b = v;
            }
        } else if (card == 1) {
            int32_t dx = static_cast<int32_t>(x) - 160;
            int32_t dy = static_cast<int32_t>(y) - 128;
            int32_t d2 = dx * dx + dy * dy;
            r = 8; g = 24; b = 18;
            if ((x % 32 == 0) || (y % 32 == 0)) { r = 16; g = 70; b = 50; }
            if ((d2 >= 7800 && d2 <= 8400) || (d2 >= 2200 && d2 <= 2600)) { r = 40; g = 255; b = 140; }
            if (dx >= -2 && dx <= 2) { r = 0; g = 220; b = 255; }
            if (dy >= -2 && dy <= 2) { r = 0; g = 220; b = 255; }
            if (y >= 16 && y < 32) {
                r = (x < 106) ? 255 : (x < 212 ? 255 : 0);
                g = (x < 106) ? 40  : (x < 212 ? 230 : 240);
                b = (x < 106) ? 40  : (x < 212 ? 30  : 140);
            }
        } else if (card == 2) {
            r = 10; g = 14; b = 28;
            if ((x % 20 < 2) || (y % 20 < 2)) { r = 40; g = 180; b = 240; }
            int32_t diag = static_cast<int32_t>(x) - static_cast<int32_t>((y * 320) / 256);
            if (diag >= -3 && diag <= 3) { r = 255; g = 240; b = 30; }
            int32_t diag2 = static_cast<int32_t>(319 - x) - static_cast<int32_t>((y * 320) / 256);
            if (diag2 >= -3 && diag2 <= 3) { r = 255; g = 60; b = 180; }
        } else {
            uint8_t h = static_cast<uint8_t>((x * 255) / 319);
            uint8_t lum = static_cast<uint8_t>(255 - (y * 180) / 255);
            if (h < 85) {
                r = static_cast<uint8_t>((255 - h * 3) * lum / 255);
                g = static_cast<uint8_t>((h * 3) * lum / 255);
                b = 0;
            } else if (h < 170) {
                uint8_t t = static_cast<uint8_t>(h - 85);
                r = 0;
                g = static_cast<uint8_t>((255 - t * 3) * lum / 255);
                b = static_cast<uint8_t>((t * 3) * lum / 255);
            } else {
                uint8_t t = static_cast<uint8_t>(h - 170);
                r = static_cast<uint8_t>((t * 3) * lum / 255);
                g = 0;
                b = static_cast<uint8_t>((255 - t * 3) * lum / 255);
            }
        }
        rgb320[x * 3 + 0] = r;
        rgb320[x * 3 + 1] = g;
        rgb320[x * 3 + 2] = b;
    }
}

void SstvCastView::fetch_source_row(uint16_t y, uint8_t* rgb320) {
    if (use_bmp_ && bmp_.is_loaded() && bmp_w_ > 0 && bmp_h_ > 0) {
        uint32_t sy = (static_cast<uint32_t>(y) * bmp_h_) / 256u;
        if (sy >= bmp_h_) sy = bmp_h_ - 1;
        uint32_t read_w = (bmp_w_ > 320u) ? 320u : bmp_w_;
        bmp_.seek(0, sy);
        bmp_.read_next_px_cnt(bmp_row_buf_, read_w, false);
        for (uint16_t x = 0; x < 320; ++x) {
            uint32_t sx = (static_cast<uint32_t>(x) * read_w) / 320u;
            uint16_t v = bmp_row_buf_[sx].v;
            rgb320[x * 3 + 0] = static_cast<uint8_t>(((v >> 11) & 0x1Fu) << 3);
            rgb320[x * 3 + 1] = static_cast<uint8_t>(((v >> 5) & 0x3Fu) << 2);
            rgb320[x * 3 + 2] = static_cast<uint8_t>((v & 0x1Fu) << 3);
        }
        return;
    }
    generate_card_row(card_idx_, y, rgb320);
}

void SstvCastView::update_source_status() {
    static constexpr const char* kNames[4] = {"SMPTE BARS", "M1DKN1GHT RETICLE", "SLANT GRID", "RGB SPECTRUM"};
    txt_status.set_style(ui::Theme::getInstance()->fg_cyan);
    if (use_bmp_) {
        txt_status.set("BMP: " + bmp_name_);
    } else {
        txt_status.set("CARD: " + std::string(kNames[card_idx_]));
    }
}

void SstvCastView::render_preview() {
    const ui::Coord top_abs = static_cast<ui::Coord>(screen_rect().top() + IMG_VIEW_Y);
    for (uint16_t dy = 0; dy < IMG_H; ++dy) {
        uint16_t sy = static_cast<uint16_t>((static_cast<uint32_t>(dy) * 256u) / IMG_H);
        fetch_source_row(sy, tx_row_rgb_);
        for (uint16_t dx = 0; dx < IMG_W; ++dx) {
            uint16_t sx = static_cast<uint16_t>((static_cast<uint32_t>(dx) * 320u) / IMG_W);
            line_buf_[dx] = ui::Color(tx_row_rgb_[sx * 3 + 0], tx_row_rgb_[sx * 3 + 1], tx_row_rgb_[sx * 3 + 2]);
        }
        display.render_line({0, static_cast<ui::Coord>(top_abs + dy)}, IMG_W, line_buf_);
    }
}

void SstvCastView::start_tx() {
    const auto target_freq = field_frequency.value();
    const auto blk = radio::tx_block_reason(target_freq);
    if (blk != radio::ghost::Block::None) {
        txt_status.set(tx_block_text(blk));
        txt_status.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }

    stop_tx();

    const uint8_t tx_g = std::min<uint8_t>(static_cast<uint8_t>(field_gain.value()), radio::tx_gain_clamp_db());
    if (field_gain.value() != tx_g) {
        field_gain.set_value(tx_g, false);
    }
    transmitter_model.set_target_frequency(target_freq);
    transmitter_model.set_baseband_bandwidth(1'750'000);
    transmitter_model.set_sampling_rate(SSTV_SAMPLERATE);
    transmitter_model.set_tx_gain(tx_g);
    transmitter_model.set_rf_amp(field_amp.value() != 0);
    if (field_amp.value() != 0 && !transmitter_model.rf_amp()) {
        field_amp.set_value(0, false);
    }
    transmitter_model.enable();

    if (!radio::tx_active()) {
        transmitter_model.disable();
        const auto post_blk = radio::tx_block_reason(target_freq);
        txt_status.set(post_blk != radio::ghost::Block::None ? tx_block_text(post_blk) : "TX BLOCKED: [SAFE]");
        txt_status.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }

    const auto& m = sstv_modes[sstv_idx_];
    if (m.color_sequence == SSTV_COLOR_GBR) {
        tx_comp_map_[0] = 1; tx_comp_map_[1] = 2; tx_comp_map_[2] = 0;
    } else {
        tx_comp_map_[0] = 0; tx_comp_map_[1] = 1; tx_comp_map_[2] = 2;
    }

    tx_step_ = 0;
    active_ = true;
    progressbar.set_max(m.lines * 3);
    progressbar.set_value(0);
    btn_tx.set_text("STOP TX");
    txt_status.set("TX LIVE: " + std::string(m.name));
    txt_status.set_style(ui::Theme::getInstance()->fg_red);

    prepare_tx_scanline();

    uint8_t mod = (target_freq < 30'000'000LL) ? SSTV_MOD_USB : SSTV_MOD_FM;
    baseband::set_sstv_data(m.vis_code, m.samples_per_pixel, mod);
}

void SstvCastView::stop_tx() {
    active_ = false;
    baseband::set_sstv_data(0, 0, 0);
    transmitter_model.disable();
    progressbar.set_value(0);
    btn_tx.set_text("TX PIC");
}

void SstvCastView::prepare_tx_scanline() {
    if (!radio::tx_active()) {
        const auto blk = radio::tx_block_reason(field_frequency.value());
        stop_tx();
        txt_status.set(blk != radio::ghost::Block::None ? tx_block_text(blk) : "TX BLOCKED: [SAFE]");
        txt_status.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }

    const auto& m = sstv_modes[sstv_idx_];
    if (tx_step_ >= static_cast<uint32_t>(m.lines * 3)) {
        stop_tx();
        txt_status.set("SSTV PICTURE TX COMPLETE!");
        txt_status.set_style(ui::Theme::getInstance()->fg_green);
        if (!editing_freq_) {
            render_preview();
        }
        return;
    }

    uint32_t row = tx_step_ / 3;
    uint32_t comp = tx_step_ % 3;
    progressbar.set_value(tx_step_);

    if (comp == 0) {
        fetch_source_row(static_cast<uint16_t>(row), tx_row_rgb_);
        // Draw live red TX beam across preview canvas
        if (!editing_freq_) {
            uint16_t dy = static_cast<uint16_t>((row * IMG_H) / m.lines);
            if (dy < IMG_H) {
                const ui::Coord top_abs = static_cast<ui::Coord>(screen_rect().top() + IMG_VIEW_Y);
                display.fill_rectangle({0, static_cast<ui::Coord>(top_abs + dy), IMG_W, 1}, ui::Color::red());
            }
        }
    }

    tx_scanline_ = {};
    if ((tx_step_ == 0 && m.sync_on_first) || (comp == m.sync_index)) {
        tx_scanline_.start_tone.frequency = SSTV_F2D(1200);
        tx_scanline_.start_tone.duration = m.samples_per_sync;
        tx_scanline_.gap_tone.frequency = SSTV_F2D(1500);
        tx_scanline_.gap_tone.duration = m.samples_per_gap;
    } else {
        tx_scanline_.start_tone.duration = 0;
        if (m.gaps) {
            tx_scanline_.gap_tone.frequency = SSTV_F2D(1500);
            tx_scanline_.gap_tone.duration = m.samples_per_gap;
        }
    }

    uint8_t ch = tx_comp_map_[comp];
    for (uint16_t x = 0; x < 320; ++x) {
        tx_scanline_.luma[x] = tx_row_rgb_[x * 3 + ch];
    }

    baseband::set_fifo_data(reinterpret_cast<int8_t*>(&tx_scanline_));
    tx_step_++;
}

}  // namespace ui::external_app::sstv_cast
