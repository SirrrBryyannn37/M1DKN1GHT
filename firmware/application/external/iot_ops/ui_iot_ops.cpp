/*
 * HORNET-1 IoT Ops - US Multi-Band Smart Device Detector & Authorized OOK Controller
 */
#include "ui_iot_ops.hpp"

#include "baseband_api.hpp"
#include "file.hpp"
#include "portapack.hpp"
#include "radio.hpp"
#include "string_format.hpp"

using namespace portapack;

namespace ui::external_app::iot_ops {

static constexpr IotBand kIotBands[14] = {
    {"303.8M Fan    ", "SMART CEILING FAN (OOK)     ", 303875000LL,  true},
    {"315.0M Gate   ", "US GATE / ALARM / SMART PLUG", 315000000LL,  true},
    {"318.0M Linear ", "LINEAR / STANLEY / MULTI-CD ", 318000000LL,  true},
    {"345.0M Alarm  ", "HONEYWELL / 2GIG / VIVINT   ", 345000000LL,  false},
    {"390.0M Garage ", "CHAMBERLAIN / LIFTMASTER    ", 390000000LL,  false},
    {"418.0M Blinds ", "SMART BLINDS / RF SWITCHES  ", 418000000LL,  false},
    {"433.9M Smart  ", "433M PLUG / SONOFF / BELL   ", 433920000LL,  true},
    {"908.4M Z-Wave ", "US Z-WAVE LOCK / HUB / SW   ", 908420000LL,  false},
    {"915.0M ISM/Mtr", "US SMART METERS / LORA 915  ", 915000000LL,  false},
    {"2.402G BLE/Tag", "BLE SMARTLOCK / AIRTAG / MTR", 2402000000LL, false},
    {"2.405G Zigb11 ", "ZIGBEE / THREAD / MATTER C11", 2405000000LL, false},
    {"2.425G Zigb15 ", "ZIGBEE / THREAD / MATTER C15", 2425000000LL, false},
    {"2.450G Zigb20 ", "ZIGBEE / THREAD / MATTER C20", 2450000000LL, false},
    {"2.475G Zigb25 ", "ZIGBEE / THREAD / MATTER C25", 2475000000LL, false},
};

static const char* kShortTags[14] = {
    "303", "315", "318", "345", "390", "418", "433",
    "ZWV", "915", "BLE", "Z11", "Z15", "Z20", "Z25"
};

void IotMatrixWidget::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg{10, 10, 12};
    const ui::Color gold{255, 192, 0};
    const ui::Color amber{232, 128, 0};
    const ui::Color dim{128, 112, 72};
    const ui::Color bright{244, 238, 220};
    const ui::Color red{255, 60, 48};
    const ui::Color green{0, 224, 128};

    painter.fill_rectangle(r, bg);
    painter.draw_rectangle({r.left() + 2, r.top() + 1, r.width() - 4, r.height() - 2}, amber);

    // Header bar
    painter.fill_rectangle({r.left() + 3, r.top() + 2, r.width() - 6, 18}, ui::Color(36, 28, 12));
    const ui::Style hdr{ui::font::fixed_8x16, ui::Color(36, 28, 12), gold};
    painter.draw_string({r.left() + 6, r.top() + 3}, hdr,
                        sweeping_ ? "HORNET-1 IoT // AUTO-SWEEP"
                        : tx_busy_ ? "HORNET-1 IoT // OOK TX..."
                                   : "HORNET-1 IoT // RF MATRIX ");

    const auto& b = kIotBands[active_idx_ < kBands ? active_idx_ : 0];
    const ui::Style st_gold{ui::font::fixed_8x16, bg, gold};
    const ui::Style st_sm{ui::font::fixed_5x8, bg, bright};
    const ui::Style st_dim{ui::font::fixed_5x8, bg, dim};
    const ui::Style st_stat{ui::font::fixed_5x8, bg, status_err_ ? red : (logging_ ? green : gold)};

