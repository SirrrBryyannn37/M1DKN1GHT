/*
 * ARMED-GHOST-v9 PulseForge - Interactive Sub-GHz Waveform Forge Implementation
 */
#include "ui_pulse_forge.hpp"

#include "baseband_api.hpp"
#include "portapack.hpp"
#include "radio.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

using namespace portapack;

namespace ui::external_app::pulse_forge {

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

/* PulseCanvas ***********************************************************/

void PulseCanvas::set_bits(const std::array<uint8_t, NUM_BITS>* bits, size_t active_len, size_t cursor, bool tx_active) {
    bits_ = bits;
    active_len_ = (active_len > NUM_BITS) ? NUM_BITS : active_len;
    cursor_ = cursor % NUM_BITS;
    tx_active_ = tx_active;
    set_dirty();
}

bool PulseCanvas::on_touch(const ui::TouchEvent event) {
    if (event.type != ui::TouchEvent::Type::Start) return false;
    const auto r = screen_rect();
    if (!r.contains(event.point)) return false;

    int32_t lx = event.point.x() - (r.left() + 8);
    int32_t ly = event.point.y() - r.top();
    if (lx < 0 || ly < 0) return false;

    size_t col = static_cast<size_t>(lx / 14);
    size_t row = static_cast<size_t>(ly / 32);
    if (col >= 16 || row >= 4) return false;

    size_t idx = row * 16 + col;
    if (idx < active_len_ && on_toggle_bit) {
        on_toggle_bit(idx);
        return true;
    }
    return false;
}

void PulseCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg(6, 11, 16);
    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, tx_active_ ? ui::Color::red() : ui::Color(200, 120, 20));

    const int16_t row_h = 32;
    const int16_t cell_w = 14;
    const int16_t left_x = static_cast<int16_t>(r.left() + 8);

    // Draw 4 square-wave trace rows x 16 bits
    for (size_t row = 0; row < 4; ++row) {
        int16_t ry = static_cast<int16_t>(r.top() + static_cast<int16_t>(row) * row_h);
        if (row > 0) {
            painter.draw_hline({static_cast<ui::Coord>(r.left() + 1), ry}, r.width() - 2, ui::Color(22, 44, 60));
        }

        // Row label
        char rtag[3] = {'R', static_cast<char>('1' + row), '\0'};
        painter.draw_string({static_cast<ui::Coord>(r.left() + 1), static_cast<ui::Coord>(ry + 2)},
                            ui::font::fixed_5x8, ui::Color(90, 130, 150), bg, rtag);

        if (!bits_) continue;

        for (size_t col = 0; col < 16; ++col) {
            size_t idx = row * 16 + col;
            if (idx >= active_len_) break;

            int16_t x = static_cast<int16_t>(left_x + static_cast<int16_t>(col) * cell_w);
            int16_t y_hi = static_cast<int16_t>(ry + 8);
            int16_t y_lo = static_cast<int16_t>(ry + 24);
            bool hi = ((*bits_)[idx] != 0);

            // Subtle vertical nibble divider every 4 bits
            if ((col & 3u) == 0 && col > 0) {
                painter.draw_vline({x, static_cast<ui::Coord>(ry + 2)}, row_h - 4, ui::Color(20, 38, 52));
            }

            // Selection cursor highlight
            if (idx == cursor_) {
                painter.draw_rectangle({x, static_cast<ui::Coord>(ry + 3), cell_w, row_h - 6}, ui::Color::yellow());
            }

            // Transition edge from previous bit in same row
            if (col > 0) {
                bool prev_hi = ((*bits_)[idx - 1] != 0);
                if (hi != prev_hi) {
                    painter.draw_vline({x, y_hi}, 18, ui::Color::cyan());
                }
            }

            if (hi) {
                ui::Color fill_col = tx_active_ ? ui::Color(90, 22, 16) : ui::Color(14, 58, 30);
                ui::Color top_col = tx_active_ ? ui::Color::red() : ui::Color(60, 255, 130);
                painter.fill_rectangle({static_cast<ui::Coord>(x + 1), static_cast<ui::Coord>(y_hi + 2), cell_w - 2, 14}, fill_col);
                painter.fill_rectangle({x, y_hi, cell_w, 2}, top_col);
            } else {
                painter.fill_rectangle({x, y_lo, cell_w, 2}, ui::Color(0, 125, 165));
            }
        }
    }
}

/* PulseForgeView ********************************************************/

