/*
 * M1DKN1GHT Emergency Hub - All-50-States Emergency RF Receiver Implementation
 */
#include "ui_emg_hub.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "portapack.hpp"
#include "string_format.hpp"

using namespace portapack;

namespace ui::external_app::emg_hub {

static constexpr EmgPreset kPresets[32] = {
    // --- NOAA WEATHER RADIO (ALL 7 CHANNELS COVERING ALL 50 US STATES) ---
    {"WX1 162.400 MHz", "ALL 50 STATES: NWS WEATHER 1", 162400000LL, CAT_NOAA, false},
    {"WX2 162.425 MHz", "ALL 50 STATES: NWS WEATHER 2", 162425000LL, CAT_NOAA, false},
    {"WX3 162.450 MHz", "ALL 50 STATES: NWS WEATHER 3", 162450000LL, CAT_NOAA, false},
    {"WX4 162.475 MHz", "ALL 50 STATES: NWS WEATHER 4", 162475000LL, CAT_NOAA, false},
    {"WX5 162.500 MHz", "ALL 50 STATES: NWS WEATHER 5", 162500000LL, CAT_NOAA, false},
    {"WX6 162.525 MHz", "ALL 50 STATES: NWS WEATHER 6", 162525000LL, CAT_NOAA, false},
    {"WX7 162.550 MHz", "ALL 50 STATES: NWS WEATHER 7", 162550000LL, CAT_NOAA, false},

    // --- FEDERAL / AVIATION / MARITIME / SAR DISTRESS & GUARD (RX-ONLY) ---
    {"Air Guard 121.5", "INTL CIVIL AVIATION SOS (AM)", 121500000LL, CAT_GUARD, true},
    {"Mil Guard 243.0", "MILITARY SAR GUARD (AM)     ", 243000000LL, CAT_GUARD, true},
    {"Marine Ch16 SOS", "USCG MARITIME DISTRESS CALL ", 156800000LL, CAT_GUARD, false},
    {"USCG Ch22A Safe", "USCG LIAISON & SAFETY BCAST ", 157100000LL, CAT_GUARD, false},
    {"CAP SAR 148.150", "CIVIL AIR PATROL NATL SAR   ", 148150000LL, CAT_GUARD, false},
    {"NASAR 155.160  ", "NATL SEARCH & RESCUE COORD  ", 155160000LL, CAT_GUARD, false},
    {"EPIRB 406.025  ", "COSPAS-SARSAT 406 BEACON MON", 406025000LL, CAT_GUARD, false},
    {"Air-Air 122.750", "US AIR-TO-AIR COORD (AM)    ", 122750000LL, CAT_GUARD, true},

    // --- DHS NIFOG NATIONAL INTEROP & NIFC WILDFIRE (ALL 50 US STATES) ---
    {"VCALL10 155.752", "NIFOG NATL VHF CALLING      ", 155752500LL, CAT_INTEROP, false},
    {"VTAC11  151.137", "NIFOG NATL VHF TACTICAL 1   ", 151137500LL, CAT_INTEROP, false},
    {"VTAC12  154.452", "NIFOG NATL VHF TACTICAL 2   ", 154452500LL, CAT_INTEROP, false},
    {"VTAC13  158.737", "NIFOG NATL VHF TACTICAL 3   ", 158737500LL, CAT_INTEROP, false},
    {"UCALL40 453.212", "NIFOG NATL UHF CALLING      ", 453212500LL, CAT_INTEROP, false},
    {"UTAC41  453.462", "NIFOG NATL UHF TACTICAL 1   ", 453462500LL, CAT_INTEROP, false},
    {"7CALL50 769.243", "NIFOG NATL 700MHZ CALLING   ", 769243750LL, CAT_INTEROP, false},
    {"8CALL90 851.012", "NIFOG NATL 800MHZ CALLING   ", 851012500LL, CAT_INTEROP, false},
    {"NIFC Fire 168.6", "US WILDFIRE NATL AIR GUARD  ", 168625000LL, CAT_INTEROP, false},

    // --- OFF-GRID CIVILIAN & HAM EMERGENCY SIMPLEX (ALL 50 US STATES) ---
    {"FRS/GMRS Ch1   ", "US LICENSE-FREE PRIMARY CALL", 462562500LL, CAT_OFFGRID, false},
    {"FRS/GMRS Ch3   ", "US 3-3-3 PREPPER PLAN CH    ", 462612500LL, CAT_OFFGRID, false},
    {"GMRS Ch20 Emg  ", "US GMRS EMERGENCY / TRAVEL  ", 462675000LL, CAT_OFFGRID, false},
    {"MURS Ch1 151.82", "US LICENSE-FREE VHF SIMPLEX ", 151820000LL, CAT_OFFGRID, false},
    {"CB Ch9 Emg AM  ", "US NATIONAL ROADWAY SOS (AM)", 27065000LL,  CAT_OFFGRID, true},
    {"CB Ch19 Hwy AM ", "US HIGHWAY / TRUCKER INFO   ", 27185000LL,  CAT_OFFGRID, true},
    {"2m Ham 146.520 ", "US NATL 2M HAM SIMPLEX CALL ", 146520000LL, CAT_OFFGRID, false},
    {"70cm 446.000   ", "US NATL 70CM HAM SIMPLEX    ", 446000000LL, CAT_OFFGRID, false},
};

// ITU Morse "... --- ..." pattern in 1-unit ticks (28 units/cycle)
// S: 1,0,1,0,1, 0,0,0
// O: 1,1,1,0,1,1,1,0,1,1,1, 0,0,0
// S: 1,0,1,0,1, 0,0,0,0,0,0,0
static constexpr uint8_t kSosPattern[] = {
    1, 0, 1, 0, 1, 0, 0, 0,
    1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 0, 0,
    1, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0
};
static constexpr size_t kSosLen = sizeof(kSosPattern);

void EmgHudCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();

