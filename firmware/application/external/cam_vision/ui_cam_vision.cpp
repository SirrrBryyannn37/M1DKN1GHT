/*
 * GH0STD34D CCTV Vision - Live Wireless Analog CCTV & FPV Video Receiver
 */
#include "ui_cam_vision.hpp"

#include "portapack.hpp"
#include "audio.hpp"
#include "string_format.hpp"
#include "file_path.hpp"

using namespace portapack;

namespace ui::external_app::cam_vision {

static constexpr CamChannelPreset kCamPresets[48] = {
    // 2.4 GHz Wireless Analog CCTV / Spy / Baby / Backup Cameras (CH1-CH8)
    {"2.4G CCTV C1 ", 2410000000LL, CctvBand::B24G},
    {"2.4G CCTV C2 ", 2414000000LL, CctvBand::B24G},
    {"2.4G CCTV C3 ", 2432000000LL, CctvBand::B24G},
    {"2.4G CCTV C4 ", 2450000000LL, CctvBand::B24G},
    {"2.4G CCTV C5 ", 2468000000LL, CctvBand::B24G},
    {"2.4G CCTV C6 ", 2470000000LL, CctvBand::B24G},
    {"2.4G CCTV C7 ", 2490000000LL, CctvBand::B24G},
    {"2.4G CCTV C8 ", 2510000000LL, CctvBand::B24G},
    // 1.2 GHz Long-Range LawMate / Security Analog CCTV (C1-C8)
    {"1.2G CCTV C1 ", 1080000000LL, CctvBand::B12G},
    {"1.2G CCTV C2 ", 1120000000LL, CctvBand::B12G},
    {"1.2G CCTV C3 ", 1160000000LL, CctvBand::B12G},
    {"1.2G CCTV C4 ", 1200000000LL, CctvBand::B12G},
    {"1.2G CCTV C5 ", 1240000000LL, CctvBand::B12G},
    {"1.2G CCTV C6 ", 1258000000LL, CctvBand::B12G},
    {"1.2G CCTV C7 ", 1280000000LL, CctvBand::B12G},
    {"1.2G CCTV C8 ", 1320000000LL, CctvBand::B12G},
    // 900 MHz ISM Wireless Security / Hidden Analog CCTV (N1-N6)
    {"900M CCTV N1 ", 906000000LL, CctvBand::B900M},
    {"900M CCTV N2 ", 910000000LL, CctvBand::B900M},
    {"900M CCTV N3 ", 914000000LL, CctvBand::B900M},
    {"900M CCTV N4 ", 918000000LL, CctvBand::B900M},
    {"900M CCTV N5 ", 922000000LL, CctvBand::B900M},
    {"900M CCTV N6 ", 926000000LL, CctvBand::B900M},
    // VHF / UHF Analog CCTV RF Modulator & Coax Leakage Channels
    {"VHF CCTV CH2 ", 55250000LL, CctvBand::TV_COAX},
    {"VHF CCTV CH3 ", 61250000LL, CctvBand::TV_COAX},
    {"VHF CCTV CH4 ", 67250000LL, CctvBand::TV_COAX},
    {"VHF CCTV CH7 ", 175250000LL, CctvBand::TV_COAX},
    {"UHF CCTV U14 ", 471250000LL, CctvBand::TV_COAX},
    {"UHF CCTV U36 ", 603250000LL, CctvBand::TV_COAX},
    // 5.8 GHz Wireless Camera / FPV RaceBand (R1-R8)
    {"5.8G Race R1 ", 5658000000LL, CctvBand::B58G},
    {"5.8G Race R2 ", 5695000000LL, CctvBand::B58G},
    {"5.8G Race R3 ", 5732000000LL, CctvBand::B58G},
    {"5.8G Race R4 ", 5769000000LL, CctvBand::B58G},
    {"5.8G Race R5 ", 5806000000LL, CctvBand::B58G},
    {"5.8G Race R6 ", 5843000000LL, CctvBand::B58G},
    {"5.8G Race R7 ", 5880000000LL, CctvBand::B58G},
    {"5.8G Race R8 ", 5917000000LL, CctvBand::B58G},
    // 5.8 GHz FatShark / ImmersionRC (F1-F8)
    {"5.8G FatS F1 ", 5740000000LL, CctvBand::B58G},
    {"5.8G FatS F2 ", 5760000000LL, CctvBand::B58G},
    {"5.8G FatS F3 ", 5780000000LL, CctvBand::B58G},
    {"5.8G FatS F4 ", 5800000000LL, CctvBand::B58G},
    {"5.8G FatS F5 ", 5820000000LL, CctvBand::B58G},
    {"5.8G FatS F6 ", 5840000000LL, CctvBand::B58G},
    {"5.8G FatS F7 ", 5860000000LL, CctvBand::B58G},
    {"5.8G FatS F8 ", 5880000000LL, CctvBand::B58G},
    // 5.8 GHz Boscam A (A1-A4)
    {"5.8G Bosc A1 ", 5865000000LL, CctvBand::B58G},
    {"5.8G Bosc A2 ", 5845000000LL, CctvBand::B58G},
    {"5.8G Bosc A3 ", 5825000000LL, CctvBand::B58G},
    {"5.8G Bosc A4 ", 5805000000LL, CctvBand::B58G},
};

/* CamRasterWidget ******************************************************/

static constexpr uint8_t kScaleIdx[240] = {
    0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 14, 15, 15, 16, 16, 17, 18, 18, 19, 19, 20, 20, 21, 21, 22, 22, 23, 23, 24, 24, 25, 26, 26, 27, 27, 28, 28, 29, 29, 30, 30, 31, 31, 32, 32, 33, 33, 34, 35, 35, 36, 36, 37, 37, 38, 38, 39, 39, 40, 40, 41, 41, 42, 43, 43, 44, 44, 45, 45, 46, 46, 47, 47, 48, 48, 49, 49, 50, 50, 51, 52, 52, 53, 53, 54, 54, 55, 55, 56, 56, 57, 57, 58, 58, 59, 60, 60, 61, 61, 62, 62, 63, 63, 64, 64, 65, 65, 66, 66, 67, 67, 68, 69, 69, 70, 70, 71, 71, 72, 72, 73, 73, 74, 74, 75, 75, 76, 77, 77, 78, 78, 79, 79, 80, 80, 81, 81, 82, 82, 83, 83, 84, 84, 85, 86, 86, 87, 87, 88, 88, 89, 89, 90, 90, 91, 91, 92, 92, 93, 94, 94, 95, 95, 96, 96, 97, 97, 98, 98, 99, 99, 100, 100, 101, 101, 102, 103, 103, 104, 104, 105, 105, 106, 106, 107, 107, 108, 108, 109, 109, 110, 111, 111, 112, 112, 113, 113, 114, 114, 115, 115, 116, 116, 117, 117, 118, 118, 119, 120, 120, 121, 121, 122, 122, 123, 123, 124, 124, 125, 125, 126, 126, 127
};

CamRasterWidget::CamRasterWidget(ui::Rect parent_rect)
    : ui::Widget{parent_rect} {
    rebuild_palette_lut();
}

void CamRasterWidget::set_palette(CamPalette p) {
    palette_ = p;
    rebuild_palette_lut();
}

void CamRasterWidget::rebuild_palette_lut() {
    for (uint32_t i = 0; i < 256; ++i) {
        palette_lut_[i] = compute_palette_color(static_cast<uint8_t>(i));
    }
}

void CamRasterWidget::on_show() {
    clear_screen();
}

void CamRasterWidget::on_hide() {
    if (snap_recording_) {
        finish_bmp_file(false);
    }
}

void CamRasterWidget::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    painter.fill_rectangle(r, ui::Color::black());
    painter.draw_rectangle(r, ui::Color(0, 80, 90));
}

