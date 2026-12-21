/*
 * ARMED-GHOST-v9 TouchPaint - Interactive Touchscreen RF Waterfall Studio
 */
#include "ui_touch_paint.hpp"

#include "portapack.hpp"
#include "radio.hpp"
#include "string_format.hpp"

#include <algorithm>

using namespace portapack;

namespace ui::external_app::touch_paint {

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

/* PaintCanvas ***********************************************************/

bool PaintCanvas::on_touch(const ui::TouchEvent event) {
    if (!rows_) return false;
    if (event.type != ui::TouchEvent::Type::Start && event.type != ui::TouchEvent::Type::Move) {
        return false;
    }
    const auto r = screen_rect();
    if (!r.contains(event.point)) return false;

    int32_t col = (event.point.x() - r.left()) / 7;
    int32_t row = (event.point.y() - r.top()) / 7;
    if (col < 0 || col >= GRID_W || row < 0 || row >= GRID_H) return false;

    uint32_t mask = (1u << col);
    uint32_t prev = (*rows_)[static_cast<size_t>(row)];
    if (erase_mode_)
        (*rows_)[static_cast<size_t>(row)] &= ~mask;
    else
        (*rows_)[static_cast<size_t>(row)] |= mask;

    if ((*rows_)[static_cast<size_t>(row)] != prev) {
        set_dirty();
    }
    return true;
}

void PaintCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    painter.fill_rectangle(r, ui::Color(6, 6, 16));

    if (rows_) {
        for (uint16_t y = 0; y < GRID_H; ++y) {
            uint32_t row_bits = (*rows_)[y];
            int16_t py = static_cast<int16_t>(r.top() + y * 7);
            bool is_tx_row = (static_cast<int16_t>(y) == tx_row_);
            for (uint16_t x = 0; x < GRID_W; ++x) {
                int16_t px = static_cast<int16_t>(r.left() + x * 7);
                bool lit = ((row_bits >> x) & 1u) != 0;
                ui::Color col;
                if (lit) {
                    col = is_tx_row ? ui::Color::yellow() : ui::Color(255, 60, 220);
                } else {
                    col = is_tx_row ? ui::Color(55, 20, 45) : ui::Color(16, 18, 34);
                }
                painter.fill_rectangle({static_cast<ui::Coord>(px + 1), static_cast<ui::Coord>(py + 1), 5, 5}, col);
            }
        }
    }

    painter.draw_rectangle(r, (tx_row_ >= 0) ? ui::Color::red() : ui::Color(160, 50, 190));
}

/* TouchPaintView ********************************************************/

TouchPaintView::TouchPaintView(ui::NavigationView& nav)
    : nav_{nav} {
    baseband::run_image(spi_flash::image_tag_spectrum_painter);

    add_children({
        &field_frequency,
        &lbl_g,
        &field_gain,
        &lbl_a,
        &field_amp,
        &field_bw,
        &lbl_dur,
        &field_dur,
        &lbl_sec,
        &check_loop,
        &txt_mode,
        &canvas,
        &progressbar,
        &txt_status,
        &btn_stamp,
        &btn_brush,
        &btn_inv,
        &btn_clear,
        &btn_tx,
    });

    lbl_g.set_style(ui::Theme::getInstance()->fg_light);
    lbl_a.set_style(ui::Theme::getInstance()->fg_light);
    lbl_dur.set_style(ui::Theme::getInstance()->fg_light);
    lbl_sec.set_style(ui::Theme::getInstance()->fg_light);
    txt_mode.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_status.set_style(ui::Theme::getInstance()->fg_yellow);

    tx_line_buf_.assign(TX_WIDTH, 0);
    tx_zero_buf_.assign(TX_WIDTH, 0);

    field_frequency.set_value(433920000LL);
    field_frequency.set_step(10000);

    field_gain.set_value(std::min<int32_t>(transmitter_model.tx_gain(), radio::tx_gain_clamp_db()), false);
    field_gain.on_change = [this](int32_t v) {
        const int32_t max_g = static_cast<int32_t>(radio::tx_gain_clamp_db());
        if (v > max_g) {
            field_gain.set_value(max_g, false);
            v = max_g;
        }
        transmitter_model.set_tx_gain(static_cast<uint8_t>(v));
    };

    field_amp.set_value(0, false);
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

    field_bw.set_selected_index(2, false);  // 1M default
    field_bw.on_change = [this](size_t, ui::OptionsField::value_t bw) {
        if (tx_active_) {
            baseband::set_spectrum_painter_config(TX_WIDTH, GRID_H, true, bw);
        }
    };

    field_dur.set_value(8);

    btn_stamp.on_select = [this](ui::Button&) {
        stamp_idx_ = (stamp_idx_ + 1) % 5;
        load_stamp(stamp_idx_);
    };

    btn_brush.on_select = [this](ui::Button&) {
        erase_mode_ = !erase_mode_;
        canvas.set_erase(erase_mode_);
        btn_brush.set_text(erase_mode_ ? "DRAW" : "ERASE");
        txt_mode.set(erase_mode_ ? "BRUSH: ERASE" : "BRUSH: DRAW");
    };

    btn_inv.on_select = [this](ui::Button&) { invert_canvas(); };
    btn_clear.on_select = [this](ui::Button&) { clear_canvas(); };

    btn_tx.on_select = [this](ui::Button&) {
        if (tx_active_) {
            stop_tx();
            txt_status.set("TX STOPPED - STANDBY");
            txt_status.set_style(ui::Theme::getInstance()->fg_yellow);
        } else {
            begin_tx();
        }
    };

    canvas.set_grid(&grid_);
    load_stamp(0);
}