    if (sos_active_) {
        const ui::Color bg = sos_lit_ ? ui::Color(92, 212, 255) : ui::Color(6, 9, 16);
        const ui::Color fg = sos_lit_ ? ui::Color(8, 8, 10) : ui::Color(92, 212, 255);
        const ui::Style st{ui::font::fixed_8x16, bg, fg};
        painter.fill_rectangle(r, bg);
        painter.draw_rectangle({r.left() + 4, r.top() + 4, r.width() - 8, r.height() - 8}, fg);
        painter.draw_string({r.left() + 56, r.top() + 46}, st, "S . O . S");
        painter.draw_string({r.left() + 28, r.top() + 74}, st, "...  ---  ...");
        painter.draw_string({r.left() + 20, r.top() + 116}, st, "VISUAL BEACON ACTIVE");
        painter.draw_string({r.left() + 32, r.top() + 138}, st, "ZERO RF TRANSMIT");
        painter.draw_string({r.left() + 24, r.top() + 174}, st, "PRESS SOS TO EXIT");
        return;
    }

    const ui::Color bg{10, 10, 12};
    const ui::Color panel_bg{18, 17, 15};
    const ui::Color gold{92, 212, 255};
    const ui::Color amber{232, 132, 0};
    const ui::Color dim{108, 146, 204};
    const ui::Color bright{236, 244, 255};
    const ui::Color green{0, 224, 128};

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle({r.left() + 2, r.top() + 1, r.width() - 4, r.height() - 3}, amber);

    // Header stripe
    painter.fill_rectangle({r.left() + 3, r.top() + 2, r.width() - 6, 18}, ui::Color(10, 24, 54));
    const ui::Style hdr_st{ui::font::fixed_8x16, ui::Color(10, 24, 54), gold};
    painter.draw_string({r.left() + 8, r.top() + 3}, hdr_st, "M1DKN1GHT // 50-STATE EMG");