void CamRasterWidget::clear_screen() {
    display.fill_rectangle(screen_rect(), ui::Color::black());
}

void CamRasterWidget::arm_snapshot() {
    if (!snap_recording_) {
        snap_armed_ = true;
    }
}

bool CamRasterWidget::consume_snap_result(std::string& out_msg) {
    if (!snap_done_flag_) return false;
    snap_done_flag_ = false;
    out_msg = snap_status_;
    return true;
}

ui::Color CamRasterWidget::compute_palette_color(uint8_t v) const {
    switch (palette_) {
        case CamPalette::NVG: {
            uint8_t r = (v > 215) ? static_cast<uint8_t>((v - 215) * 6) : static_cast<uint8_t>(v >> 4);
            uint8_t g = v;
            uint8_t b = (v > 225) ? static_cast<uint8_t>((v - 225) * 7) : static_cast<uint8_t>(v >> 3);
            return ui::Color(r, g, b);
        }
        case CamPalette::FLIR: {
            if (v < 64) {
                return ui::Color(static_cast<uint8_t>(v * 2), 0, static_cast<uint8_t>(40 + v * 3));
            } else if (v < 128) {
                uint8_t t = static_cast<uint8_t>(v - 64);
                return ui::Color(static_cast<uint8_t>(128 + t * 2), static_cast<uint8_t>(t), static_cast<uint8_t>(232 - t * 3));
            } else if (v < 192) {
                uint8_t t = static_cast<uint8_t>(v - 128);
                return ui::Color(255, static_cast<uint8_t>(64 + t * 3), static_cast<uint8_t>(t >> 1));
            } else {
                uint8_t t = static_cast<uint8_t>(v - 192);
                return ui::Color(255, 255, static_cast<uint8_t>(32 + t * 3));
            }
        }
        case CamPalette::INV: {
            uint8_t inv = static_cast<uint8_t>(255 - v);
            return ui::Color(inv, inv, inv);
        }
        case CamPalette::BW:
        default:
            return ui::Color(v, v, v);
    }
}