PulseForgeView::PulseForgeView(ui::NavigationView& nav)
    : nav_{nav} {
    baseband::run_image(portapack::spi_flash::image_tag_ook);

    add_children({
        &field_frequency,
        &tx_view,
        &field_template,
        &lbl_rate,
        &field_rate,
        &lbl_rep,
        &field_repeat,
        &txt_tx_badge,
        &txt_hex,
        &canvas,
        &progressbar,
        &txt_status,
        &btn_load,
        &btn_inv,
        &btn_shift,
        &btn_save,
        &btn_tx,
        &btn_315,
        &btn_433,
        &btn_915,
    });

    lbl_rate.set_style(ui::Theme::getInstance()->fg_light);
    lbl_rep.set_style(ui::Theme::getInstance()->fg_light);
    txt_tx_badge.set_style(ui::Theme::getInstance()->fg_green);
    txt_hex.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_status.set_style(ui::Theme::getInstance()->fg_yellow);

    field_frequency.set_value(433920000LL);
    field_rate.set_value(2500);
    field_repeat.set_value(5);

    field_template.on_change = [this](size_t idx, ui::OptionsField::value_t) {
        load_template(idx);
    };

    canvas.on_toggle_bit = [this](size_t idx) {
        cursor_ = idx;
        toggle_bit(idx);
    };

    btn_load.on_select = [this](ui::Button&) {
        auto open_view = nav_.push<ui::FileLoadView>(".SUB");
        ensure_directory(subghz_dir);
        open_view->push_dir(subghz_dir);
        open_view->on_changed = [this](std::filesystem::path p) {
            nav_.set_on_pop([this, p]() {
                load_sub_file(p);
            });
        };
    };

    btn_inv.on_select = [this](ui::Button&) { invert_bits(); };
    btn_shift.on_select = [this](ui::Button&) { shift_bits(); };
    btn_save.on_select = [this](ui::Button&) { save_ook_preset(); };

    btn_tx.on_select = [this](ui::Button&) {
        if (is_tx_)
            stop_tx();
        else
            start_tx();
    };

    btn_315.on_select = [this](ui::Button&) {
        field_frequency.set_value(315000000LL);
        txt_status.set("FREQ: 315.000 MHz (US FOB)");
    };
    btn_433.on_select = [this](ui::Button&) {
        field_frequency.set_value(433920000LL);
        txt_status.set("FREQ: 433.920 MHz (ISM)");
    };
    btn_915.on_select = [this](ui::Button&) {
        field_frequency.set_value(915000000LL);
        txt_status.set("FREQ: 915.000 MHz (US ISM)");
    };

    load_template(0);
}

PulseForgeView::~PulseForgeView() {
    stop_tx();
    baseband::shutdown();
}

void PulseForgeView::focus() {
    btn_tx.focus();
}

bool PulseForgeView::on_encoder(const ui::EncoderEvent delta) {
    int32_t next = static_cast<int32_t>(cursor_) + (delta > 0 ? 1 : -1);
    if (next < 0) next = static_cast<int32_t>(bit_len_ - 1);
    if (next >= static_cast<int32_t>(bit_len_)) next = 0;
    cursor_ = static_cast<size_t>(next);
    canvas.set_bits(&bits_, bit_len_, cursor_, is_tx_);
    return true;
}

void PulseForgeView::load_template(size_t idx) {
    bits_.fill(0);
    bit_len_ = NUM_BITS;

    if (idx == 0) {
        // EV1527-style 1:3 pulse pattern (16 symbols -> 64 chips)
        static constexpr uint16_t kWord = 0xA53C;
        for (size_t i = 0; i < 16; ++i) {
            bool b = ((kWord >> (15 - i)) & 1u) != 0;
            bits_[i * 4 + 0] = 1;
            bits_[i * 4 + 1] = b ? 1 : 0;
            bits_[i * 4 + 2] = b ? 1 : 0;
            bits_[i * 4 + 3] = 0;
        }
        field_rate.set_value(3000);
        txt_status.set("TPL: EV1527 1:3 OOK BURST");
    } else if (idx == 1) {
        // PT2262-style paired pulse code
        static constexpr uint32_t kPattern = 0xD553C35Au;
        for (size_t i = 0; i < 64; ++i) {
            bits_[i] = ((kPattern >> (31 - (i % 32))) & 1u) ? 1 : 0;
        }
        field_rate.set_value(2800);
        txt_status.set("TPL: PT2262 TRINARY OOK");
    } else if (idx == 2) {
        // Clean 50% alternating calibration square wave
        for (size_t i = 0; i < 64; ++i) bits_[i] = (i & 1u) ? 0 : 1;
        field_rate.set_value(2000);
        txt_status.set("TPL: 50% CAL SQUARE WAVE");
    } else if (idx == 3) {
        // Preamble + Sync + Data burst
        for (size_t i = 0; i < 16; ++i) bits_[i] = (i & 1u) ? 0 : 1;
        for (size_t i = 16; i < 24; ++i) bits_[i] = (i < 20) ? 1 : 0;
        for (size_t i = 24; i < 64; ++i) bits_[i] = (((i * 7) ^ 0x15) & 2) ? 1 : 0;
        field_rate.set_value(3200);
        txt_status.set("TPL: PREAMBLE + SYNC FRAME");
    } else {
        // Variable pulse-width sweep
        size_t pos = 0;
        for (size_t w = 1; w <= 5 && pos < 64; ++w) {
            for (size_t k = 0; k < w && pos < 64; ++k) bits_[pos++] = 1;
            for (size_t k = 0; k < w && pos < 64; ++k) bits_[pos++] = 0;
        }
        while (pos < 64) {
            bits_[pos] = (pos & 2u) ? 1 : 0;
            pos++;
        }
        field_rate.set_value(2400);
        txt_status.set("TPL: WIDTH CHIRP TEST");
    }
    refresh_ui();
}

