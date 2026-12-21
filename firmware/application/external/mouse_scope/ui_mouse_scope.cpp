/*
 * ARMED-GHOST-v9 MouseScope - Live 2.4 GHz NRF24 Channel Heatmap & Sniffer
 */
#include "ui_mouse_scope.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "modems.hpp"
#include "portapack.hpp"
#include "portapack_persistent_memory.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

using namespace portapack;
using namespace modems;

namespace ui::external_app::mouse_scope {

/* NrfHeatmapCanvas ******************************************************/

void NrfHeatmapCanvas::set_state(const std::array<uint16_t, NRF_CH_MAX>* hits, uint8_t cur_ch, bool scanning) {
    hits_ = hits;
    cur_ch_ = cur_ch % NRF_CH_MAX;
    scanning_ = scanning;
    set_dirty();
}

void NrfHeatmapCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg(5, 10, 16);
    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, scanning_ ? ui::Color::cyan() : ui::Color::yellow());

    painter.draw_string({static_cast<ui::Coord>(r.left() + 4), static_cast<ui::Coord>(r.top() + 3)},
                        ui::font::fixed_5x8, ui::Color::cyan(), bg, "2.4G NRF24 CH 0..83");
    painter.draw_string({static_cast<ui::Coord>(r.right() - 44), static_cast<ui::Coord>(r.top() + 3)},
                        ui::font::fixed_5x8, scanning_ ? ui::Color::green() : ui::Color::yellow(), bg,
                        scanning_ ? "SWEEP" : "LOCKED");

    const int16_t plot_x = static_cast<int16_t>(r.left() + 8);
    const int16_t base_y = static_cast<int16_t>(r.bottom() - 14);
    const int16_t max_h = 70;

    // Reference grid
    painter.draw_hline({plot_x, static_cast<ui::Coord>(base_y - 35)}, 216, ui::Color(14, 34, 48));
    painter.draw_hline({plot_x, base_y}, 216, ui::Color(30, 80, 105));

    // Plot 84 vertical bars (2 px wide + 0.5 spacing -> 210 px fits cleanly inside 216 px)
    // Group: x = plot_x + (ch * 210) / 84
    if (hits_) {
        for (size_t ch = 0; ch < NRF_CH_MAX; ++ch) {
            int16_t x = static_cast<int16_t>(plot_x + (ch * 210) / NRF_CH_MAX);
            uint16_t hcnt = (*hits_)[ch];
            bool is_cur = (ch == cur_ch_);

            if (is_cur) {
                painter.draw_vline({x, static_cast<ui::Coord>(base_y - max_h)}, max_h, ui::Color(40, 90, 110));
            }

            if (hcnt > 0) {
                int16_t bh = static_cast<int16_t>(8 + hcnt * 4);
                if (bh > max_h) bh = max_h;
                ui::Color col = ui::Color::green();
                if (hcnt >= 10) col = ui::Color::red();
                else if (hcnt >= 4) col = ui::Color::yellow();
                painter.fill_rectangle({x, static_cast<ui::Coord>(base_y - bh), 2, bh}, col);
            } else if (is_cur) {
                painter.fill_rectangle({x, static_cast<ui::Coord>(base_y - 4), 2, 4}, ui::Color::white());
            }
        }
    }

    painter.draw_string({plot_x, static_cast<ui::Coord>(base_y + 3)}, ui::font::fixed_5x8, ui::Color::light_grey(), bg, "2400M");
    painter.draw_string({static_cast<ui::Coord>(plot_x + 92), static_cast<ui::Coord>(base_y + 3)}, ui::font::fixed_5x8, ui::Color::light_grey(), bg, "2442M");
    painter.draw_string({static_cast<ui::Coord>(r.right() - 34), static_cast<ui::Coord>(base_y + 3)}, ui::font::fixed_5x8, ui::Color::light_grey(), bg, "2483M");
}

/* MouseScopeView ********************************************************/