bool CamRasterWidget::begin_bmp_file() {
    ensure_directory(captures_dir);
    auto path = next_filename_matching_pattern(captures_dir / u"CCTV_????.BMP");
    if (path.empty()) {
        snap_status_ = "SNAP ERR: SD FULL";
        snap_done_flag_ = true;
        return false;
    }

    snap_file_ = std::make_unique<File>();
    auto err = snap_file_->create(path);
    if (err.is_valid()) {
        snap_file_.reset();
        snap_status_ = "SNAP ERR: OPEN FAIL";
        snap_done_flag_ = true;
        return false;
    }

    bmp_row_ = std::make_unique<uint8_t[]>(240 * 3);
    if (!bmp_row_) {
        snap_file_.reset();
        snap_status_ = "SNAP ERR: OOM";
        snap_done_flag_ = true;
        return false;
    }

    bmp_header_t hdr{};
    hdr.signature = 0x4D42;
    hdr.size = sizeof(bmp_header_t) + (240u * 3u * 104u);
    hdr.reserved_1 = 0;
    hdr.reserved_2 = 0;
    hdr.image_data = sizeof(bmp_header_t);
    hdr.BIH_size = 40;
    hdr.width = 240;
    hdr.height = -104;  // Top-down 24-bit BGR
    hdr.planes = 1;
    hdr.bpp = 24;
    hdr.compression = 0;
    hdr.data_size = 240u * 3u * 104u;
    hdr.h_res = 2835;
    hdr.v_res = 2835;
    hdr.colors_count = 0;
    hdr.icolors_count = 0;

    auto wr = snap_file_->write(&hdr, sizeof(hdr));
    if (wr.is_error()) {
        snap_file_.reset();
        bmp_row_.reset();
        snap_status_ = "SNAP ERR: HDR WRITE";
        snap_done_flag_ = true;
        return false;
    }

    snap_status_ = "SAVED /CAPTURES/" + path.filename().string();
    return true;
}