TouchPaintView::~TouchPaintView() {
    stop_tx();
    baseband::shutdown();
}

void TouchPaintView::focus() {
    btn_tx.focus();
}

void TouchPaintView::load_stamp(size_t idx) {
    grid_.fill(0);
    txt_status.set_style(ui::Theme::getInstance()->fg_yellow);
    if (idx == 0) {
        // GHOST emblem (centered 32x20)
        static constexpr uint32_t kGhost[GRID_H] = {
            0x00000000u, 0x000FF000u, 0x003FFC00u, 0x007FFE00u,
            0x00FFFF00u, 0x01FFFF80u, 0x01E7E780u, 0x01C3C380u,
            0x01E7E780u, 0x01FFFF80u, 0x01FF7F80u, 0x01FFFF80u,
            0x01FFFF80u, 0x01FFFF80u, 0x01FFFF80u, 0x01F3CF80u,
            0x01E18780u, 0x00C00300u, 0x00000000u, 0x00000000u,
        };
        for (size_t i = 0; i < GRID_H; ++i) grid_[i] = kGhost[i];
        txt_status.set("STAMP: M1DKN1GHT (DRAW/EDIT)");
    } else if (idx == 1) {
        // Bullseye Target Crosshair
        for (int y = 0; y < GRID_H; ++y) {
            for (int x = 0; x < GRID_W; ++x) {
                int dx = x - 15;
                int dy = y - 10;
                int d2 = dx * dx + dy * dy;
                if ((d2 >= 56 && d2 <= 81) || (d2 >= 16 && d2 <= 28) ||
                    (dx == 0 && (y % 2 == 0)) || (dy == 0 && (x % 2 == 0))) {
                    grid_[static_cast<size_t>(y)] |= (1u << x);
                }
            }
        }
        txt_status.set("STAMP: RF TARGET RETICLE");
    } else if (idx == 2) {
        // Bold Sine Wave + Axis
        static constexpr int8_t kSinRow[32] = {
            10, 8, 6, 4, 3, 2, 2, 3, 4, 6, 8, 10, 12, 14, 16, 17,
            18, 18, 17, 16, 14, 12, 10, 8, 6, 4, 3, 2, 3, 4, 6, 8};
        for (int x = 0; x < 32; ++x) {
            int r = kSinRow[x];
            grid_[static_cast<size_t>(r)] |= (1u << x);
            if (r + 1 < GRID_H) grid_[static_cast<size_t>(r + 1)] |= (1u << x);
        }
        txt_status.set("STAMP: SINE SWEEP PATTERN");
    } else if (idx == 3) {
        // Tactical Chevrons
        for (int y = 0; y < GRID_H; ++y) {
            for (int x = 0; x < GRID_W; ++x) {
                int d = (x < 16) ? (15 - x) : (x - 16);
                if (((y + d) % 6) < 2) {
                    grid_[static_cast<size_t>(y)] |= (1u << x);
                }
            }
        }
        txt_status.set("STAMP: CHEVRON BEACON");
    } else {
        // Multi-carrier Comb / Linearity Bars
        for (int y = 2; y < GRID_H - 2; ++y) {
            grid_[static_cast<size_t>(y)] = 0x84210842u;
        }
        txt_status.set("STAMP: MULTI-CARRIER COMB");
    }
    canvas.set_dirty();
}