void PulseForgeView::load_sub_file(const std::filesystem::path& path) {
    auto meta = read_flippersub_file(path);
    if (!meta.is_valid()) {
        txt_status.set("ERR: BAD .SUB FILE");
        return;
    }

    if (meta.value().center_frequency >= 1000000LL) {
        field_frequency.set_value(meta.value().center_frequency);
    }

    File f{};
    if (f.open(path).is_valid()) {
        txt_status.set("ERR: OPEN FAILED");
        return;
    }

    if (meta.value().protocol != FLIPPER_PROTO_RAW) {
        txt_status.set("ERR: RAW .SUB ONLY");
        return;
    }

    seek_flipper_raw_first_data(f);
    // Sample first 64 chips quantized to estimated base pulse duration
    int32_t raw_buf[48]{};
    size_t n = 0;
    int32_t min_us = 10000;
    while (n < 48) {
        auto d = read_flipper_raw_next_data(f);
        if (!d.is_valid()) break;
        raw_buf[n++] = d.value();
        int32_t a = (d.value() >= 0) ? d.value() : -d.value();
        if (a >= 80 && a < min_us) min_us = a;
    }
    f.close();

    if (n == 0) {
        txt_status.set("ERR: EMPTY .SUB");
        return;
    }
    if (min_us < 120 || min_us >= 10000) min_us = 350;

    bits_.fill(0);
    size_t out = 0;
    for (size_t i = 0; i < n && out < NUM_BITS; ++i) {
        bool hi = (raw_buf[i] >= 0);
        int32_t a = hi ? raw_buf[i] : -raw_buf[i];
        int32_t chips = (a + min_us / 2) / min_us;
        if (chips < 1) chips = 1;
        if (chips > 6) chips = 6;
        for (int32_t c = 0; c < chips && out < NUM_BITS; ++c) {
            bits_[out++] = hi ? 1 : 0;
        }
    }
    bit_len_ = (out >= 8) ? out : NUM_BITS;

    int32_t sr = 1000000 / min_us;
    if (sr < 200) sr = 200;
    if (sr > 8000) sr = 8000;
    field_rate.set_value(sr);

    txt_status.set("LOADED: " + path.filename().string());
    refresh_ui();
}

void PulseForgeView::save_ook_preset() {
    ensure_directory(ook_editor_dir);
    auto path = next_filename_matching_pattern(ook_editor_dir / u"FORGE_????.OOK");
    if (path.empty()) {
        txt_status.set("SD ERR: CANNOT SAVE");
        return;
    }
    ook_data_.frequency = field_frequency.value();
    ook_data_.sample_rate = 2280000U;
    ook_data_.symbol_rate = static_cast<uint16_t>(field_rate.value());
    ook_data_.repeat = static_cast<uint16_t>(field_repeat.value());
    ook_data_.pause_symbol_duration = 40;
    ook_data_.payload.clear();
    for (size_t i = 0; i < bit_len_; ++i) {
        ook_data_.payload.push_back(bits_[i] ? '1' : '0');
    }
    if (save_ook_file(ook_data_, path)) {
        txt_status.set("SAVED: " + path.filename().string());
    } else {
        txt_status.set("ERR: SAVE FAILED");
    }
}

void PulseForgeView::toggle_bit(size_t idx) {
    if (idx < bit_len_) {
        bits_[idx] = bits_[idx] ? 0 : 1;
        txt_status.set("BIT #" + to_string_dec_uint(idx) + " -> " + (bits_[idx] ? "HIGH (1)" : "LOW (0)"));
        refresh_ui();
    }
}