    const ui::Style st_bright{ui::font::fixed_8x16, bg, bright};
    const ui::Style st_gold{ui::font::fixed_8x16, bg, gold};
    const ui::Style st_dim{ui::font::fixed_5x8, bg, dim};
    const ui::Style st_status{ui::font::fixed_8x16, bg, locked_ ? green : (scanning_ ? gold : amber)};

    if (preset_ != nullptr) {
        // Channel name + index
        std::string line1 = std::string(preset_->name);
        painter.draw_string({r.left() + 8, r.top() + 25}, st_gold, line1);

        // Modulation + index tag on right
        std::string mtag = std::string(preset_->is_am ? "AM " : "NFM") + " " +
                           to_string_dec_uint(idx_ + 1) + "/" + to_string_dec_uint(total_);
        painter.draw_string({r.left() + 148, r.top() + 25}, st_bright, mtag);

        // Field description (5x8 crisp)
        painter.draw_string({r.left() + 8, r.top() + 45}, st_dim, preset_->role);
    }

    // Mode / Carrier status row
    std::string stat = locked_     ? "CARRIER LOCKED  "
                       : scanning_ ? "SCANNING 50-US.."
                                   : "MONITORING LIVE ";
    stat += to_string_dec_int(last_db_, 3) + "dB";
    painter.draw_string({r.left() + 8, r.top() + 58}, st_status, stat);

    // Rolling signal level graph box (y+80..y+154)
    const ui::Rect gx{r.left() + 8, r.top() + 80, r.width() - 16, 74};
    painter.fill_rectangle(gx, panel_bg);
    painter.draw_rectangle(gx, ui::Color(24, 62, 136));

    // Squelch reference dotted line around -32 dB
    const int16_t ref_y = gx.bottom() - 42;
    for (int16_t x = gx.left() + 2; x < gx.right() - 2; x += 6) {
        painter.fill_rectangle({x, ref_y, 2, 1}, ui::Color(28, 96, 204));
    }

    // Draw 44 rolling vertical signal bars (5 px pitch = 220 px)
    for (size_t i = 0; i < kHistLen; ++i) {
        size_t pos = (hist_head_ + i) % kHistLen;
        int32_t db = hist_[pos];
        if (db < -95) db = -95;
        if (db > -5) db = -5;
        int32_t h = ((db + 95) * (gx.height() - 6)) / 90;
        if (h < 2) h = 2;
        if (h > gx.height() - 4) h = gx.height() - 4;

        ui::Color bar_c = ui::Color(112, 48, 0);
        if (db >= -26)
            bar_c = ui::Color(92, 212, 255);
        else if (db >= -42)
            bar_c = ui::Color(92, 212, 255);
        else if (db >= -60)
            bar_c = ui::Color(216, 98, 0);

        const int16_t bx = static_cast<int16_t>(gx.left() + 3 + i * 5);
        const int16_t by = static_cast<int16_t>(gx.bottom() - 2 - h);
        painter.fill_rectangle({bx, by, 4, static_cast<ui::Dim>(h)}, bar_c);
    }

    // Footer operational quick guide (5x8)
    painter.draw_string({r.left() + 8, r.top() + 162}, st_dim,
                        "NOAA WX: AUTO-LOCK LOCAL TOWER (50 STATES)");
    painter.draw_string({r.left() + 8, r.top() + 174}, st_dim,
                        "GUARD: 121.5/243 AM, CH16, CAP, NASAR, 406");
    painter.draw_string({r.left() + 8, r.top() + 186}, st_dim,
                        "INTEROP: NIFOG V/U/7/8CALL + WILDFIRE AIR");
    painter.draw_string({r.left() + 8, r.top() + 198}, st_dim,
                        "COUNTY PD/FD: USE GEOTUNE (50 STATES/150 CTY)");
}

