/*
 * M1DKN1GHT SAME Alert - All-50-States NOAA Weather Radio SAME / EAS Monitor Implementation
 */
#include "ui_same_rx.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "file.hpp"
#include "portapack.hpp"
#include "string_format.hpp"

using namespace portapack;

namespace ui::external_app::same_rx {

static constexpr int64_t kWxFreqs[7] = {
    162400000LL, 162425000LL, 162450000LL, 162475000LL,
    162500000LL, 162525000LL, 162550000LL
};

static constexpr const char* kWxLabels[7] = {
    "WX1 162.400 MHz", "WX2 162.425 MHz", "WX3 162.450 MHz", "WX4 162.475 MHz",
    "WX5 162.500 MHz", "WX6 162.525 MHz", "WX7 162.550 MHz"
};

static constexpr SameEventRef kEventRefs[14] = {
    {"TOR", "TORNADO WARNING - SHELTER NOW"},
    {"FFW", "FLASH FLOOD WARN - HIGH GND  "},
    {"HUW", "HURRICANE WARNING - EVAC/PREP"},
    {"SVR", "SEVERE T-STORM WARNING       "},
    {"TSW", "TSUNAMI WARNING - MOVE INLAND"},
    {"EVI", "IMMEDIATE EVACUATION ORDER   "},
    {"CEM", "CIVIL EMERGENCY MESSAGE      "},
    {"CAE", "CHILD ABDUCTION / AMBER ALERT"},
    {"FRW", "FIRE / WILDFIRE WARNING      "},
    {"HMW", "HAZARDOUS MATERIALS WARNING  "},
    {"CDW", "CIVIL DANGER WARNING         "},
    {"EAN", "NATIONAL EMERGENCY ACTION    "},
    {"RWT", "REQUIRED WEEKLY TEST (WED)   "},
    {"RMT", "REQUIRED MONTHLY EAS TEST    "},
};

void SameHudWidget::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg = alert_active_ ? ui::Color(44, 10, 8) : ui::Color(6, 9, 16);
    const ui::Color border = alert_active_ ? ui::Color(255, 56, 44) : ui::Color(232, 128, 0);
    const ui::Color gold{92, 212, 255};
    const ui::Color bright{236, 244, 255};
    const ui::Color dim{112, 148, 204};
    const ui::Color green{0, 224, 128};

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle({r.left() + 2, r.top() + 1, r.width() - 4, r.height() - 2}, border);

    // Header
    const ui::Color hdr_bg = alert_active_ ? ui::Color(196, 24, 18) : ui::Color(10, 24, 54);
    const ui::Style hdr_st{ui::font::fixed_8x16, hdr_bg, alert_active_ ? ui::Color::white() : gold};
    painter.fill_rectangle({r.left() + 3, r.top() + 2, r.width() - 6, 18}, hdr_bg);
    painter.draw_string({r.left() + 8, r.top() + 3}, hdr_st,
                        alert_active_ ? "!! NWS SAME / EAS ALERT !!" : "M1DKN1GHT // SAME EAS 50-US");

    const ui::Style st_gold{ui::font::fixed_8x16, bg, gold};
    const ui::Style st_bright{ui::font::fixed_8x16, bg, bright};
    const ui::Style st_sm{ui::font::fixed_5x8, bg, bright};
    const ui::Style st_dim{ui::font::fixed_5x8, bg, dim};
    const ui::Style st_ok{ui::font::fixed_5x8, bg, alert_active_ ? ui::Color(92, 212, 255) : green};

    // Active NOAA channel + RF dB
    painter.draw_string({r.left() + 8, r.top() + 24}, st_gold, kWxLabels[wx_idx_ < 7 ? wx_idx_ : 6]);
    std::string rf_s = to_string_dec_int(rf_db_, 3) + "dB";
    painter.draw_string({r.left() + 180, r.top() + 24}, st_bright, rf_s);

    // Detector status line
    painter.draw_string({r.left() + 8, r.top() + 44}, st_ok,
                        auto_lock_ ? "SWEEPING ALL 7 US NOAA TOWERS..." : alert_kind_);
    std::string cnt_s = "ALERTS:" + to_string_dec_uint(alert_cnt_) + "  LOG:/LOGS/SAME_ALERTS.TXT";
    painter.draw_string({r.left() + 8, r.top() + 56}, st_dim, cnt_s);