void TouchPaintView::invert_canvas() {
    for (auto& row : grid_) row = ~row;
    txt_status.set_style(ui::Theme::getInstance()->fg_yellow);
    txt_status.set("CANVAS INVERTED");
    canvas.set_dirty();
}

void TouchPaintView::clear_canvas() {
    grid_.fill(0);
    txt_status.set_style(ui::Theme::getInstance()->fg_yellow);
    txt_status.set("CANVAS CLEARED - DRAW NOW");
    canvas.set_dirty();
}

void TouchPaintView::begin_tx() {
    const auto target_freq = field_frequency.value();
    const auto blk = radio::tx_block_reason(target_freq);
    if (blk != radio::ghost::Block::None) {
        txt_status.set(tx_block_text(blk));
        txt_status.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }

    const uint8_t tx_g = std::min<uint8_t>(static_cast<uint8_t>(field_gain.value()), radio::tx_gain_clamp_db());
    if (field_gain.value() != tx_g) {
        field_gain.set_value(tx_g, false);
    }
    transmitter_model.set_target_frequency(target_freq);
    transmitter_model.set_baseband_bandwidth(1'750'000);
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

    progressbar.set_max(GRID_H);
    progressbar.set_value(0);
    btn_tx.set_text("STOP SPECTRUM PAINT");
    txt_status.set("PAINTING RF WATERFALL...");
    txt_status.set_style(ui::Theme::getInstance()->fg_red);

    baseband::set_spectrum_painter_config(TX_WIDTH, GRID_H, false, field_bw.selected_index_value());
}

void TouchPaintView::start_fifo_stream() {
    if (!radio::tx_active()) {
        stop_tx();
        return;
    }
    tx_line_ = 0;
    tx_active_ = true;
    tx_start_time_ = chTimeNow();
}

void TouchPaintView::stop_tx() {
    tx_active_ = false;
    tx_line_ = 0;
    transmitter_model.disable();
    canvas.set_tx_row(-1);
    progressbar.set_value(0);
    btn_tx.set_text("TX SPECTRUM PAINT");
}

void TouchPaintView::on_frame_sync() {
    if (!tx_active_ || !fifo_) return;
    if (!radio::tx_active()) {
        const auto blk = radio::tx_block_reason(field_frequency.value());
        stop_tx();
        txt_status.set(blk != radio::ghost::Block::None ? tx_block_text(blk) : "TX BLOCKED: [SAFE]");
        txt_status.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }
    if (!fifo_->is_empty()) return;

    int32_t dur_ms = field_dur.value() * 1000;
    int32_t elapsed = static_cast<int32_t>(chTimeNow() - tx_start_time_);

    if (elapsed >= dur_ms) {
        if (check_loop.value()) {
            tx_start_time_ = chTimeNow();
            elapsed = 0;
            tx_line_ = 0;
        } else {
            fifo_->in(tx_zero_buf_);
            stop_tx();
            txt_status.set("WATERFALL PAINT DONE");
            txt_status.set_style(ui::Theme::getInstance()->fg_green);
            return;
        }
    }

    uint16_t cur = static_cast<uint16_t>((elapsed * GRID_H) / dur_ms);
    if (cur >= GRID_H) cur = GRID_H - 1;
    tx_line_ = cur;
    progressbar.set_value(cur + 1);

    // Send bottom-to-top so waterfall displays upright on receiver!
    uint16_t grid_row = static_cast<uint16_t>(GRID_H - 1 - cur);
    canvas.set_tx_row(static_cast<int16_t>(grid_row));

    uint32_t bits = grid_[grid_row];
    for (uint16_t col = 0; col < GRID_W; ++col) {
        uint8_t val = ((bits >> col) & 1u) ? 255u : 0u;
        tx_line_buf_[col * 4 + 0] = val;
        tx_line_buf_[col * 4 + 1] = val;
        tx_line_buf_[col * 4 + 2] = val;
        tx_line_buf_[col * 4 + 3] = val;
    }
    fifo_->in(tx_line_buf_);
}

}  // namespace ui::external_app::touch_paint
