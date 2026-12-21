/*
 * ARMED-GHOST-v9 RfSentry - Unattended RF Tripwire & Burst Timeline Logger Header
 */
#ifndef __UI_RF_SENTRY_HPP__
#define __UI_RF_SENTRY_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_receiver.hpp"
#include "ui_freq_field.hpp"
#include "ui_navigation.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "log_file.hpp"
#include "rtc_time.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::rf_sentry {

static constexpr size_t TRACE_PTS = 114;

class SentryCanvas : public ui::Widget {
   public:
    using Widget::Widget;
    void set_state(const std::array<uint8_t, TRACE_PTS>* trace,
                   const std::array<uint8_t, TRACE_PTS>* triggers,
                   uint8_t floor_db,
                   uint8_t thresh_db,
                   uint8_t live_db,
                   uint8_t peak_db,
                   bool armed,
                   bool tripped,
                   uint32_t event_cnt);
    void paint(ui::Painter& painter) override;

   private:
    const std::array<uint8_t, TRACE_PTS>* trace_{nullptr};
    const std::array<uint8_t, TRACE_PTS>* triggers_{nullptr};
    uint8_t floor_db_{18};
    uint8_t thresh_db_{28};
    uint8_t live_db_{0};
    uint8_t peak_db_{0};
    bool armed_{true};
    bool tripped_{false};
    uint32_t event_cnt_{0};
};

class RfSentryView : public ui::View {
   public:
    explicit RfSentryView(ui::NavigationView& nav);
    ~RfSentryView();

    RfSentryView(const RfSentryView&) = delete;
    RfSentryView& operator=(const RfSentryView&) = delete;

    void focus() override;
    std::string title() const override { return "RF Sentry"; }

   private:
    void apply_preset(size_t idx);
    void calibrate_floor();
    void handoff_geiger();
    void on_rssi_stats(const RSSIStatistics& stats);

    ui::NavigationView& nav_;
    RxRadioState radio_state_{433920000, 1750000, 4000000, ReceiverModel::Mode::Capture};
    app_settings::SettingsManager settings_{"rx_rf_sentry", app_settings::Mode::RX};
    LogFile log_file_{};

    std::array<uint8_t, TRACE_PTS> trace_{};
    std::array<uint8_t, TRACE_PTS> triggers_{};
    uint8_t floor_db_{18};
    uint8_t margin_db_{10};
    uint8_t live_db_{0};
    uint8_t peak_db_{0};
    bool armed_{true};
    bool tripped_{false};
    bool beep_{true};
    uint32_t events_{0};
    uint8_t div_{0};

    // Row 0
    ui::RxFrequencyField field_frequency{{0, 0}, nav_};
    ui::LNAGainField field_lna{{92, 0}};
    ui::VGAGainField field_vga{{118, 0}};
    ui::RFAmpField field_amp{{144, 0}};
    ui::Text lbl_m{{162, 0, 26, 16}, "+dB"};
    ui::NumberField field_margin{{190, 0}, 2, {4, 30}, 2, ' '};

    // Row 1
    ui::OptionsField field_preset{
        {0, 16},
        15,
        {
            {"315.0M SubGHz  ", 0},
            {"433.92M ISM    ", 1},
            {"836.0M Cell UL ", 2},
            {"880.0M 2G Cell ", 3},
            {"915.0M US LoRa ", 4},
            {"1280M Video    ", 5},
            {"1575.4M GPS L1 ", 6},
            {"2437M WiFi/BT  ", 7},
            {"5800M FPV/Cam  ", 8},
        }};
    ui::Text txt_ev{{130, 16, 110, 16}, "EVENTS: 0"};

    // 2D Scrolling Tripwire Timeline Canvas (y=34..221 -> 240 x 188)
    SentryCanvas canvas{{0, 34, 240, 188}};

    // Status line (y=224..245)
    ui::Text txt_status{{2, 226, 236, 16}, "ARMED: WATCHING FOR RF BURSTS"};

    // Bottom Control Deck (y=252..294)
    ui::Button btn_arm{{2, 252, 50, 40}, "ARMED"};
    ui::Button btn_calib{{54, 252, 48, 40}, "FLOOR"};
    ui::Button btn_hunt{{104, 252, 46, 40}, "HUNT"};
    ui::Button btn_beep{{152, 252, 44, 40}, "BEEP"};
    ui::Button btn_clr{{198, 252, 40, 40}, "CLR"};

    MessageHandlerRegistration msg_rssi_{
        Message::ID::RSSIStatistics,
        [this](const Message* const p) {
            const auto msg = static_cast<const RSSIStatisticsMessage*>(p);
            this->on_rssi_stats(msg->statistics);
        }};
};

}  // namespace ui::external_app::rf_sentry

#endif