EmgHubView::EmgHubView(ui::NavigationView& nav)
    : nav_{nav} {
    add_children({
        &field_cat,
        &field_freq,
        &txt_rxonly,
        &field_lna,
        &field_vga,
        &lbl_sq,
        &field_sq,
        &field_vol,
        &rssi,
        &btn_prev,
        &field_preset,
        &btn_next,
        &btn_scan,
        &btn_noaa,
        &btn_sos,
        &hud,
    });

    txt_rxonly.set_style(ui::Theme::getInstance()->fg_green);
    lbl_sq.set_style(ui::Theme::getInstance()->fg_medium);

    field_cat.on_change = [this](size_t, ui::OptionsField::value_t v) {
        toggle_scan(false);
        rebuild_category(static_cast<uint8_t>(v), true);
    };

    field_preset.on_change = [this](size_t, ui::OptionsField::value_t v) {
        if (static_cast<size_t>(v) < filtered_cnt_) {
            apply_pos(static_cast<size_t>(v));
        }
    };

    field_sq.set_value(receiver_model.squelch_level());
    field_sq.on_change = [this](int32_t v) {
        receiver_model.set_squelch_level(v);
        receiver_model.set_am_squelch_level(v);
    };

    btn_prev.on_select = [this](ui::Button&) {
        toggle_scan(false);
        step_pos(-1);
    };
    btn_next.on_select = [this](ui::Button&) {
        toggle_scan(false);
        step_pos(1);
    };

    btn_scan.on_select = [this](ui::Button&) {
        if (sos_mode_) toggle_sos();
        toggle_scan(!scanning_);
    };

    btn_noaa.on_select = [this](ui::Button&) {
        if (sos_mode_) toggle_sos();
        field_cat.set_by_value(CAT_NOAA);
        rebuild_category(CAT_NOAA, true);
        toggle_scan(true);
    };

    btn_sos.on_select = [this](ui::Button&) {
        toggle_sos();
    };

    audio::output::start();
    rebuild_category(CAT_ALL, true);
}

EmgHubView::~EmgHubView() {
    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();
}

void EmgHubView::focus() {
    field_preset.focus();
}

void EmgHubView::rebuild_category(uint8_t cat, bool auto_apply) {
    active_cat_ = cat;
    filtered_cnt_ = 0;
    ui::OptionsField::options_t opts;
    opts.reserve(kNumPresets);

    for (size_t i = 0; i < kNumPresets; ++i) {
        if (cat == CAT_ALL || kPresets[i].cat == cat) {
            filtered_idx_[filtered_cnt_] = i;
            opts.push_back({kPresets[i].name, static_cast<int32_t>(filtered_cnt_)});
            ++filtered_cnt_;
        }
    }
    if (filtered_cnt_ == 0) {
        filtered_idx_[0] = 0;
        opts.push_back({kPresets[0].name, 0});
        filtered_cnt_ = 1;
    }
    field_preset.set_options(opts);
    cur_pos_ = 0;
    if (auto_apply) {
        apply_pos(0);
    }
}

void EmgHubView::ensure_baseband(bool want_am) {
    if (bb_loaded_ && cur_is_am_ == want_am) {
        return;
    }
    audio::output::mute();
    baseband::shutdown();

    const auto tag = want_am
                         ? portapack::spi_flash::image_tag_am_audio
                         : portapack::spi_flash::image_tag_nfm_audio;
    baseband::run_image(tag);

    const auto mode = want_am
                          ? ReceiverModel::Mode::AMAudio
                          : ReceiverModel::Mode::NarrowbandFMAudio;
    receiver_model.set_modulation(mode);
    receiver_model.set_hidden_offset(0);
    receiver_model.set_sampling_rate(3072000);
    receiver_model.set_baseband_bandwidth(1750000);
    if (want_am) {
        receiver_model.set_am_configuration(0, AMConfigureMessage::Zoom_waterfall::ZOOM_x_1);
        receiver_model.set_am_squelch_level(field_sq.value());
    } else {
        receiver_model.set_nbfm_configuration(0);
        receiver_model.set_squelch_level(field_sq.value());
    }
    receiver_model.set_frequency_step(5000);
    receiver_model.enable();
    baseband::set_audio_ddc_frequency(0);
    audio::output::unmute();

    cur_is_am_ = want_am;
    bb_loaded_ = true;
}

