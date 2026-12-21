/*
 * ARMED-GHOST-v9 PageFeed - Live Color-Coded POCSAG Dispatch Terminal
 */
#include "ui_page_feed.hpp"

#include "audio.hpp"
#include "baseband_api.hpp"
#include "file_path.hpp"
#include "portapack.hpp"
#include "portapack_persistent_memory.hpp"
#include "rtc_time.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

using namespace portapack;
using namespace pocsag;

namespace ui::external_app::page_feed {

static constexpr int64_t kPagerFreqs[8] = {
    152240000LL, 152840000LL, 157450000LL, 158700000LL,
    454025000LL, 466175000LL, 929612500LL, 931937500LL};

/* PagerTelemetryBar *****************************************************/

void PagerTelemetryBar::set_stats(uint32_t baud, uint32_t bits, uint8_t frames, bool sync, uint16_t rx_cnt) {
    if (baud_ == baud && bits_ == bits && frames_ == frames && sync_ == sync && rx_cnt_ == rx_cnt) {
        return;
    }
    baud_ = baud;
    bits_ = bits;
    frames_ = frames;
    sync_ = sync;
    rx_cnt_ = rx_cnt;
    set_dirty();
}

void PagerTelemetryBar::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg(6, 14, 10);
    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, sync_ ? ui::Color::green() : ui::Color(25, 85, 55));

    // Sync LED + Baud + Frame count + RX count
    painter.fill_rectangle({static_cast<ui::Coord>(r.left() + 5), static_cast<ui::Coord>(r.top() + 5), 8, 8},
                           sync_ ? ui::Color::green() : ui::Color(60, 40, 40));
    painter.draw_string({static_cast<ui::Coord>(r.left() + 17), static_cast<ui::Coord>(r.top() + 5)},
                        ui::font::fixed_5x8, sync_ ? ui::Color::green() : ui::Color::light_grey(), bg,
                        sync_ ? "SYNC" : "WAIT");

    std::string bstr = (baud_ > 0) ? (to_string_dec_uint(baud_) + "bps") : "----bps";
    painter.draw_string({static_cast<ui::Coord>(r.left() + 48), static_cast<ui::Coord>(r.top() + 5)},
                        ui::font::fixed_5x8, ui::Color::cyan(), bg, bstr);

    painter.draw_string({static_cast<ui::Coord>(r.right() - 52), static_cast<ui::Coord>(r.top() + 5)},
                        ui::font::fixed_5x8, ui::Color::yellow(), bg,
                        "MSG:" + to_string_dec_uint(rx_cnt_, 3, '0'));

    // Live 32-bit FSK demodulated bit matrix strip across bottom row
    for (uint8_t b = 0; b < 32; ++b) {
        bool bit = ((bits_ >> b) & 1u) != 0;
        int16_t bx = static_cast<int16_t>(r.left() + 5 + b * 7);
        painter.fill_rectangle({bx, static_cast<ui::Coord>(r.top() + 18), 5, 9},
                               bit ? ui::Color(40, 240, 120) : ui::Color(14, 34, 24));
    }
}

/* PageFeedView **********************************************************/

PageFeedView::PageFeedView(ui::NavigationView& nav)
    : nav_{nav} {
    baseband::run_image(portapack::spi_flash::image_tag_pocsag2);

    add_children({
        &field_frequency,
        &field_amp,
        &field_lna,
        &field_vga,
        &rssi,
        &field_vol,
        &field_preset,
        &field_baud,
        &lbl_sq,
        &field_sq,
        &telemetry,
        &console,
        &btn_prev,
        &btn_next,
        &btn_scan,
        &btn_clr,
    });

    lbl_sq.set_style(ui::Theme::getInstance()->fg_light);
    console.set_style(ui::Theme::getInstance()->bg_darkest_small);

    field_frequency.on_edit_shown = [this]() { freq_editing_ = true; };
    field_frequency.on_edit_hidden = [this]() { freq_editing_ = false; };

    field_sq.set_value(receiver_model.squelch_level());
    field_sq.on_change = [](int32_t v) { receiver_model.set_squelch_level(v); };

    field_preset.on_change = [this](size_t idx, ui::OptionsField::value_t) { apply_preset(idx); };
    field_baud.on_change = [](size_t, ui::OptionsField::value_t b) {
        baseband::set_pocsag(static_cast<int8_t>(b));
    };

    btn_prev.on_select = [this](ui::Button&) {
        scanning_ = false;
        btn_scan.set_text("SCAN");
        apply_preset((preset_idx_ + 7) % 8);
    };
    btn_next.on_select = [this](ui::Button&) {
        scanning_ = false;
        btn_scan.set_text("SCAN");
        apply_preset((preset_idx_ + 1) % 8);
    };
    btn_scan.on_select = [this](ui::Button&) { toggle_scan(); };
    btn_clr.on_select = [this](ui::Button&) {
        console.clear(true);
        packet_cnt_ = 0;
        telemetry.set_stats(last_baud_, last_bits_, last_frames_, last_sync_, 0);
    };

    sig_tick_ = rtc_time::signal_tick_second += [this]() { on_tick_second(); };

    if (portapack::persistent_memory::beep_on_packets()) {
        audio::set_rate(audio::Rate::Hz_24000);
    }
    audio::output::start();

    if (!settings_.loaded()) {
        field_lna.set_value(32);
        field_vga.set_value(32);
        apply_preset(0);
    } else {
        receiver_model.set_target_frequency(field_frequency.value());
    }

    receiver_model.set_modulation(ReceiverModel::Mode::NarrowbandFMAudio);
    receiver_model.set_sampling_rate(3072000);
    receiver_model.set_baseband_bandwidth(max283x::filter::bandwidth_minimum);
    receiver_model.enable();

    baseband::set_pocsag(-1);  // Auto-baud 512/1200/2400
    console.writeln(STR_COLOR_CYAN "PageFeed Live - Auto 512/1200/2400");
}

