/*
 * ARMED-GHOST-v9 WifiAudit - 2.4/5 GHz Wi-Fi Channel & Interferer Spectrum Matrix
 */
#include "ui_wifi_audit.hpp"

#include "baseband_api.hpp"
#include "portapack.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

using namespace portapack;

namespace ui::external_app::wifi_audit {

static constexpr uint16_t kCh5g[12] = {36, 40, 44, 48, 52, 64, 100, 116, 132, 149, 157, 165};

void WifiMatrixCanvas::set_data(const std::array<WifiChState, MAX_CH>* chs, size_t count, size_t active, bool band_5g, size_t busiest) {
    chs_ = chs;
    count_ = count;
    active_ = active;
    band_5g_ = band_5g;
    busiest_ = busiest;
    set_dirty();
}

void WifiMatrixCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg(6, 8, 22);
    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, ui::Color(86, 62, 220));

    if (!chs_ || count_ == 0) return;

    const auto& hot = (*chs_)[busiest_];
    std::string hdr = (band_5g_ ? "5GHz UNII MATRIX | HOT:CH" : "2.4GHz MATRIX | HOT:CH") +
                      to_string_dec_uint(hot.ch_num) + " (R:" + to_string_dec_uint(hot.peak_db) + ")";
    painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(r.top() + 5)},
                        ui::font::fixed_5x8, ui::Color(0, 225, 255), bg, hdr);

    const int16_t gx = static_cast<int16_t>(r.left() + 6);
    const int16_t gy = static_cast<int16_t>(r.top() + 18);
    const int16_t gw = 228;
    const int16_t gh = 152;
    painter.fill_rectangle({gx, gy, gw, gh}, ui::Color(10, 12, 34));
    painter.draw_rectangle({gx, gy, gw, gh}, ui::Color(44, 38, 122));

    for (int16_t g = 1; g < 4; ++g) {
        painter.draw_hline({static_cast<ui::Coord>(gx + 1), static_cast<ui::Coord>(gy + (gh * g) / 4)}, gw - 2, ui::Color(22, 26, 66));
    }

    int16_t slot_w = static_cast<int16_t>(gw / static_cast<int16_t>(count_));
    int16_t bar_w = (slot_w > 4) ? static_cast<int16_t>(slot_w - 3) : 2;

    for (size_t i = 0; i < count_; ++i) {
        const auto& c = (*chs_)[i];
        int16_t bx = static_cast<int16_t>(gx + 2 + static_cast<int16_t>(i) * slot_w);
        int16_t lh = static_cast<int16_t>((static_cast<int32_t>(c.live_db) * (gh - 6)) / 255);
        int16_t ph = static_cast<int16_t>((static_cast<int32_t>(c.peak_db) * (gh - 6)) / 255);

        // Blue-to-purple-to-magenta column color by channel index
        uint8_t cr = static_cast<uint8_t>((i * 220) / (count_ > 1 ? count_ - 1 : 1));
        uint8_t cg = static_cast<uint8_t>(215 - (i * 170) / (count_ > 1 ? count_ - 1 : 1));
        ui::Color col = (i == busiest_ && c.peak_db > 35) ? ui::Color(255, 45, 145) : ui::Color(cr, cg, 255);

        if (lh > 0) {
            painter.fill_rectangle({bx, static_cast<ui::Coord>(gy + gh - 2 - lh), bar_w, lh}, col);
        }
        if (ph > 1) {
            painter.fill_rectangle({bx, static_cast<ui::Coord>(gy + gh - 2 - ph), bar_w, 2}, ui::Color::white());
        }

        // Channel label underneath
        std::string cl = to_string_dec_uint(c.ch_num);
        if (cl.size() > 2 && count_ > 10) cl = cl.substr(cl.size() - 2);
        painter.draw_string({bx, static_cast<ui::Coord>(gy + gh + 4)}, ui::font::fixed_5x8,
                            (i == active_) ? ui::Color(0, 235, 255) : ui::Color(150, 165, 235), bg, cl);
    }

    // Active sweep highlight dot
    int16_t ax = static_cast<int16_t>(gx + 2 + static_cast<int16_t>(active_) * slot_w);
    painter.fill_rectangle({ax, static_cast<ui::Coord>(gy + gh + 14), bar_w, 3}, ui::Color(225, 65, 255));
}

