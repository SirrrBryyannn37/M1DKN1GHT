/*
 * M1DKN1GHT EmgComms - 2-Way Emergency Voice PTT & Off-Grid APRS Text Header
 */
#ifndef __UI_EMG_COMMS_HPP__
#define __UI_EMG_COMMS_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "ui_receiver.hpp"
#include "ui_rssi.hpp"
#include "receiver_model.hpp"
#include "transmitter_model.hpp"
#include "aprs_packet.hpp"
#include "message.hpp"

#include <cstdint>
#include <cstddef>
#include <string>

namespace ui::external_app::emg_comms {

struct VoiceCh {
    const char* name;
    int64_t freq_hz;
    bool is_am;
};

class CommsHudWidget : public ui::Widget {
   public:
    explicit CommsHudWidget(ui::Rect parent_rect) : ui::Widget{parent_rect} {}
    CommsHudWidget(const CommsHudWidget&) = delete;
    CommsHudWidget& operator=(const CommsHudWidget&) = delete;

    void paint(ui::Painter& painter) override;

    void set_state(bool text_mode, bool tx_live, bool has_gps, float lat, float lon,
                   int32_t db, const char* ch_name, const char* msg_tpl,
                   const char* status, bool status_err,
                   const std::string inbox[4], uint16_t rx_cnt, uint16_t tx_cnt) {
        text_mode_ = text_mode;
        tx_live_ = tx_live;
        has_gps_ = has_gps;
        lat_ = lat;
        lon_ = lon;
        db_ = db;
        ch_name_ = ch_name;
        msg_tpl_ = msg_tpl;
        status_ = status;
        status_err_ = status_err;
        for (size_t i = 0; i < 4; ++i) inbox_[i] = inbox[i];
        rx_cnt_ = rx_cnt;
        tx_cnt_ = tx_cnt;
        set_dirty();
    }

   private:
    bool text_mode_{false};
    bool tx_live_{false};
    bool has_gps_{false};
    float lat_{0.0f};
    float lon_{0.0f};
    int32_t db_{-90};
    const char* ch_name_{""};
    const char* msg_tpl_{""};
    const char* status_{"STANDBY"};
    bool status_err_{false};
    std::string inbox_[4]{};
    uint16_t rx_cnt_{0};
    uint16_t tx_cnt_{0};
};

class EmgCommsView : public ui::View {
   public:
    explicit EmgCommsView(ui::NavigationView& nav);
    ~EmgCommsView();
    EmgCommsView(const EmgCommsView&) = delete;
    EmgCommsView& operator=(const EmgCommsView&) = delete;

    void focus() override;
    std::string title() const override { return "EmgComms"; }

   private:
    static constexpr size_t kNumVoice = 7;
    static constexpr size_t kNumMsgs = 6;

    ui::NavigationView& nav_;
    bool text_mode_{false};   // false = 2-Way Voice PTT, true = 2-Way APRS Text
    bool tx_live_{false};
    size_t ch_idx_{0};
    size_t msg_idx_{0};
    int32_t last_db_{-90};
    bool has_gps_{false};
    float my_lat_{0.0f};
    float my_lon_{0.0f};
    uint16_t rx_cnt_{0};
    uint16_t tx_cnt_{0};
    std::string inbox_[4]{};
    std::string status_str_{"RX VOICE READY // PTT WHEN ARMED"};
    bool status_err_{false};

    // Row 0 (y=0..16): Mode selector + LNA/VGA + VOL + RSSI
    ui::OptionsField field_mode{
        {0, 0},
        10,
        {
            {"VOICE CALL", 0},
            {"TEXT APRS ", 1},
        }};
    ui::LNAGainField field_lna{{86, 0}};
    ui::VGAGainField field_vga{{120, 0}};
    ui::AudioVolumeField field_vol{{154, 0}};
    ui::RSSI rssi{{198, 0, 42, 16}};

    // Row 1 (y=18..36): Channel / Message Selector
    ui::OptionsField field_ch{{0, 20}, 28, {}};

    // Row 2 (y=40..64): Primary 2-Way Controls
    ui::Button btn_ptt{{0, 40, 86, 24}, "PTT CALL"};
    ui::Button btn_msg_next{{90, 40, 74, 24}, "MSG >"};
    ui::Button btn_send{{168, 40, 72, 24}, "SEND TX"};

    // Main Tactical Comms Display & Live Inbox (y=68..302)
    CommsHudWidget hud{{0, 68, 240, 234}};

    MessageHandlerRegistration msg_stats{
        Message::ID::ChannelStatistics,
        [this](const Message* const p) {
            const auto msg = *reinterpret_cast<const ChannelStatisticsMessage*>(p);
            last_db_ = msg.statistics.max_db;
            refresh_hud();
        }};

    MessageHandlerRegistration msg_gps{
        Message::ID::GPSPosData,
        [this](const Message* const p) {
            const auto msg = *reinterpret_cast<const GPSPosDataMessage*>(p);
            my_lat_ = msg.lat;
            my_lon_ = msg.lon;
            has_gps_ = true;
            refresh_hud();
        }};

    MessageHandlerRegistration msg_aprs{
        Message::ID::APRSPacket,
        [this](const Message* const p) {
            const auto msg = *reinterpret_cast<const APRSPacketMessage*>(p);
            on_aprs_packet(msg.packet);
        }};

    MessageHandlerRegistration msg_txprog{
        Message::ID::TXProgress,
        [this](const Message* const p) {
            const auto msg = *reinterpret_cast<const TXProgressMessage*>(p);
            if (msg.done && text_mode_ && tx_live_) {
                finish_aprs_tx();
            }
        }};

    void enter_voice_rx();
    void toggle_voice_ptt();
    void enter_aprs_rx();
    void send_aprs_emergency_msg();
    void finish_aprs_tx();
    void push_inbox(const std::string& line);
    void log_msg(const std::string& dir, const std::string& body);
    void on_aprs_packet(aprs::APRSPacket pkt);
    void refresh_hud();
};

}  // namespace ui::external_app::emg_comms

#endif /* __UI_EMG_COMMS_HPP__ */