    // Active band detail
    painter.draw_string({r.left() + 8, r.top() + 23}, st_gold, b.label);
    std::string hstr = "HITS:" + to_string_dec_uint(hits_[active_idx_]) +
                       " " + to_string_dec_int(peaks_[active_idx_], 3) + "dB";
    painter.draw_string({r.left() + 132, r.top() + 27}, st_sm, hstr);
    painter.draw_string({r.left() + 8, r.top() + 41}, st_dim, b.proto);

    // 14-Band Activity Bar Chart (y+54..y+164)
    const ui::Rect box{r.left() + 6, r.top() + 54, r.width() - 12, 106};
    painter.fill_rectangle(box, ui::Color(16, 15, 13));
    painter.draw_rectangle(box, ui::Color(72, 54, 20));

    // Activity threshold dotted line (-34 dB)
    const int16_t th_y = box.bottom() - 56;
    for (int16_t x = box.left() + 2; x < box.right() - 2; x += 6) {
        painter.fill_rectangle({x, th_y, 2, 1}, ui::Color(110, 84, 32));
    }

    // 14 vertical bars (16 px pitch = 224 px)
    for (size_t i = 0; i < kBands; ++i) {
        int32_t db = peaks_[i];
        if (db < -95) db = -95;
        if (db > -5) db = -5;
        int32_t bh = ((db + 95) * (box.height() - 18)) / 90;
        if (bh < 2) bh = 2;

        const int16_t bx = static_cast<int16_t>(box.left() + 3 + i * 16);
        const int16_t by = static_cast<int16_t>(box.bottom() - 12 - bh);
        ui::Color bc = (i == active_idx_) ? ui::Color(255, 224, 32)
                       : (hits_[i] > 0)   ? ui::Color(255, 140, 0)
                                          : ui::Color(108, 56, 12);
        painter.fill_rectangle({bx, by, 12, static_cast<ui::Dim>(bh)}, bc);

        // Band label along bottom of chart (3 chars in 5x8 -> 15px)
        const ui::Style lbl_st{ui::font::fixed_5x8, ui::Color(16, 15, 13),
                               (i == active_idx_) ? gold : (hits_[i] > 0 ? amber : dim)};
        painter.draw_string({bx, static_cast<ui::Coord>(box.bottom() - 10)}, lbl_st, kShortTags[i]);
    }

    // Status + Interlock + Control Info Footer (y+166..y+228)
    painter.draw_string({r.left() + 8, r.top() + 168}, st_stat, status_msg_);

    const bool armed = radio::tx_armed();
    const ui::Style st_arm{ui::font::fixed_5x8, bg, armed ? red : green};
    painter.draw_string({r.left() + 8, r.top() + 182}, st_arm,
                        armed ? "TX INTERLOCK: [ARMED] - OOK CTRL READY"
                              : "TX INTERLOCK: [SAFE] - RX DETECT ONLY");

    painter.draw_string({r.left() + 8, r.top() + 196}, st_dim,
                        "CTRL: EV1527/PT2262 303/315/433M PLUGS");
    painter.draw_string({r.left() + 8, r.top() + 208}, st_dim,
                        "LAN/BLE SMART HUB: PC ops iot web (:8795)");
    painter.draw_string({r.left() + 8, r.top() + 220}, st_dim,
                        "250+ RF PROTOCOLS: PC ops rf iot-rf");
}