WifiAuditView::WifiAuditView(ui::NavigationView& nav)
    : nav_{nav} {
    baseband::run_image(portapack::spi_flash::image_tag_capture);

    add_children({
        &txt_band,
        &field_lna,
        &field_vga,
        &field_amp,
        &txt_best,
        &canvas,
        &txt_status,
        &btn_band,
        &btn_hold,
        &btn_clr,
    });

    txt_band.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_best.set_style(ui::Theme::getInstance()->fg_magenta);
    txt_status.set_style(ui::Theme::getInstance()->fg_light);

    btn_band.on_select = [this](ui::Button&) { load_band(!band_5g_); };
    btn_hold.on_select = [this](ui::Button&) {
        hold_ch_ = !hold_ch_;
        btn_hold.set_text(hold_ch_ ? "HOLD" : "SWEEP");
    };
    btn_clr.on_select = [this](ui::Button&) {
        for (auto& c : chs_) { c.peak_db = 0; c.live_db = 0; }
        txt_status.set("PEAKS CLEARED");
    };

    if (!settings_.loaded()) {
        field_lna.set_value(32);
        field_vga.set_value(32);
    }

    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.set_sampling_rate(20000000);
    receiver_model.set_baseband_bandwidth(15000000);
    receiver_model.enable();

    load_band(false);
}

WifiAuditView::~WifiAuditView() {
    receiver_model.disable();
    baseband::shutdown();
}

void WifiAuditView::focus() {
    btn_band.focus();
}

void WifiAuditView::load_band(bool five_ghz) {
    band_5g_ = five_ghz;
    cur_idx_ = 0;
    acc_ = 0;
    samples_ = 0;

    if (!five_ghz) {
        ch_count_ = 14;
        for (size_t i = 0; i < 14; ++i) {
            int64_t f = (i < 13) ? (2412000000LL + static_cast<int64_t>(i) * 5000000LL) : 2484000000LL;
            chs_[i] = {static_cast<uint16_t>(i + 1), f, 0, 0, 0};
        }
        txt_band.set("2.4G CH 1-14");
    } else {
        ch_count_ = 12;
        for (size_t i = 0; i < 12; ++i) {
            int64_t f = 5000000000LL + static_cast<int64_t>(kCh5g[i]) * 5000000LL;
            chs_[i] = {kCh5g[i], f, 0, 0, 0};
        }
        txt_band.set("5GHz UNII 1-3");
    }
    tune_channel(0);
}

void WifiAuditView::tune_channel(size_t idx) {
    cur_idx_ = idx % ch_count_;
    acc_ = 0;
    samples_ = 0;
    settle_frames_ = 2;
    receiver_model.set_target_frequency(chs_[cur_idx_].freq_hz);
}

void WifiAuditView::on_rssi_stats(const RSSIStatistics& stats) {
    if (settle_frames_ > 0) {
        --settle_frames_;
        return;
    }
    acc_ = static_cast<uint16_t>(acc_ + stats.max);
    samples_++;
    if (samples_ >= 3) {
        uint8_t avg = static_cast<uint8_t>(acc_ / samples_);
        auto& c = chs_[cur_idx_];
        c.live_db = avg;
        if (avg > c.peak_db) c.peak_db = avg;

        size_t hot = 0;
        for (size_t i = 1; i < ch_count_; ++i) {
            if (chs_[i].peak_db > chs_[hot].peak_db) hot = i;
        }
        txt_best.set("C" + to_string_dec_uint(chs_[hot].ch_num, 2));
        txt_status.set("CH" + to_string_dec_uint(c.ch_num) + " " +
                       to_string_short_freq(c.freq_hz) + " R:" + to_string_dec_uint(avg));

        canvas.set_data(&chs_, ch_count_, cur_idx_, band_5g_, hot);
        if (!hold_ch_) {
            tune_channel((cur_idx_ + 1) % ch_count_);
        } else {
            acc_ = 0;
            samples_ = 0;
        }
    }
}

}  // namespace ui::external_app::wifi_audit
