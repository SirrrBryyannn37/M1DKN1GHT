/*
 * ARMED-GHOST-v9 SnapReplay - Unified 1-Screen IQ Capture + Instant Replay Header
 */
#ifndef __UI_SNAP_REPLAY_HPP__
#define __UI_SNAP_REPLAY_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_receiver.hpp"
#include "ui_freq_field.hpp"
#include "ui_record_view.hpp"
#include "ui_spectrum.hpp"
#include "ui_fileman.hpp"
#include "ui_navigation.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "replay_thread.hpp"
#include "replay_schedule.hpp"
#include "io_convert.hpp"
#include "metadata_file.hpp"
#include "file_path.hpp"
#include "rtc_time.hpp"
#include "message.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace ui::external_app::snap_replay {

class SnapReplayView : public ui::View {
   public:
    explicit SnapReplayView(ui::NavigationView& nav);
    ~SnapReplayView();

    SnapReplayView(const SnapReplayView&) = delete;
    SnapReplayView& operator=(const SnapReplayView&) = delete;

    void on_show() override;
    void on_hide() override;
    void set_parent_rect(ui::Rect new_parent_rect) override;
    void focus() override;

    std::string title() const override { return "SnapReplay IQ"; }

   private:
    static constexpr ui::Dim header_height = 6 * 16;  // 96 px controls + 208 px live 2D waterfall

    void enter_capture_mode();
    void start_replay();
    void stop_replay(bool resume_capture = true);
    void apply_preset(size_t idx);
    void apply_bandwidth(uint32_t bw_hz);
    void load_capture_file(const std::filesystem::path& path);
    void pick_latest_capture();
    void on_replay_done(uint32_t rc);
    void on_tick_second();

    ui::NavigationView& nav_;
    RxRadioState radio_state_{433920000, 1750000, 4000000, ReceiverModel::Mode::Capture};
    app_settings::SettingsManager settings_{"tx_snap_replay", app_settings::Mode::RX};

    uint32_t capture_rate_{500000};
    bool replaying_{false};
    bool ready_signal_{false};
    bool loop_replay_{false};
    bool was_recording_{false};
    bool shown_{false};
    SignalToken sig_tick_{};
    std::filesystem::path active_path_{};
    capture_metadata active_meta_{433920000, 500000};
    std::unique_ptr<ReplayThread> replay_thread_{};

    // Row 0 (y=0..15): Freq, AMP, LNA, VGA, RSSI
    ui::RxFrequencyField field_frequency{{0, 0}, nav_};
    ui::RFAmpField field_amp{{84, 0}};
    ui::LNAGainField field_lna{{102, 0}};
    ui::VGAGainField field_vga{{128, 0}};
    ui::RSSI rssi{{158, 2, 80, 5}};
    ui::Channel channel{{158, 9, 80, 5}};

    // Row 1 (y=16..31): Band Preset, BW, TX Gain
    ui::OptionsField field_preset{
        {0, 16},
        11,
        {
            {"315M Fob   ", 0},
            {"433.9M ISM ", 1},
            {"868.3M EU  ", 2},
            {"915M USISM ", 3},
            {"2437M 2.4G ", 4},
        }};
    ui::OptionsField field_bw{
        {92, 16},
        5,
        {
            {" 250k", 250000},
            {" 500k", 500000},
            {"  1M ", 1000000},
            {"  2M ", 2000000},
        }};
    ui::Text lbl_txg{{138, 16, 32, 16}, "TXG:"};
    ui::NumberField field_txg{{170, 16}, 2, {0, 47}, 1, ' '};
    ui::Checkbox check_loop{{192, 16}, 3, "LP", true};

    // Row 2 (y=32..47): Live RecordView (REC button + byte counter + auto-trim)
    ui::RecordView record_view{
        {0, 32, 240, 16},
        u"SNAP_",
        captures_dir,
        ui::RecordView::FileType::RawS16,
        16384,
        3};

    // Row 3 (y=48..63): Active file & status bar
    ui::Text txt_file{{0, 48, 240, 16}, "REC OR LOAD -> 1-TAP REPLAY"};

    // Row 4-5 (y=64..93): Tactical Replay Control Bar
    ui::Button btn_replay{{2, 65, 96, 28}, "REPLAY IQ"};
    ui::Button btn_load{{102, 65, 68, 28}, "LOAD"};
    ui::Button btn_latest{{174, 65, 64, 28}, "LAST"};

    // Full-Width Live 2D Scrolling Color Waterfall (y=96..303 -> 240 x 208!)
    ui::spectrum::WaterfallView waterfall{false};

    MessageHandlerRegistration msg_fifo_sig_{
        Message::ID::RequestSignal,
        [this](const Message* const p) {
            const auto msg = static_cast<const RequestSignalMessage*>(p);
            if (msg->signal == RequestSignalMessage::Signal::FillRequest) {
                this->ready_signal_ = true;
            }
        }};

    MessageHandlerRegistration msg_replay_done_{
        Message::ID::ReplayThreadDone,
        [this](const Message* const p) {
            const auto msg = static_cast<const ReplayThreadDoneMessage*>(p);
            this->on_replay_done(msg->return_code);
        }};

};

}  // namespace ui::external_app::snap_replay

#endif