IotOpsView::IotOpsView(ui::NavigationView& nav)
    : nav_{nav} {
    for (size_t i = 0; i < kNumBands; ++i) {
        peaks_[i] = -95;
        hits_[i] = 0;
    }

    ui::OptionsField::options_t opts;
    opts.reserve(kNumBands);
    for (size_t i = 0; i < kNumBands; ++i) {
        opts.push_back({kIotBands[i].label, static_cast<int32_t>(i)});
    }
    field_band.set_options(opts);

    add_children({
        &field_band,
        &field_lna,
        &field_vga,
        &rssi,
        &field_freq,
        &field_ch,
        &btn_sweep,
        &btn_log,
        &btn_tx_on,
        &btn_tx_off,
        &btn_reset,
        &matrix,
    });

    field_band.on_change = [this](size_t, ui::OptionsField::value_t v) {
        sweeping_ = false;
        btn_sweep.set_text("SWP");
        select_band(static_cast<size_t>(v));
    };

    field_ch.on_change = [this](size_t, ui::OptionsField::value_t v) {
        ctrl_ch_ = static_cast<uint8_t>(v);
    };

    btn_sweep.on_select = [this](ui::Button&) {
        if (tx_busy_) return;
        sweeping_ = !sweeping_;
        sweep_ticks_ = 0;
        btn_sweep.set_text(sweeping_ ? "STP" : "SWP");
        status_err_ = false;
        status_str_ = sweeping_ ? "SWEEPING ALL 14 US IoT BANDS..." : "SWEEP PAUSED // MONITORING";
        refresh_hud();
    };

    btn_log.on_select = [this](ui::Button&) {
        logging_ = !logging_;
        btn_log.set_text(logging_ ? "L:ON" : "LOG");
        status_err_ = false;
        status_str_ = logging_ ? "LOGGING HITS -> /LOGS/IOT_DETECT.CSV" : "CSV LOGGING OFF";
        refresh_hud();
    };

    btn_tx_on.on_select = [this](ui::Button&) { fire_ook_control(true); };
    btn_tx_off.on_select = [this](ui::Button&) { fire_ook_control(false); };

    btn_reset.on_select = [this](ui::Button&) {
        for (size_t i = 0; i < kNumBands; ++i) {
            peaks_[i] = -95;
            hits_[i] = 0;
        }
        status_err_ = false;
        status_str_ = "CLEARED ALL BAND PEAKS & HITS";
        refresh_hud();
    };

    start_rx_mode();
    select_band(6);  // 433.920 MHz Smart Home default
}

IotOpsView::~IotOpsView() {
    if (tx_busy_) {
        baseband::kill_ook();
        stop_ook_file_tx();
    }
    receiver_model.disable();
    baseband::shutdown();
}

void IotOpsView::focus() {
    field_band.focus();
}

void IotOpsView::start_rx_mode() {
    baseband::shutdown();
    baseband::run_image(portapack::spi_flash::image_tag_am_audio);
    receiver_model.set_modulation(ReceiverModel::Mode::AMAudio);
    receiver_model.set_hidden_offset(0);
    receiver_model.set_sampling_rate(3072000);
    receiver_model.set_baseband_bandwidth(1750000);
    receiver_model.set_am_configuration(0, AMConfigureMessage::Zoom_waterfall::ZOOM_x_1);
    receiver_model.set_frequency_step(25000);
    receiver_model.enable();
    baseband::set_audio_ddc_frequency(0);
}

void IotOpsView::select_band(size_t idx) {
    if (idx >= kNumBands) idx = 0;
    band_idx_ = idx;
    field_band.set_selected_index(idx, false);
    const auto f = kIotBands[idx].freq_hz;
    field_freq.set_value(f);
    receiver_model.set_target_frequency(f);
    refresh_hud();
}