void CamRasterWidget::finish_bmp_file(bool ok) {
    if (snap_file_) {
        snap_file_->sync();
        snap_file_.reset();
    }
    bmp_row_.reset();
    snap_recording_ = false;
    if (!ok) {
        snap_status_ = "SNAP ABORTED";
    }
    snap_done_flag_ = true;
}

void CamRasterWidget::render_scaled_line(const uint8_t* src128, ui::Coord y_abs, bool record_row) {
    if (record_row && bmp_row_ && snap_file_) {
        for (size_t x = 0; x < 240; ++x) {
            const uint8_t v = src128[kScaleIdx[x]];
            ui::Color c = palette_lut_[v];
            line_buffer_[x] = c;
            bmp_row_[x * 3 + 0] = c.b();
            bmp_row_[x * 3 + 1] = c.g();
            bmp_row_[x * 3 + 2] = c.r();
        }
        auto wr = snap_file_->write(bmp_row_.get(), 240 * 3);
        if (wr.is_error()) {
            finish_bmp_file(false);
        }
    } else {
        for (size_t x = 0; x < 240; ++x) {
            line_buffer_[x] = palette_lut_[src128[kScaleIdx[x]]];
        }
    }
    display.draw_pixels({0, y_abs, 240, 1}, line_buffer_, 240);
    display.draw_pixels({0, static_cast<ui::Coord>(y_abs + 1), 240, 1}, line_buffer_, 240);
}

void CamRasterWidget::on_channel_spectrum(const ChannelSpectrum& spectrum) {
    if (paused_ || screen_rect().is_empty()) return;

    for (size_t i = 0; i < 128; ++i) {
        window_buffer_[i] = window_buffer_[i + 256];
    }

    uint8_t lo = 255;
    uint8_t hi = 0;
    for (size_t i = 0; i < 256; ++i) {
        const uint8_t v = static_cast<uint8_t>(255 - spectrum.db[i]);
        window_buffer_[i + 128] = v;
        if (v < lo) lo = v;
        if (v > hi) hi = v;
    }
    last_contrast_ = static_cast<uint8_t>(hi - lo);

    if (batch_idx_ == 0 && snap_armed_) {
        snap_armed_ = false;
        snap_recording_ = begin_bmp_file();
    }

    const ui::Coord top_abs = screen_rect().top();
    const ui::Coord y0 = static_cast<ui::Coord>(top_abs + batch_idx_ * 4);
    const ui::Coord y1 = static_cast<ui::Coord>(top_abs + batch_idx_ * 4 + 2);

    render_scaled_line(&window_buffer_[x_corr_], y0, snap_recording_);
    render_scaled_line(&window_buffer_[128 + x_corr_], y1, snap_recording_);

    batch_idx_++;
    if (batch_idx_ >= 52) {
        batch_idx_ = 0;
        if (snap_recording_) {
            finish_bmp_file(true);
        }
    }
}

/* CamVisionView ********************************************************/

