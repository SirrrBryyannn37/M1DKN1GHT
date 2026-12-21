/*
 * ARMED-GHOST-v9 SnapReplay - Unified 1-Screen IQ Capture + Instant Replay
 */
#include "ui_snap_replay.hpp"

#include "baseband_api.hpp"
#include "portapack.hpp"
#include "radio.hpp"
#include "string_format.hpp"
#include "transmitter_model.hpp"

#include <algorithm>

using namespace portapack;

namespace ui::external_app::snap_replay {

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

static constexpr int64_t kSnapFreqs[5] = {
    315000000LL, 433920000LL, 868350000LL, 915000000LL, 2437000000LL};

SnapReplayView::SnapReplayView(ui::NavigationView& nav)
    : nav_{nav} {
    add_children({
        &field_frequency,
        &field_amp,
        &field_lna,
        &field_vga,
        &rssi,
        &channel,
        &field_preset,
        &field_bw,
        &lbl_txg,
        &field_txg,
        &check_loop,
        &record_view,
        &txt_file,
        &btn_replay,
        &btn_load,
        &btn_latest,
        &waterfall,
    });

    lbl_txg.set_style(ui::Theme::getInstance()->fg_light);
    txt_file.set_style(ui::Theme::getInstance()->fg_cyan);

    field_preset.set_selected_index(1, false);
    field_bw.set_selected_index(1, false);  // 500k default
    field_txg.set_value(std::min<int32_t>(35, radio::tx_gain_clamp_db()), false);
    field_frequency.set_value(433920000LL);
    field_frequency.set_step(10000);

    record_view.set_auto_trim(true);
    record_view.on_error = [this](std::string msg) {
        txt_file.set("REC ERR: " + msg);
    };

    field_preset.on_change = [this](size_t idx, ui::OptionsField::value_t) {
        apply_preset(idx);
    };
    field_bw.on_change = [this](size_t, ui::OptionsField::value_t bw) {
        apply_bandwidth(static_cast<uint32_t>(bw));
    };
    field_txg.on_change = [this](int32_t v) {
        const int32_t max_g = static_cast<int32_t>(radio::tx_gain_clamp_db());
        if (v > max_g) {
            field_txg.set_value(max_g, false);
            v = max_g;
        }
        transmitter_model.set_tx_gain(static_cast<uint8_t>(v));
    };
    check_loop.on_select = [this](ui::Checkbox&, bool v) {
        loop_replay_ = v;
    };

    btn_replay.on_select = [this](ui::Button&) {
        if (replaying_) {
            stop_replay(true);
        } else {
            if (record_view.is_active()) {
                record_view.stop();
                was_recording_ = false;
                active_path_ = {};
            }
            if (active_path_.empty()) pick_latest_capture();
            start_replay();
        }
    };

    btn_load.on_select = [this](ui::Button&) {
        if (replaying_) stop_replay(true);
        auto open_view = nav_.push<ui::FileLoadView>(".C*");
        ensure_directory(captures_dir);
        open_view->push_dir(captures_dir);
        open_view->on_changed = [this](std::filesystem::path p) {
            nav_.set_on_pop([this, p]() {
                load_capture_file(p);
            });
        };
    };

    btn_latest.on_select = [this](ui::Button&) {
        if (replaying_) stop_replay(true);
        pick_latest_capture();
    };

    sig_tick_ = rtc_time::signal_tick_second += [this]() { on_tick_second(); };

    enter_capture_mode();
}

SnapReplayView::~SnapReplayView() {
    rtc_time::signal_tick_second -= sig_tick_;
    stop_replay(false);
    record_view.stop();
    waterfall.stop();
    receiver_model.disable();
    transmitter_model.disable();
    baseband::shutdown();
}

void SnapReplayView::on_show() {
    View::on_show();
    shown_ = true;
    waterfall.start();
}

void SnapReplayView::on_hide() {
    shown_ = false;
    waterfall.stop();
    View::on_hide();
}

void SnapReplayView::set_parent_rect(ui::Rect new_parent_rect) {
    View::set_parent_rect(new_parent_rect);
    ui::Rect wf_rect{0, header_height, new_parent_rect.width(), new_parent_rect.height() - header_height};
    waterfall.set_parent_rect(wf_rect);
}

void SnapReplayView::focus() {
    record_view.focus();
}

void SnapReplayView::enter_capture_mode() {
    replaying_ = false;
    waterfall.stop();
    transmitter_model.disable();
    baseband::shutdown();
    baseband::run_image(portapack::spi_flash::image_tag_capture);

    receiver_model.set_modulation(ReceiverModel::Mode::Capture);
    receiver_model.enable();
    apply_bandwidth(capture_rate_);
    btn_replay.set_text("REPLAY IQ");
}

void SnapReplayView::apply_preset(size_t idx) {
    if (idx >= 5) idx = 1;
    field_frequency.set_value(kSnapFreqs[idx]);
    receiver_model.set_target_frequency(kSnapFreqs[idx]);
    active_meta_.center_frequency = kSnapFreqs[idx];
}

void SnapReplayView::apply_bandwidth(uint32_t bw_hz) {
    capture_rate_ = bw_hz;
    if (replaying_) return;

    waterfall.stop();
    record_view.set_file_type(bw_hz >= 1500000 ? ui::RecordView::FileType::RawS8
                                               : ui::RecordView::FileType::RawS16);
    auto actual_sr = record_view.set_sampling_rate(bw_hz);
    receiver_model.set_sampling_rate(actual_sr);
    receiver_model.set_baseband_bandwidth(ui::filter_bandwidth_for_sampling_rate(actual_sr));
    if (shown_) {
        waterfall.start();
    }
}

void SnapReplayView::load_capture_file(const std::filesystem::path& path) {
    active_path_ = path;
    auto meta_path = path;
    meta_path.replace_extension(u".TXT");
    auto m = read_metadata_file(meta_path);
    if (m.is_valid()) {
        active_meta_ = m.value();
        field_frequency.set_value(active_meta_.center_frequency);
    } else {
        active_meta_.center_frequency = field_frequency.value();
        active_meta_.sample_rate = capture_rate_;
    }
    txt_file.set("RDY: " + active_path_.filename().string());
    txt_file.set_style(ui::Theme::getInstance()->fg_green);
}

void SnapReplayView::pick_latest_capture() {
    ensure_directory(captures_dir);
    std::filesystem::path latest{};
    for (const auto& entry : std::filesystem::directory_iterator(captures_dir, u"*")) {
        if (!std::filesystem::is_regular_file(entry.status())) continue;
        auto ext = entry.path().extension().string();
        if (ext == ".C16" || ext == ".c16" || ext == ".C8" || ext == ".c8") {
            auto full = captures_dir / entry.path();
            if (latest.empty() || full.string() > latest.string()) {
                latest = full;
            }
        }
    }
    if (!latest.empty()) {
        load_capture_file(latest);
    } else {
        txt_file.set("NO CAPTURES - HIT REC FIRST");
        txt_file.set_style(ui::Theme::getInstance()->fg_yellow);
    }
}

void SnapReplayView::start_replay() {
    if (active_path_.empty()) {
        txt_file.set("RECORD OR LOAD A .C16/.C8 FIRST");
        return;
    }

    const auto target_freq = field_frequency.value();
    const auto blk = radio::tx_block_reason(target_freq);
    if (blk != radio::ghost::Block::None) {
        txt_file.set(tx_block_text(blk));
        txt_file.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }

    record_view.stop();
    was_recording_ = false;
    waterfall.stop();
    receiver_model.disable();
    baseband::shutdown();

    auto reader = std::make_unique<FileConvertReader>();
    if (reader->open(active_path_).is_valid()) {
        txt_file.set("ERR: OPEN CAPTURE FAILED");
        enter_capture_mode();
        return;
    }

    const auto schedule = replay::select(active_meta_.sample_rate);
    if (!schedule.valid()) {
        txt_file.set("ERR: BAD SAMPLE RATE");
        enter_capture_mode();
        return;
    }

    baseband::run_image(portapack::spi_flash::image_tag_replay);
    baseband::set_sample_rate(active_meta_.sample_rate,
                              static_cast<OversampleRate>(schedule.total_factor));

    const uint8_t tx_g = std::min<uint8_t>(static_cast<uint8_t>(field_txg.value()), radio::tx_gain_clamp_db());
    if (field_txg.value() != tx_g) {
        field_txg.set_value(tx_g, false);
    }
    transmitter_model.set_target_frequency(target_freq);
    transmitter_model.set_sampling_rate(schedule.output_rate);
    transmitter_model.set_baseband_bandwidth(active_meta_.sample_rate <= 500000 ? 1750000 : 2500000);
    transmitter_model.set_tx_gain(tx_g);
    transmitter_model.set_rf_amp(false);
    transmitter_model.enable();

    if (!radio::tx_active()) {
        transmitter_model.disable();
        const auto post_blk = radio::tx_block_reason(target_freq);
        enter_capture_mode();
        txt_file.set(post_blk != radio::ghost::Block::None ? tx_block_text(post_blk) : "TX BLOCKED: [SAFE]");
        txt_file.set_style(ui::Theme::getInstance()->fg_red);
        return;
    }

    const bool input_is_c8 = (schedule.total_factor == 1) && reader->convert_c8_to_c16;
    if (input_is_c8) reader->convert_c8_to_c16 = false;

    ready_signal_ = false;
    replaying_ = true;
    btn_replay.set_text("STOP TX");
    txt_file.set("TX: " + active_path_.filename().string());
    txt_file.set_style(ui::Theme::getInstance()->fg_red);

    replay_thread_ = std::make_unique<ReplayThread>(
        std::move(reader),
        0x4000,
        3,
        &ready_signal_,
        [](uint32_t rc) {
            ReplayThreadDoneMessage msg{rc};
            EventDispatcher::send_message(msg);
        },
        true,
        input_is_c8);

    if (shown_) {
        waterfall.start();
    }
}

void SnapReplayView::stop_replay(bool resume_capture) {
    replay_thread_.reset();
    transmitter_model.disable();
    replaying_ = false;
    btn_replay.set_text("REPLAY IQ");
    if (resume_capture) {
        enter_capture_mode();
        txt_file.set("RX READY: " + (active_path_.empty() ? std::string("HIT REC") : active_path_.filename().string()));
        txt_file.set_style(ui::Theme::getInstance()->fg_cyan);
    }
}

void SnapReplayView::on_replay_done(uint32_t rc) {
    if (!replaying_) return;
    if (rc == ReplayThread::END_OF_FILE && loop_replay_) {
        const auto blk = radio::tx_block_reason(field_frequency.value());
        if (blk != radio::ghost::Block::None) {
            stop_replay(true);
            txt_file.set(tx_block_text(blk));
            txt_file.set_style(ui::Theme::getInstance()->fg_red);
            return;
        }
        replay_thread_.reset();
        transmitter_model.disable();
        start_replay();
        return;
    }
    stop_replay(true);
    txt_file.set("REPLAY DONE -> RX LIVE");
    txt_file.set_style(ui::Theme::getInstance()->fg_green);
}

void SnapReplayView::on_tick_second() {
    if (replaying_) {
        if (!radio::tx_active()) {
            const auto blk = radio::tx_block_reason(field_frequency.value());
            stop_replay(true);
            txt_file.set(blk != radio::ghost::Block::None ? tx_block_text(blk) : "TX BLOCKED: [SAFE]");
            txt_file.set_style(ui::Theme::getInstance()->fg_red);
        }
        return;
    }
    const bool rec_now = record_view.is_active();
    if (was_recording_ && !rec_now) {
        was_recording_ = false;
        active_path_ = {};
        pick_latest_capture();
    } else {
        was_recording_ = rec_now;
    }
}

}  // namespace ui::external_app::snap_replay
