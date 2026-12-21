/*
 * ARMED-GHOST-v8 SatImage - Live Weather Satellite False-Color Imager
 */
#include "ui_sat_image.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "portapack.hpp"
#include "string_format.hpp"

using namespace portapack;

namespace ui::external_app::sat_image {

SatImageView::SatImageView(ui::NavigationView& nav)
    : nav_{nav} {
    baseband::run_image(portapack::spi_flash::image_tag_noaaapt_rx);

    add_children({
        &field_frequency,
        &field_rf_amp,
        &field_lna,
        &field_vga,
        &rssi,
        &field_volume,
        &field_sat,
        &field_palette,
        &txt_status,
        &txt_lines,
        &btn_rec,
        &btn_clear,
    });

    for (size_t i = 0; i < 240; ++i) {
        cursor_line_[i] = ui::Color::cyan();
    }

    txt_status.set_style(ui::Theme::getInstance()->fg_yellow);
    txt_lines.set_style(ui::Theme::getInstance()->fg_cyan);

    field_frequency.set_step(100);
    field_frequency.on_edit_shown = [this]() { paused_ = true; };
    field_frequency.on_edit_hidden = [this]() {
        paused_ = false;
        clear_canvas();
    };

    field_sat.on_change = [this](size_t idx, ui::OptionsField::value_t) {
        apply_satellite(idx);
    };

    field_palette.on_change = [this](size_t, ui::OptionsField::value_t v) {
        palette_ = static_cast<SatPalette>(v);
    };

    btn_rec.on_select = [this](ui::Button&) { toggle_bmp_record(); };
    btn_clear.on_select = [this](ui::Button&) { clear_canvas(); };

    audio::set_rate(audio::Rate::Hz_12000);
    audio::output::start();

    receiver_model.set_hidden_offset(0);
    receiver_model.set_baseband_bandwidth(1750000);
    receiver_model.set_sampling_rate(3072000);
    if (!settings_.loaded()) {
        field_lna.set_value(32);
        field_vga.set_value(32);
    }
    receiver_model.enable();

    apply_satellite(0);  // NOAA-19 137.100 MHz
    baseband::set_noaaapt_config();
}

SatImageView::~SatImageView() {
    stopping_ = true;
    receiver_model.set_hidden_offset(0);
    bmp_.close();
    receiver_model.disable();
    baseband::shutdown();
    audio::output::stop();
}

void SatImageView::on_show() {
    View::on_show();
    if (!has_drawn_lines_) {
        clear_canvas();
    }
}

void SatImageView::focus() {
    field_sat.focus();
}

void SatImageView::paint(ui::Painter& painter) {
    View::paint(painter);
    const ui::Coord top_abs = static_cast<ui::Coord>(screen_rect().top() + CANVAS_VIEW_Y);
    painter.fill_rectangle({0, top_abs, 240, CANVAS_HEIGHT}, ui::Color(4, 10, 22));
    painter.draw_rectangle({0, top_abs, 240, CANVAS_HEIGHT}, ui::Color(20, 90, 140));
}

ui::Color SatImageView::colorize_apt(uint8_t px) const {
    switch (palette_) {
        case SatPalette::IR_THERM: {
            // NOAA IR thermal cloud-top enhancement
            if (px < 70) {
                return ui::Color(static_cast<uint8_t>(px >> 1),
                                 static_cast<uint8_t>(px >> 1),
                                 static_cast<uint8_t>(30 + px * 2));
            } else if (px < 140) {
                uint8_t t = static_cast<uint8_t>(px - 70);
                return ui::Color(static_cast<uint8_t>(35 + t * 2),
                                 static_cast<uint8_t>(80 + t * 2),
                                 static_cast<uint8_t>(170 + t));
            } else if (px < 205) {
                uint8_t t = static_cast<uint8_t>(px - 140);
                return ui::Color(255,
                                 static_cast<uint8_t>(240 - t * 2),
                                 static_cast<uint8_t>(180 - t * 2));
            } else {
                uint8_t t = static_cast<uint8_t>(px - 205);
                return ui::Color(255,
                                 static_cast<uint8_t>(60 + t * 3),
                                 static_cast<uint8_t>(40 + t * 4));
            }
        }
        case SatPalette::MSA_EARTH: {
            // Multispectral Ocean / Land / Cloud false color
            if (px < 85) {
                return ui::Color(8, static_cast<uint8_t>(25 + (px >> 1)), static_cast<uint8_t>(75 + px * 2));
            } else if (px < 155) {
                uint8_t t = static_cast<uint8_t>(px - 85);
                return ui::Color(static_cast<uint8_t>(28 + t),
                                 static_cast<uint8_t>(95 + t * 2),
                                 static_cast<uint8_t>(48 + (t >> 1)));
            } else {
                uint8_t w = static_cast<uint8_t>(165 + ((px - 155) * 9) / 10);
                return ui::Color(w, w, w);
            }
        }
        case SatPalette::RAW_GRAY:
        default:
            return ui::Color(px, px, px);
    }
}

void SatImageView::apply_satellite(size_t idx) {
    static constexpr int64_t kSatFreqs[5] = {
        137100000LL,
        137620000LL,
        137912500LL,
        137900000LL,
        162550000LL,
    };
    if (idx >= 5) idx = 0;
    field_frequency.set_value(kSatFreqs[idx]);
    receiver_model.set_target_frequency(kSatFreqs[idx]);
    clear_canvas();
}

void SatImageView::clear_canvas() {
    line_num_ = 0;
    line_in_part_ = 0;
    has_drawn_lines_ = false;
    if (screen_rect().is_empty()) return;
    const ui::Coord top_abs = static_cast<ui::Coord>(screen_rect().top() + CANVAS_VIEW_Y);
    display.fill_rectangle({0, top_abs, 240, CANVAS_HEIGHT}, ui::Color(4, 10, 22));
    display.fill_rectangle({0, top_abs, 240, 1}, ui::Color(20, 90, 140));
}

void SatImageView::toggle_bmp_record() {
    if (bmp_.is_loaded()) {
        bmp_.close();
        btn_rec.set_text("REC BMP");
        txt_status.set("BMP SAVED OK");
        txt_status.set_style(ui::Theme::getInstance()->fg_green);
        return;
    }
    ensure_directory(u"/BMP");
    ensure_directory(u"/BMP/SATIMAGE");
    auto path = next_filename_matching_pattern(u"/BMP/SATIMAGE/SAT_????.BMP");
    if (!path.empty() && bmp_.create(path, APT_LINE_WIDTH, 1)) {
        btn_rec.set_text("STOP REC");
        txt_status.set("REC: " + path.filename().string());
        txt_status.set_style(ui::Theme::getInstance()->fg_red);
    } else {
        txt_status.set("SD CARD ERR!");
        txt_status.set_style(ui::Theme::getInstance()->fg_red);
    }
}

void SatImageView::on_status(const NoaaAptRxStatusDataMessage& msg) {
    if (msg.state == 0) {
        txt_status.set("WAIT APT SYNC...");
        txt_status.set_style(ui::Theme::getInstance()->fg_yellow);
    } else if (msg.state == 1) {
        txt_status.set("CARRIER SYNCED!");
        txt_status.set_style(ui::Theme::getInstance()->fg_cyan);
    } else if (msg.state == 2) {
        txt_status.set("LIVE SAT IMAGE");
        txt_status.set_style(ui::Theme::getInstance()->fg_green);
    }
}

void SatImageView::on_image(const NoaaAptRxImageDataMessage& msg) {
    if (screen_rect().is_empty()) return;
    const ui::Coord top_abs = static_cast<ui::Coord>(screen_rect().top() + CANVAS_VIEW_Y);

    for (uint16_t i = 0; i < msg.cnt; ++i) {
        ui::Color pxl = colorize_apt(msg.image[i]);
        if (bmp_.is_loaded()) {
            bmp_.write_next_px(pxl);
        }

        uint16_t xpos = static_cast<uint16_t>((static_cast<uint32_t>(line_in_part_) * 240u) / APT_LINE_WIDTH);
        if (xpos >= 240) xpos = 239;
        line_buffer_[xpos] = pxl;

        line_in_part_++;
        if (line_in_part_ >= APT_LINE_WIDTH) {
            line_in_part_ = 0;

            ui::Coord draw_y = static_cast<ui::Coord>(top_abs + line_num_);
            portapack::display.render_line({0, draw_y}, 240, line_buffer_);
            has_drawn_lines_ = true;

            // Paint bright scan-head line 1 row below active row
            ui::Coord next_y = static_cast<ui::Coord>(top_abs + ((line_num_ + 1) % CANVAS_HEIGHT));
            portapack::display.render_line({0, next_y}, 240, cursor_line_);

            line_num_++;
            if (line_num_ >= CANVAS_HEIGHT) line_num_ = 0;

            total_lines_++;
            if ((total_lines_ & 3u) == 0) {
                txt_lines.set("LINES: " + to_string_dec_uint(total_lines_, 4, '0'));
            }
            if (bmp_.is_loaded()) {
                bmp_.expand_y_delta(1);
            }
        }
    }
}

}  // namespace ui::external_app::sat_image