MouseScopeView::MouseScopeView(ui::NavigationView& nav)
    : nav_{nav} {
    baseband::run_image(portapack::spi_flash::image_tag_nrf_rx);

    add_children({
        &field_frequency,
        &field_amp,
        &field_lna,
        &field_vga,
        &rssi,
        &channel,
        &txt_hdr,
        &heatmap,
        &console,
        &btn_prev,
        &btn_next,
        &btn_scan,
        &btn_clr,
    });

    txt_hdr.set_style(ui::Theme::getInstance()->fg_cyan);

    auto def_modem = &modem_defs[0];
    persistent_memory::set_modem_baudrate(def_modem->baudrate);
    serial_format_t sf{};
    sf.data_bits = 7;
    sf.parity = EVEN;
    sf.stop_bits = 1;
    sf.bit_order = LSB_FIRST;
    persistent_memory::set_serial_format(sf);

    baseband::set_nrf(persistent_memory::modem_baudrate(), 8, 0, false);

    field_frequency.on_edit_shown = [this]() { freq_editing_ = true; };
    field_frequency.on_edit_hidden = [this]() { freq_editing_ = false; };

    btn_prev.on_select = [this](ui::Button&) {
        scanning_ = false;
        btn_scan.set_text("SCAN");
        set_channel((cur_ch_ + NRF_CH_MAX - 1) % NRF_CH_MAX);
    };
    btn_next.on_select = [this](ui::Button&) {
        scanning_ = false;
        btn_scan.set_text("SCAN");
        set_channel((cur_ch_ + 1) % NRF_CH_MAX);
    };
    btn_scan.on_select = [this](ui::Button&) { toggle_scan(); };
    btn_clr.on_select = [this](ui::Button&) { clear_all(); };

    if (!settings_.loaded()) {
        field_lna.set_value(32);
        field_vga.set_value(32);
    }

    receiver_model.set_sampling_rate(4000000);
    receiver_model.set_baseband_bandwidth(4000000);
    receiver_model.enable();

    set_channel(2);
    console.writeln("Listening 2.4G NRF24 HID/Drone...");
}

MouseScopeView::~MouseScopeView() {
    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();
}

void MouseScopeView::focus() {
    btn_scan.focus();
}

bool MouseScopeView::on_encoder(const ui::EncoderEvent delta) {
    scanning_ = false;
    btn_scan.set_text("SCAN");
    int32_t nc = (static_cast<int32_t>(cur_ch_) + (delta > 0 ? 1 : -1)) % static_cast<int32_t>(NRF_CH_MAX);
    if (nc < 0) nc += static_cast<int32_t>(NRF_CH_MAX);
    set_channel(static_cast<uint8_t>(nc));
    return true;
}

void MouseScopeView::set_channel(uint8_t ch) {
    cur_ch_ = ch % NRF_CH_MAX;
    int64_t freq = 2400000000LL + static_cast<int64_t>(cur_ch_) * 1000000LL;
    field_frequency.set_value(freq);
    receiver_model.set_target_frequency(freq);
    txt_hdr.set("NRF CH:" + to_string_dec_uint(cur_ch_, 2, '0') + " (" +
                to_string_dec_uint(2400 + cur_ch_) + "M) PKT:" + to_string_dec_uint(total_pkts_));
    heatmap.set_state(&ch_hits_, cur_ch_, scanning_);
}

void MouseScopeView::on_data(uint32_t value, bool is_data) {
    if (is_data) {
        std::string hx = to_string_hex(value & 0xFF, 2);
        if (in_addr_) {
            if (cur_addr_.size() < 15) cur_addr_ += hx;
        } else {
            if (cur_data_.size() < 24) cur_data_ += hx + " ";
        }
    } else {
        if (value == 'A') {
            in_addr_ = true;
            cur_addr_.clear();
            cur_data_.clear();
        } else if (value == 'B') {
            in_addr_ = false;
        } else if (value == 'C') {
            total_pkts_++;
            if (ch_hits_[cur_ch_] < 60000) ch_hits_[cur_ch_]++;
            console.writeln("C" + to_string_dec_uint(cur_ch_, 2, '0') + " " + cur_addr_ + ": " + cur_data_);
            txt_hdr.set("NRF CH:" + to_string_dec_uint(cur_ch_, 2, '0') + " (" +
                        to_string_dec_uint(2400 + cur_ch_) + "M) PKT:" + to_string_dec_uint(total_pkts_));
            heatmap.set_state(&ch_hits_, cur_ch_, scanning_);
        }
    }
}

void MouseScopeView::on_frame_sync() {
    if (!scanning_ || freq_editing_) return;
    if (++scan_div_ >= 12) {  // ~5 ch/sec sweep across 84 NRF24 channels
        scan_div_ = 0;
        set_channel((cur_ch_ + 1) % NRF_CH_MAX);
    }
}

void MouseScopeView::toggle_scan() {
    scanning_ = !scanning_;
    btn_scan.set_text(scanning_ ? "HOLD" : "SCAN");
    heatmap.set_state(&ch_hits_, cur_ch_, scanning_);
}

void MouseScopeView::clear_all() {
    ch_hits_.fill(0);
    total_pkts_ = 0;
    console.clear(true);
    heatmap.set_state(&ch_hits_, cur_ch_, scanning_);
}

}  // namespace ui::external_app::mouse_scope