    // Live Audio FFT Spectrum Box (highlights 1050Hz WAT & 1562/2083Hz SAME bands)
    const ui::Rect fx{r.left() + 8, r.top() + 70, r.width() - 16, 86};
    painter.fill_rectangle(fx, ui::Color(10, 16, 30));
    painter.draw_rectangle(fx, ui::Color(24, 62, 136));

    for (size_t i = 0; i < kBins; ++i) {
        int32_t v = bins_[i];
        int32_t bh = (v * (fx.height() - 16)) / 255;
        if (bh < 2) bh = 2;
        if (bh > fx.height() - 16) bh = fx.height() - 16;

        // Highlight target SAME/WAT frequency bins in strike gold/red
        const bool is_wat = (i >= 10 && i <= 13);
        const bool is_same = (i >= 16 && i <= 25);
        ui::Color bc = is_wat ? ui::Color(255, 76, 48)
                       : is_same ? ui::Color(92, 212, 255)
                                 : ui::Color(28, 136, 255);
        const int16_t bx = static_cast<int16_t>(fx.left() + 3 + i * 5);
        const int16_t by = static_cast<int16_t>(fx.bottom() - 12 - bh);
        painter.fill_rectangle({bx, by, 4, static_cast<ui::Dim>(bh)}, bc);
    }
    const ui::Style f_lbl{ui::font::fixed_5x8, ui::Color(10, 16, 30), dim};
    painter.draw_string({fx.left() + 4, static_cast<ui::Coord>(fx.bottom() - 10)}, f_lbl,
                        "AUDIO FFT: [1050Hz WAT] [1562/2083 SAME]");

    // Built-in 50-State NWS SAME Event Code Field Reference (y+164..y+244)
    painter.draw_rectangle({r.left() + 8, r.top() + 164, r.width() - 16, 56}, ui::Color(24, 62, 136));
    painter.draw_string({r.left() + 14, r.top() + 169}, st_dim, "50-STATE NWS SAME EVENT REFERENCE:");
    const auto& ev = kEventRefs[ref_idx_ % 14];
    std::string c1 = std::string("CODE [") + ev.code + "]  (" +
                     to_string_dec_uint((ref_idx_ % 14) + 1) + "/14)";
    painter.draw_string({r.left() + 14, r.top() + 183}, st_gold, c1);
    painter.draw_string({r.left() + 14, r.top() + 203}, st_sm, ev.desc);

    painter.draw_string({r.left() + 8, r.top() + 226}, st_dim,
                        "AUTO NWS LOCKS STRONGEST TOWER IN ANY STATE");
    painter.draw_string({r.left() + 8, r.top() + 238}, st_dim,
                        "FULL ASCII SAME DECODE: PC ops rf same-pc");
}

SameRxView::SameRxView(ui::NavigationView& nav)
    : nav_{nav} {
    add_children({
        &field_wx,
        &field_lna,
        &field_vga,
        &field_vol,
        &rssi,
        &btn_auto,
        &btn_code,
        &btn_ack,
        &hud,
    });

    field_wx.on_change = [this](size_t, ui::OptionsField::value_t v) {
        auto_scanning_ = false;
        tune_wx(static_cast<size_t>(v));
    };

    btn_auto.on_select = [this](ui::Button&) { start_auto_lock(); };

    btn_code.on_select = [this](ui::Button&) {
        ref_idx_ = (ref_idx_ + 1) % 14;
        refresh_hud();
    };

    btn_ack.on_select = [this](ui::Button&) {
        alert_active_ = false;
        wat_streak_ = 0;
        fsk_streak_ = 0;
        alert_kind_ = "STANDBY - MONITORING NWS";
        refresh_hud();
    };

    baseband::run_image(portapack::spi_flash::image_tag_nfm_audio);
    receiver_model.set_modulation(ReceiverModel::Mode::NarrowbandFMAudio);
    receiver_model.set_hidden_offset(0);
    receiver_model.set_sampling_rate(3072000);
    receiver_model.set_baseband_bandwidth(1750000);
    receiver_model.set_nbfm_configuration(0);
    receiver_model.set_squelch_level(0);  // Keep open for clean NWS SAME audio monitoring
    receiver_model.set_frequency_step(25000);
    receiver_model.enable();
    baseband::set_audio_ddc_frequency(0);
    audio::output::start();
    audio::output::unmute();

    tune_wx(6);
}