void PulseForgeView::invert_bits() {
    for (size_t i = 0; i < bit_len_; ++i) bits_[i] = bits_[i] ? 0 : 1;
    txt_status.set("WAVEFORM INVERTED");
    refresh_ui();
}

void PulseForgeView::shift_bits() {
    if (bit_len_ < 2) return;
    uint8_t last = bits_[bit_len_ - 1];
    for (size_t i = bit_len_ - 1; i > 0; --i) bits_[i] = bits_[i - 1];
    bits_[0] = last;
    txt_status.set("ROTATED RIGHT 1 BIT");
    refresh_ui();
}

void PulseForgeView::start_tx() {
    const auto target_freq = field_frequency.value();
    const auto blk = radio::tx_block_reason(target_freq);
    if (blk != radio::ghost::Block::None) {
        txt_tx_badge.set("BLK!");
        txt_tx_badge.set_style(ui::Theme::getInstance()->fg_red);
        txt_status.set(tx_block_text(blk));
        txt_status.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }

    ook_data_.frequency = target_freq;
    ook_data_.sample_rate = 2280000U;
    ook_data_.symbol_rate = static_cast<uint16_t>(field_rate.value());
    ook_data_.repeat = static_cast<uint16_t>(field_repeat.value());
    ook_data_.pause_symbol_duration = 40;
    ook_data_.payload.clear();
    ook_data_.payload.reserve(bit_len_);
    for (size_t i = 0; i < bit_len_; ++i) {
        ook_data_.payload.push_back(bits_[i] ? '1' : '0');
    }

    start_ook_file_tx(ook_data_);

    if (!radio::tx_active()) {
        baseband::kill_ook();
        stop_ook_file_tx();
        const auto post_blk = radio::tx_block_reason(target_freq);
        txt_tx_badge.set("BLK!");
        txt_tx_badge.set_style(ui::Theme::getInstance()->fg_red);
        txt_status.set(post_blk != radio::ghost::Block::None ? tx_block_text(post_blk) : "TX BLOCKED: [SAFE]");
        txt_status.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }

    progressbar.set_max(ook_data_.repeat);
    progressbar.set_value(0);
    is_tx_ = true;
    btn_tx.set_text("STOP TX");
    txt_tx_badge.set("TX!!");
    txt_tx_badge.set_style(ui::Theme::getInstance()->fg_red);
    txt_status.set("TRANSMITTING OOK BURST...");
    txt_status.set_style(ui::Theme::getInstance()->fg_red);
    canvas.set_bits(&bits_, bit_len_, cursor_, true);
}

void PulseForgeView::stop_tx() {
    if (is_tx_) {
        baseband::kill_ook();
        stop_ook_file_tx();
    }
    is_tx_ = false;
    progressbar.set_value(0);
    btn_tx.set_text("TX BURST");
    txt_tx_badge.set("STBY");
    txt_tx_badge.set_style(ui::Theme::getInstance()->fg_green);
    txt_status.set_style(ui::Theme::getInstance()->fg_yellow);
    canvas.set_bits(&bits_, bit_len_, cursor_, false);
}

void PulseForgeView::on_tx_progress(uint32_t progress, bool done) {
    if (is_tx_ && !done && !radio::tx_active()) {
        const auto blk = radio::tx_block_reason(field_frequency.value());
        stop_tx();
        txt_tx_badge.set("BLK!");
        txt_tx_badge.set_style(ui::Theme::getInstance()->fg_red);
        txt_status.set(blk != radio::ghost::Block::None ? tx_block_text(blk) : "TX BLOCKED: [SAFE]");
        txt_status.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }
    if (is_tx_) {
        progressbar.set_value(progress);
    }
    if (done) {
        stop_tx();
        txt_status.set("BURST COMPLETE (" + to_string_dec_uint(field_repeat.value()) + "x)");
        txt_status.set_style(ui::Theme::getInstance()->fg_green);
    }
}

void PulseForgeView::refresh_ui() {
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string hx = "HEX:";
    for (size_t i = 0; i < bit_len_; i += 4) {
        uint8_t nib = 0;
        for (size_t b = 0; b < 4 && (i + b) < bit_len_; ++b) {
            nib = static_cast<uint8_t>((nib << 1) | (bits_[i + b] ? 1u : 0u));
        }
        hx.push_back(kHex[nib & 0x0F]);
    }
    hx += " (" + to_string_dec_uint(bit_len_) + "b)";
    txt_hex.set(hx);
    canvas.set_bits(&bits_, bit_len_, cursor_, is_tx_);
}

}  // namespace ui::external_app::pulse_forge