PageFeedView::~PageFeedView() {
    rtc_time::signal_tick_second -= sig_tick_;
    audio::output::stop();
    receiver_model.disable();
    baseband::shutdown();
}

void PageFeedView::focus() {
    field_preset.focus();
}

void PageFeedView::apply_preset(size_t idx) {
    preset_idx_ = idx % 8;
    field_preset.set_selected_index(preset_idx_, false);
    field_frequency.set_value(kPagerFreqs[preset_idx_]);
    receiver_model.set_target_frequency(kPagerFreqs[preset_idx_]);
}

void PageFeedView::toggle_scan() {
    scanning_ = !scanning_;
    scan_sec_ = 0;
    btn_scan.set_text(scanning_ ? "STOP" : "SCAN");
    console.writeln(scanning_ ? STR_COLOR_YELLOW "[SCANNING 8 PAGER BANDS]" : STR_COLOR_CYAN "[HOLDING CHANNEL]");
}

void PageFeedView::on_tick_second() {
    if (!scanning_ || freq_editing_) return;
    if (++scan_sec_ >= 4) {
        scan_sec_ = 0;
        apply_preset((preset_idx_ + 1) % 8);
    }
}

void PageFeedView::on_stats(const POCSAGStatsMessage* stats) {
    last_baud_ = stats->baud_rate;
    last_bits_ = stats->current_bits;
    last_frames_ = stats->current_frames;
    last_sync_ = stats->has_sync;
    telemetry.set_stats(last_baud_, last_bits_, last_frames_, last_sync_, packet_cnt_);
}

void PageFeedView::log_entry(Timestamp ts, const std::string& text) {
    if (!logger_) {
        logger_ = std::make_unique<LogFile>();
        ensure_directory(logs_dir);
        logger_->append(logs_dir / u"PAGEFEED.TXT");
    }
    logger_->write_entry(ts, text);
}

void PageFeedView::handle_decoded(Timestamp ts, const std::string& prefix) {
    if (pocsag_state_.errors >= 3) return;

    std::string hdr = "\n" STR_COLOR_CYAN + prefix + " #" + to_string_dec_uint(pocsag_state_.address) +
                      " F" + to_string_dec_uint(pocsag_state_.function);

    if (pocsag_state_.out_type == ADDRESS) {
        console.write(hdr + STR_COLOR_YELLOW " [TONE]");
        log_entry(ts, "#" + to_string_dec_uint(pocsag_state_.address) + " [TONE]");
    } else if (pocsag_state_.out_type == MESSAGE) {
        if (pocsag_state_.new_message) {
            console.writeln(hdr);
            if (pocsag_state_.detected == pocsag::DET_NUMERIC && pocsag_state_.numeric_len > 0) {
                std::string num(pocsag_state_.numeric_buf, pocsag_state_.numeric_len);
                console.writeln(STR_COLOR_GREEN + num);
                log_entry(ts, "#" + to_string_dec_uint(pocsag_state_.address) + " NUM: " + num);
            } else {
                console.write(STR_COLOR_WHITE + pocsag_state_.output);
                log_entry(ts, "#" + to_string_dec_uint(pocsag_state_.address) + " MSG: " + pocsag_state_.output);
            }
        } else {
            console.write(pocsag_state_.output);
        }
    }
}

void PageFeedView::on_packet(const POCSAGPacketMessage* message) {
    packet_cnt_++;
    telemetry.set_stats(last_baud_, last_bits_, last_frames_, last_sync_, packet_cnt_);

    if (message->packet.flag() != NORMAL) return;

    auto ts = message->packet.timestamp();
    std::string prefix = to_string_datetime(ts, HM) + " " + to_string_dec_uint(message->packet.bitrate());

    pocsag_state_.codeword_index = 0;
    pocsag_state_.errors = 0;

    while (pocsag_decode_batch(message->packet, pocsag_state_)) {
        handle_decoded(ts, prefix);
    }
    if (pocsag_state_.mode != STATE_HAVE_ADDRESS) {
        handle_decoded(ts, prefix);
    }

    if (portapack::persistent_memory::beep_on_packets()) {
        baseband::request_audio_beep(1000, 24000, 50);
    }
}

}  // namespace ui::external_app::page_feed