void IotOpsView::fire_ook_control(bool turn_on) {
    if (tx_busy_) return;
    const auto& b = kIotBands[band_idx_];
    const int64_t target_freq = b.tx_ook_ok ? b.freq_hz : 433920000LL;

    const auto blk = radio::tx_block_reason(target_freq);
    if (blk != radio::ghost::Block::None) {
        status_err_ = true;
        status_str_ = "TX BLOCKED: [SAFE] (USE txarm TO CTRL)";
        refresh_hud();
        return;
    }

    sweeping_ = false;
    btn_sweep.set_text("SWP");
    receiver_model.disable();
    baseband::shutdown();
    baseband::run_image(portapack::spi_flash::image_tag_ook);

    // Build standard EV1527/Princeton 24-bit 1:3 OOK smart-plug/relay frame
    // Fixed lab prefix 0x5555 + channel nibble (A/B/C/D) + ON(0x3)/OFF(0xC)
    static constexpr uint8_t kChNib[4] = {0x1, 0x2, 0x4, 0x8};
    const uint32_t word24 = (0x5555u << 8) | (static_cast<uint32_t>(kChNib[ctrl_ch_ & 3u]) << 4) |
                            (turn_on ? 0x3u : 0xCu);

    ook_data_.frequency = target_freq;
    ook_data_.sample_rate = 2280000U;
    ook_data_.symbol_rate = 2857;  // ~350 us TE
    ook_data_.repeat = 6;
    ook_data_.pause_symbol_duration = 32;
    ook_data_.payload.clear();
    ook_data_.payload.reserve(96);
    for (int bit = 23; bit >= 0; --bit) {
        const bool one = ((word24 >> bit) & 1u) != 0;
        ook_data_.payload.push_back('1');
        ook_data_.payload.push_back(one ? '1' : '0');
        ook_data_.payload.push_back(one ? '1' : '0');
        ook_data_.payload.push_back('0');
    }

    tx_busy_ = true;
    start_ook_file_tx(ook_data_);

    if (!radio::tx_active()) {
        baseband::kill_ook();
        stop_ook_file_tx();
        tx_busy_ = false;
        status_err_ = true;
        status_str_ = "TX BLOCKED BY INTERLOCK [SAFE]";
        start_rx_mode();
        select_band(band_idx_);
        return;
    }

    status_err_ = false;
    status_str_ = std::string("OOK TX ") + (turn_on ? "ON " : "OFF ") +
                  "CH:" + static_cast<char>('A' + (ctrl_ch_ & 3u)) +
                  " @ " + to_string_dec_uint(static_cast<uint32_t>(target_freq / 1000000LL)) + "M";
    refresh_hud();
}

void IotOpsView::finish_tx_return_rx() {
    if (!tx_busy_) return;
    baseband::kill_ook();
    stop_ook_file_tx();
    tx_busy_ = false;
    status_err_ = false;
    status_str_ = "OOK CMD SENT -> RETURNED TO RX";
    start_rx_mode();
    select_band(band_idx_);
}

void IotOpsView::log_detection(size_t idx, int32_t db) {
    ensure_directory(u"LOGS");
    File f{};
    if (!f.append(u"LOGS/IOT_DETECT.CSV").is_valid()) {
        std::string line = std::string(kIotBands[idx].label) + "," +
                           to_string_dec_uint(static_cast<uint32_t>(kIotBands[idx].freq_hz / 1000LL)) + "kHz," +
                           to_string_dec_int(db) + "dB\r\n";
        f.write(line.data(), line.size());
    }
}

void IotOpsView::on_stats(const ChannelStatistics& stats) {
    if (tx_busy_) return;
    last_db_ = stats.max_db;
    if (last_db_ > peaks_[band_idx_]) {
        peaks_[band_idx_] = last_db_;
    }
    if (last_db_ >= -34) {
        if (hits_[band_idx_] < 9999) ++hits_[band_idx_];
        if (logging_) {
            log_detection(band_idx_, last_db_);
        }
        status_err_ = false;
        status_str_ = std::string("ACTIVE IoT: ") + kShortTags[band_idx_] +
                      " (" + to_string_dec_int(last_db_) + " dB)";
    }
    refresh_hud();
}

void IotOpsView::on_frame_tick() {
    if (!sweeping_ || tx_busy_) return;
    ++sweep_ticks_;
    if (sweep_ticks_ >= 28) {  // ~460 ms dwell per IoT band
        sweep_ticks_ = 0;
        select_band((band_idx_ + 1) % kNumBands);
    }
}

void IotOpsView::refresh_hud() {
    matrix.update_state(band_idx_, peaks_, hits_, sweeping_, logging_, tx_busy_,
                        status_str_.c_str(), status_err_);
}

}  // namespace ui::external_app::iot_ops
