/*
 * ARMED-GHOST-v9 SstvView - Live Full-Color SSTV Picture Receiver
 */
#include "ui_sstv_view.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "portapack.hpp"
#include "string_format.hpp"

#include <cstring>

using namespace portapack;
using namespace sstv;

namespace ui::external_app::sstv_view {

static constexpr int64_t kSstvRxFreqs[5] = {
    145800000LL, 145500000LL, 14230000LL, 433400000LL, 462562500LL};

SstvView::SstvView(ui::NavigationView& nav)
    : nav_{nav} {
    add_children({
        &field_frequency,
        &field_amp,
        &field_lna,
        &field_vga,
        &rssi,
        &field_vol,
        &field_preset,
        &field_mode,
        &txt_mod,
        &txt_status,
        &progressbar,
        &btn_run,
        &btn_mode,
        &btn_clr,
    });

    txt_mod.set_style(ui::Theme::getInstance()->fg_green);
    txt_status.set_style(ui::Theme::getInstance()->fg_cyan);

    field_preset.set_selected_index(0, false);
    field_mode.set_selected_index(0, false);  // PD120 ISS default
    field_frequency.set_value(145800000LL);
    field_frequency.set_step(12500);

    field_frequency.on_edit_shown = [this]() { paused_ = true; };
    field_frequency.on_edit_hidden = [this]() { paused_ = false; };
    field_frequency.updated = [this](rf::Frequency f) {
        txt_mod.set(f < 30'000'000LL ? "USB " : "FM  ");
    };

    field_preset.on_change = [this](size_t idx, ui::OptionsField::value_t) { apply_preset(idx); };
    field_mode.on_change = [this](size_t, ui::OptionsField::value_t v) {
        sstv_idx_ = static_cast<size_t>(v);
        if (active_) {
            stop_rx();
            start_rx();
        }
    };

    btn_run.on_select = [this](ui::Button&) {
        if (active_) stop_rx();
        else start_rx();
    };
    btn_mode.on_select = [this](ui::Button&) {
        field_mode.set_selected_index((field_mode.selected_index() + 1) % 5);
    };
    btn_clr.on_select = [this](ui::Button&) { clear_canvas(); };

    start_rx();
}

SstvView::~SstvView() {
    stop_rx();
    baseband::shutdown();
}

void SstvView::on_show() {
    View::on_show();
    if (!has_drawn_lines_) {
        clear_canvas();
    }
}

void SstvView::focus() {
    btn_run.focus();
}

void SstvView::paint(ui::Painter& painter) {
    View::paint(painter);
    const ui::Coord top_abs = static_cast<ui::Coord>(screen_rect().top() + IMG_VIEW_Y);
    painter.fill_rectangle({0, top_abs, IMG_W, IMG_H}, ui::Color(6, 8, 14));
    painter.draw_rectangle({0, top_abs, IMG_W, IMG_H}, ui::Color(25, 130, 175));
}

void SstvView::clear_canvas() {
    if (screen_rect().is_empty()) return;
    const ui::Coord top_abs = static_cast<ui::Coord>(screen_rect().top() + IMG_VIEW_Y);
    display.fill_rectangle({0, top_abs, IMG_W, IMG_H}, ui::Color(6, 8, 14));
    last_draw_y_ = -1;
    has_drawn_lines_ = false;
}

void SstvView::apply_preset(size_t idx) {
    if (idx >= 5) idx = 0;
    field_frequency.set_value(kSstvRxFreqs[idx]);
    receiver_model.set_target_frequency(kSstvRxFreqs[idx]);
    txt_mod.set(kSstvRxFreqs[idx] < 30'000'000LL ? "USB " : "FM  ");
    if (active_) {
        stop_rx();
        start_rx();
    }
}

void SstvView::reset_rx_state() {
    bmp_.close();
    bmp_lines_ = 0;
    bmp_deferred_ = true;
    last_draw_y_ = -1;
    pending_valid_ = false;
    pending_mask_ = 0;

    const auto& m = sstv_modes[sstv_idx_];
    rx_w_ = (m.pixels <= 800) ? m.pixels : 320;
    rx_h_ = (m.lines <= 616) ? m.lines : 256;
    progressbar.set_max(rx_h_);
    progressbar.set_value(0);
}

void SstvView::create_rx_bmp() {
    bmp_.close();
    bmp_lines_ = 0;
    bmp_deferred_ = false;

    ensure_directory(sstv_dir);
    ensure_directory(sstv_dir / u"VIEW");
    auto p = next_filename_matching_pattern(sstv_dir / u"VIEW/RX_????.BMP");
    if (!p.empty()) {
        bmp_.create(p, rx_w_, 1);
    }
}

void SstvView::start_rx() {
    stop_rx();
    baseband::shutdown();
    baseband::run_image(portapack::spi_flash::image_tag_sstv_rx);

    const auto& m = sstv_modes[sstv_idx_];
    uint8_t mod = (field_frequency.value() < 30'000'000LL) ? SSTV_MOD_USB : SSTV_MOD_FM;
    txt_mod.set(mod == SSTV_MOD_USB ? "USB " : "FM  ");
    baseband::set_sstvrx_data(m.vis_code, mod);
    baseband::set_sstvrx_phase_slant(0, 0);

    *reinterpret_cast<volatile uint8_t*>(&shared_memory.bb_data.data[CHUNK_FLAG_IDX]) = 0;
    reset_rx_state();
    if (!screen_rect().is_empty()) {
        clear_canvas();
    }

    audio::set_rate(audio::Rate::Hz_48000);
    audio::output::start();
    receiver_model.set_sampling_rate(3072000);
    receiver_model.set_baseband_bandwidth(1750000);
    receiver_model.set_squelch_level(1);
    receiver_model.set_hidden_offset(0);
    receiver_model.set_target_frequency(field_frequency.value());
    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.enable();

    active_ = true;
    btn_run.set_text("STOP RX");
    txt_status.set("RX LIVE: " + std::string(m.name) + " (AUTO-VIS)");
}

void SstvView::stop_rx() {
    active_ = false;
    bmp_.close();
    audio::output::stop();
    receiver_model.disable();
    btn_run.set_text("START RX");
}

void SstvView::on_rx_vis(uint8_t vis) {
    for (size_t i = 0; i < SSTV_MODES_NB; ++i) {
        if (sstv_modes[i].vis_code == vis) {
            sstv_idx_ = i;
            txt_status.set("VIS LOCK: " + std::string(sstv_modes[i].name));
            reset_rx_state();
            clear_canvas();
            create_rx_bmp();
            return;
        }
    }
}

void SstvView::on_rx_progress(uint16_t line, uint16_t total_lines) {
    if (line == 0xFFF3) {
        on_rx_vis(static_cast<uint8_t>(total_lines & 0xFF));
        return;
    }
    if (line >= 0xFFF0) return;

    std::memcpy(chunk_.data(), shared_memory.bb_data.data, chunk_.size());
    *reinterpret_cast<volatile uint8_t*>(&shared_memory.bb_data.data[CHUNK_FLAG_IDX]) = 0;

    if (total_lines != rx_h_) return;

    uint16_t enc = static_cast<uint16_t>(chunk_[0] | (chunk_[1] << 8));
    uint16_t cpl = static_cast<uint16_t>((rx_w_ + MAX_CHUNK_PX - 1) / MAX_CHUNK_PX);
    if (cpl == 0) cpl = 1;
    uint16_t cidx = static_cast<uint16_t>(enc % cpl);
    uint16_t lnum = static_cast<uint16_t>(enc / cpl);
    if (lnum >= rx_h_) return;

    if (!pending_valid_ || pending_line_ != lnum) {
        pending_line_ = lnum;
        pending_valid_ = true;
        pending_mask_ = 0;
        pending_rgb_.fill(0);
    }

    uint16_t px_off = static_cast<uint16_t>(cidx * MAX_CHUNK_PX);
    uint16_t rem = (px_off < rx_w_) ? static_cast<uint16_t>(rx_w_ - px_off) : 0;
    uint16_t cpx = (rem > MAX_CHUNK_PX) ? MAX_CHUNK_PX : rem;
    uint16_t cbytes = static_cast<uint16_t>(cpx * 3);
    if (cbytes > 0 && static_cast<size_t>(px_off * 3 + cbytes) <= pending_rgb_.size()) {
        std::memcpy(pending_rgb_.data() + px_off * 3, chunk_.data() + CHUNK_HDR_BYTES, cbytes);
    }

    pending_mask_ |= static_cast<uint8_t>(1u << (cidx & 7u));
    uint8_t req_mask = (cpl >= 8) ? 0xFFu : static_cast<uint8_t>((1u << cpl) - 1u);
    if (pending_mask_ != req_mask) return;

    pending_valid_ = false;
    pending_mask_ = 0;
    progressbar.set_value(lnum + 1);

    int32_t dy = static_cast<int32_t>((static_cast<uint32_t>(lnum) * IMG_H) / rx_h_);
    if (!screen_rect().is_empty() && dy != last_draw_y_ && dy < IMG_H) {
        last_draw_y_ = dy;
        has_drawn_lines_ = true;
        for (uint16_t x = 0; x < IMG_W; ++x) {
            uint16_t sx = static_cast<uint16_t>((static_cast<uint32_t>(x) * rx_w_) / IMG_W);
            line_buf_[x] = ui::Color(pending_rgb_[sx * 3 + 0], pending_rgb_[sx * 3 + 1], pending_rgb_[sx * 3 + 2]);
        }
        const ui::Coord top_abs = static_cast<ui::Coord>(screen_rect().top() + IMG_VIEW_Y);
        display.render_line({0, static_cast<ui::Coord>(top_abs + dy)}, IMG_W, line_buf_);
        if (dy + 1 < IMG_H) {
            display.fill_rectangle({0, static_cast<ui::Coord>(top_abs + dy + 1), IMG_W, 1}, ui::Color::cyan());
        }
    }

    if (bmp_deferred_ && !bmp_.is_loaded()) {
        create_rx_bmp();
    }
    if (bmp_.is_loaded()) {
        if (bmp_.get_real_height() <= lnum) bmp_.expand_y(lnum + 1);
        bmp_.seek(0, lnum);
        for (uint16_t x = 0; x < rx_w_; ++x) {
            ui::Color px(pending_rgb_[x * 3 + 0], pending_rgb_[x * 3 + 1], pending_rgb_[x * 3 + 2]);
            bmp_.write_next_px(px);
        }
        bmp_lines_++;
    }
}

}  // namespace ui::external_app::sstv_view