SameRxView::~SameRxView() {
    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();
}

void SameRxView::focus() {
    btn_auto.focus();
}

void SameRxView::tune_wx(size_t idx) {
    if (idx >= kNumWx) idx = 0;
    wx_idx_ = idx;
    field_wx.set_selected_index(idx, false);
    receiver_model.set_target_frequency(kWxFreqs[idx]);
    refresh_hud();
}

void SameRxView::start_auto_lock() {
    auto_scanning_ = true;
    scan_ticks_ = 0;
    scan_steps_ = 0;
    best_db_ = -120;
    best_wx_ = wx_idx_;
    tune_wx(0);
}

void SameRxView::trigger_alert(const char* kind) {
    alert_active_ = true;
    alert_kind_ = kind;
    if (alert_cnt_ < 999) ++alert_cnt_;

    ensure_directory(u"LOGS");
    File f{};
    if (!f.append(u"LOGS/SAME_ALERTS.TXT").is_valid()) {
        std::string line = std::string(kWxLabels[wx_idx_]) + " | " + kind +
                           " | " + to_string_dec_int(last_rf_db_) + " dB\r\n";
        f.write(line.data(), line.size());
    }
    refresh_hud();
}

void SameRxView::on_rf_stats(const ChannelStatistics& stats) {
    last_rf_db_ = stats.max_db;
    if (auto_scanning_ && last_rf_db_ > best_db_) {
        best_db_ = last_rf_db_;
        best_wx_ = wx_idx_;
    }
    refresh_hud();
}

void SameRxView::on_audio_spectrum(const AudioSpectrum& spec) {
    uint8_t compact[44]{};
    uint32_t avg_all = 1;
    for (size_t i = 0; i < 44; ++i) {
        // Map first 88 audio FFT bins cleanly into 44 visual bars
        uint8_t b0 = spec.db[i * 2];
        uint8_t b1 = spec.db[i * 2 + 1];
        uint8_t m = (b0 > b1) ? b0 : b1;
        compact[i] = m;
        avg_all += m;
    }
    avg_all /= 44;
    hud.set_audio_bins(compact, 44);

    if (auto_scanning_ || last_rf_db_ < -45) return;

    // Peak in ~1050 Hz Warning Alarm Tone window vs noise floor
    uint8_t wat_pk = 0;
    for (size_t i = 10; i <= 13; ++i) {
        if (compact[i] > wat_pk) wat_pk = compact[i];
    }
    // Peak in ~1562.5 / 2083.3 Hz SAME AFSK window
    uint8_t fsk_pk = 0;
    for (size_t i = 16; i <= 25; ++i) {
        if (compact[i] > fsk_pk) fsk_pk = compact[i];
    }

    if (wat_pk > 150 && wat_pk > avg_all + 65) {
        if (++wat_streak_ >= 12 && !alert_active_) {
            trigger_alert("1050Hz NWS WARNING ALARM TONE!");
        }
    } else {
        wat_streak_ = 0;
    }

    if (fsk_pk > 145 && fsk_pk > avg_all + 58) {
        if (++fsk_streak_ >= 8 && !alert_active_) {
            trigger_alert("SAME AFSK ALERT BURST DETECTED!");
        }
    } else {
        fsk_streak_ = 0;
    }
}

void SameRxView::on_frame_tick() {
    if (!auto_scanning_) return;
    ++scan_ticks_;
    if (scan_ticks_ >= 24) {  // ~400 ms per NWS channel
        scan_ticks_ = 0;
        ++scan_steps_;
        if (scan_steps_ >= kNumWx) {
            auto_scanning_ = false;
            alert_kind_ = "LOCKED STRONGEST LOCAL NWS";
            tune_wx(best_wx_);
        } else {
            tune_wx(scan_steps_);
        }
    }
}

void SameRxView::refresh_hud() {
    hud.set_state(wx_idx_, last_rf_db_, auto_scanning_, alert_active_,
                  alert_kind_, alert_cnt_, ref_idx_);
}

}  // namespace ui::external_app::same_rx