CamVisionView::CamVisionView(ui::NavigationView& nav)
    : nav_{nav} {
    ui::OptionsField::options_t opts;
    opts.reserve(NUM_PRESETS);
    for (size_t i = 0; i < NUM_PRESETS; ++i) {
        opts.push_back({kCamPresets[i].name, static_cast<int32_t>(i)});
    }
    field_preset.set_options(opts);

    add_children({
        &field_frequency,
        &field_amp,
        &field_lna,
        &field_vga,
        &rssi,
        &field_preset,
        &field_palette,
        &lbl_hsync,
        &field_hsync,
        &txt_fps,
        &txt_status,
        &raster,
        &btn_band,
        &btn_prev,
        &btn_next,
        &btn_scan,
        &btn_snap,
    });

    txt_fps.set_style(ui::Theme::getInstance()->fg_green);
    txt_status.set_style(ui::Theme::getInstance()->fg_cyan);
    lbl_hsync.set_style(ui::Theme::getInstance()->fg_light);

    field_frequency.on_edit_shown = [this]() {
        freq_editing_ = true;
        raster.set_paused(true);
    };
    field_frequency.on_edit_hidden = [this]() {
        freq_editing_ = false;
        raster.set_paused(false);
        raster.clear_screen();
        baseband::spectrum_streaming_start();
    };

    field_preset.on_change = [this](size_t, ui::OptionsField::value_t v) {
        select_preset(static_cast<size_t>(v));
    };

    field_palette.on_change = [this](size_t, ui::OptionsField::value_t v) {
        raster.set_palette(static_cast<CamPalette>(v));
    };

    field_hsync.set_value(10);
    field_hsync.on_change = [this](int32_t v) {
        raster.set_hsync(static_cast<uint8_t>(v));
    };

    btn_band.on_select = [this](ui::Button&) {
        cycle_band();
    };
    btn_prev.on_select = [this](ui::Button&) {
        scanning_ = false;
        btn_scan.set_text("SCAN");
        txt_fps.set("LIVE");
        txt_fps.set_style(ui::Theme::getInstance()->fg_green);
        step_preset(-1);
    };
    btn_next.on_select = [this](ui::Button&) {
        scanning_ = false;
        btn_scan.set_text("SCAN");
        txt_fps.set("LIVE");
        txt_fps.set_style(ui::Theme::getInstance()->fg_green);
        step_preset(1);
    };
    btn_scan.on_select = [this](ui::Button&) {
        toggle_scan();
    };
    btn_snap.on_select = [this](ui::Button&) {
        raster.arm_snapshot();
        update_status_line("CAPTURING CCTV...");
    };

    // Start Analog Video M4 DSP image
    audio::output::mute();
    baseband::shutdown();
    baseband::run_image(portapack::spi_flash::image_tag_am_tv);

    receiver_model.set_modulation(ReceiverModel::Mode::WidebandFMAudio);
    receiver_model.set_sampling_rate(2000000);
    receiver_model.set_baseband_bandwidth(2000000);
    if (!settings_.loaded()) {
        field_lna.set_value(32);
        field_vga.set_value(32);
        field_amp.set_value(0);
    }
    receiver_model.enable();

    select_preset(0);  // 2.4G CCTV CH1 (2410 MHz) default
}

CamVisionView::~CamVisionView() {
    baseband::spectrum_streaming_stop();
    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();
}

void CamVisionView::on_show() {
    View::on_show();
    baseband::spectrum_streaming_start();
}

void CamVisionView::on_hide() {
    baseband::spectrum_streaming_stop();
    raster.on_hide();
    View::on_hide();
}

void CamVisionView::focus() {
    btn_scan.focus();
}

bool CamVisionView::preset_matches_band(size_t idx) const {
    if (active_band_ == CctvBand::ALL) return true;
    return kCamPresets[idx].band == active_band_;
}

const char* CamVisionView::band_label() const {
    switch (active_band_) {
        case CctvBand::B24G: return "2.4G";
        case CctvBand::B12G: return "1.2G";
        case CctvBand::B900M: return "900M";
        case CctvBand::TV_COAX: return "TV/C";
        case CctvBand::B58G: return "5.8G";
        case CctvBand::ALL:
        default: return "ALL";
    }
}

void CamVisionView::cycle_band() {
    uint8_t next = static_cast<uint8_t>(active_band_) + 1u;
    if (next >= static_cast<uint8_t>(CctvBand::COUNT)) next = 0;
    active_band_ = static_cast<CctvBand>(next);
    btn_band.set_text(band_label());

    if (!preset_matches_band(preset_idx_)) {
        for (size_t i = 0; i < NUM_PRESETS; ++i) {
            if (preset_matches_band(i)) {
                select_preset(i);
                return;
            }
        }
    }
    update_status_line(std::string("BAND: ") + band_label());
}