void EmgHubView::apply_pos(size_t pos) {
    if (filtered_cnt_ == 0) return;
    if (pos >= filtered_cnt_) pos = 0;
    cur_pos_ = pos;
    const auto& p = kPresets[filtered_idx_[pos]];

    field_preset.set_selected_index(pos, false);
    ensure_baseband(p.is_am);
    field_freq.set_value(p.freq_hz);
    receiver_model.set_target_frequency(p.freq_hz);

    sig_locked_ = false;
    scan_ticks_ = 0;
    hold_ticks_ = 0;
    hud.set_channel(p, cur_pos_, filtered_cnt_, scanning_, sig_locked_, last_max_db_);
}

void EmgHubView::step_pos(int32_t delta) {
    if (filtered_cnt_ == 0) return;
    int32_t next = static_cast<int32_t>(cur_pos_) + delta;
    if (next < 0) next = static_cast<int32_t>(filtered_cnt_ - 1);
    if (next >= static_cast<int32_t>(filtered_cnt_)) next = 0;
    apply_pos(static_cast<size_t>(next));
}

void EmgHubView::toggle_scan(bool enable) {
    scanning_ = enable;
    sig_locked_ = false;
    scan_ticks_ = 0;
    hold_ticks_ = 0;
    btn_scan.set_text(scanning_ ? "STOP" : "SCAN");
    if (filtered_cnt_ > 0) {
        hud.set_channel(kPresets[filtered_idx_[cur_pos_]], cur_pos_, filtered_cnt_,
                        scanning_, sig_locked_, last_max_db_);
    }
}

void EmgHubView::toggle_sos() {
    sos_mode_ = !sos_mode_;
    sos_ticks_ = 0;
    sos_step_ = 0;
    btn_sos.set_text(sos_mode_ ? "END SOS" : "SOS LED");
    hud.set_sos(sos_mode_, sos_mode_ ? (kSosPattern[0] != 0) : false);
}

void EmgHubView::on_stats(const ChannelStatistics& stats) {
    last_max_db_ = stats.max_db;
    if (!sos_mode_) {
        hud.push_db(last_max_db_);
    }
    if (scanning_) {
        // Hold automatically when carrier rises above strong active threshold (-30 dB)
        if (last_max_db_ >= -30) {
            if (!sig_locked_) {
                sig_locked_ = true;
                hud.set_channel(kPresets[filtered_idx_[cur_pos_]], cur_pos_, filtered_cnt_,
                                scanning_, sig_locked_, last_max_db_);
            }
            hold_ticks_ = 0;
        }
    }
}

void EmgHubView::on_frame_tick() {
    // 60 Hz display sync
    if (sos_mode_) {
        ++sos_ticks_;
        if (sos_ticks_ >= 9) {  // ~150 ms per Morse unit
            sos_ticks_ = 0;
            sos_step_ = static_cast<uint8_t>((sos_step_ + 1) % kSosLen);
            hud.set_sos(true, kSosPattern[sos_step_] != 0);
        }
        return;
    }

    if (scanning_) {
        if (sig_locked_) {
            ++hold_ticks_;
            // Resume scanning after ~2.5 s of silence below threshold
            if (last_max_db_ < -34 && hold_ticks_ >= 150) {
                sig_locked_ = false;
                step_pos(1);
            }
        } else {
            ++scan_ticks_;
            // Dwell ~500 ms per channel during sweep
            if (scan_ticks_ >= 30) {
                scan_ticks_ = 0;
                step_pos(1);
            }
        }
    }
}

}  // namespace ui::external_app::emg_hub
