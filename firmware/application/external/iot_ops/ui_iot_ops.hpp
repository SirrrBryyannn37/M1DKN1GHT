/*
 * HORNET-1 IoT Ops - Multi-Band Smart Device RF Detector & Authorized OOK Controller Header
 */
#ifndef __UI_IOT_OPS_HPP__
#define __UI_IOT_OPS_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "ui_receiver.hpp"
#include "ui_freq_field.hpp"
#include "ui_rssi.hpp"
#include "receiver_model.hpp"
#include "ook_file.hpp"
#include "message.hpp"

#include <cstdint>
#include <cstddef>
#include <string>

namespace ui::external_app::iot_ops {

struct IotBand {
    const char* label;   // <= 14 chars
    const char* proto;   // <= 28 chars
    int64_t freq_hz;
    bool tx_ook_ok;      // true for ISM OOK smart-device bands (303/315/433)
};

class IotMatrixWidget : public ui::Widget {
   public:
    explicit IotMatrixWidget(ui::Rect parent_rect) : ui::Widget{parent_rect} {}
    IotMatrixWidget(const IotMatrixWidget&) = delete;
    IotMatrixWidget& operator=(const IotMatrixWidget&) = delete;

    void paint(ui::Painter& painter) override;

    void update_state(size_t active_idx, const int32_t* peaks, const uint16_t* hits,
                      bool sweeping, bool logging, bool tx_busy,
                      const char* status_msg, bool status_err) {
        active_idx_ = active_idx;
        for (size_t i = 0; i < kBands; ++i) {
            peaks_[i] = peaks[i];
            hits_[i] = hits[i];
        }
        sweeping_ = sweeping;
        logging_ = logging;
        tx_busy_ = tx_busy;
        status_msg_ = status_msg;
        status_err_ = status_err;
        set_dirty();
    }

   private:
    static constexpr size_t kBands = 14;
    size_t active_idx_{6};
    int32_t peaks_[kBands]{};
    uint16_t hits_[kBands]{};
    bool sweeping_{false};
    bool logging_{false};
    bool tx_busy_{false};
    const char* status_msg_{"RX READY // SELECT BAND OR SWEEP"};
    bool status_err_{false};
};

class IotOpsView : public ui::View {
   public:
    explicit IotOpsView(ui::NavigationView& nav);
    ~IotOpsView();

    void focus() override;
    std::string title() const override { return "IoT Ops"; }

   private:
    static constexpr size_t kNumBands = 14;

    ui::NavigationView& nav_;
    size_t band_idx_{6};  // Default 433.920 MHz Universal Smart Home
    int32_t peaks_[kNumBands]{};
    uint16_t hits_[kNumBands]{};
    int32_t last_db_{-90};
    bool sweeping_{false};
    bool logging_{false};
    bool tx_busy_{false};
    uint16_t sweep_ticks_{0};
    uint8_t ctrl_ch_{0};  // 0=A, 1=B, 2=C, 3=D
    std::string status_str_{"RX READY // 14 US IoT BANDS"};
    bool status_err_{false};
    ook_file_data ook_data_{};

    // Row 0 (y=0..16): Band selector + Frequency + RSSI
    ui::OptionsField field_band{{0, 0}, 15, {}};
    ui::LNAGainField field_lna{{124, 0}};
    ui::VGAGainField field_vga{{158, 0}};
    ui::RSSI rssi{{192, 0, 48, 16}};

    // Row 1 (y=18..36): Frequency readout + Ctrl Channel + Sweep/Log
    ui::RxFrequencyField field_freq{{0, 18}, nav_};
    ui::OptionsField field_ch{
        {104, 18},
        5,
        {
            {"CH:A", 0},
            {"CH:B", 1},
            {"CH:C", 2},
            {"CH:D", 3},
        }};
    ui::Button btn_sweep{{152, 18, 44, 18}, "SWP"};
    ui::Button btn_log{{198, 18, 42, 18}, "LOG"};

    // Row 2 (y=40..64): Authorized OOK Smart-Device Control Deck
    ui::Button btn_tx_on{{0, 40, 76, 24}, "OOK ON"};
    ui::Button btn_tx_off{{80, 40, 76, 24}, "OOK OFF"};
    ui::Button btn_reset{{160, 40, 80, 24}, "CLR HIT"};

    // Main 14-Band Smart-Device Activity Matrix & Protocol HUD (y=68..302)
    IotMatrixWidget matrix{{0, 68, 240, 234}};

    MessageHandlerRegistration msg_stats{
        Message::ID::ChannelStatistics,
        [this](const Message* const p) {
            const auto msg = *reinterpret_cast<const ChannelStatisticsMessage*>(p);
            on_stats(msg.statistics);
        }};

    MessageHandlerRegistration msg_txprog{
        Message::ID::TXProgress,
        [this](const Message* const p) {
            const auto msg = *reinterpret_cast<const TXProgressMessage*>(p);
            if (msg.done) {
                finish_tx_return_rx();
            }
        }};

    MessageHandlerRegistration msg_tick{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            on_frame_tick();
        }};

    void start_rx_mode();
    void select_band(size_t idx);
    void fire_ook_control(bool turn_on);
    void finish_tx_return_rx();
    void log_detection(size_t idx, int32_t db);
    void on_stats(const ChannelStatistics& stats);
    void on_frame_tick();
    void refresh_hud();
};

}  // namespace ui::external_app::iot_ops

#endif /* __UI_IOT_OPS_HPP__ */