void CamVisionView::select_preset(size_t idx) {
    if (idx >= NUM_PRESETS) idx = 0;
    preset_idx_ = idx;
    lock_hits_ = 0;
    field_preset.set_selected_index(idx, false);
    field_frequency.set_value(kCamPresets[idx].freq_hz);
    receiver_model.set_target_frequency(kCamPresets[idx].freq_hz);
    update_status_line();
}

void CamVisionView::step_preset(int32_t delta) {
    int32_t cur = static_cast<int32_t>(preset_idx_);
    for (size_t tries = 0; tries < NUM_PRESETS; ++tries) {
        cur += (delta >= 0) ? 1 : -1;
        if (cur < 0) cur = static_cast<int32_t>(NUM_PRESETS - 1);
        if (cur >= static_cast<int32_t>(NUM_PRESETS)) cur = 0;
        if (preset_matches_band(static_cast<size_t>(cur))) {
            select_preset(static_cast<size_t>(cur));
            return;
        }
    }
}

void CamVisionView::toggle_scan() {
    scanning_ = !scanning_;
    scan_ticks_ = 0;
    lock_hits_ = 0;
    btn_scan.set_text(scanning_ ? "STOP" : "SCAN");
    txt_fps.set(scanning_ ? "SCAN" : "LIVE");
    txt_fps.set_style(scanning_ ? ui::Theme::getInstance()->fg_yellow
                                : ui::Theme::getInstance()->fg_green);
    update_status_line(scanning_ ? (std::string("HUNT ") + band_label() + " CCTV") : "HOLD ON CHANNEL");
}

void CamVisionView::update_status_line(const std::string& extra) {
    std::string s = std::string(kCamPresets[preset_idx_].name);
    if (!extra.empty()) {
        s += "| " + extra;
    } else {
        s += "| " + to_string_dec_uint(preset_idx_ + 1) + "/48";
    }
    txt_status.set_style(ui::Theme::getInstance()->fg_cyan);
    txt_status.set(s);
}

void CamVisionView::on_frame_sync() {
    bool got_frame = false;
    if (channel_fifo_ && !freq_editing_) {
        ChannelSpectrum spectrum;
        uint8_t budget = 2;
        while (budget-- && channel_fifo_->out(spectrum)) {
            raster.on_channel_spectrum(spectrum);
            got_frame = true;
        }
        // Discard stale excess packets so touch, buttons, and USB shell never freeze.
        uint8_t drop = 4;
        while (drop-- && channel_fifo_->out(spectrum)) {}
    }

    std::string snap_msg;
    if (raster.consume_snap_result(snap_msg)) {
        txt_status.set(snap_msg);
        txt_status.set_style(ui::Theme::getInstance()->fg_yellow);
    }

    if (scanning_ && !freq_editing_) {
        scan_ticks_++;
        // After ~0.8s settle, check video sync contrast for auto-lock on live CCTV carrier
        if (got_frame && scan_ticks_ >= 48) {
            if (raster.last_contrast() >= 145) {
                if (++lock_hits_ >= 6) {
                    scanning_ = false;
                    btn_scan.set_text("SCAN");
                    txt_fps.set("LOCK");
                    txt_fps.set_style(ui::Theme::getInstance()->fg_green);
                    update_status_line("CCTV SIGNAL LOCK!");
                    return;
                }
            } else if (lock_hits_ > 0) {
                lock_hits_--;
            }
        }
        // Dwell ~2.0 seconds per camera channel if no strong carrier lock
        if (scan_ticks_ >= 120) {
            scan_ticks_ = 0;
            step_preset(1);
        }
    }
    frame_counter_++;
}

}  // namespace ui::external_app::cam_vision
