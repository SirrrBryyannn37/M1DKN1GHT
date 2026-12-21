/*
 * M1DKN1GHT WiFi Ops - Easy Hidden Cam/AP Finder, 38-Ch Scanner, Jammer Alarm & Built-In Help Header
 */
#ifndef __UI_WIFI_AUDIT_HPP__
#define __UI_WIFI_AUDIT_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_receiver.hpp"
#include "ui_navigation.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::wifi_audit {

static constexpr size_t MAX_CH = 14;
static constexpr size_t WF_ROWS = 28;
static constexpr size_t TRACE_LEN = 46;
static constexpr size_t MAX_EVENTS = 8;

enum class WifiMode : uint8_t {
    FIND = 0,   // DEFAULT: Easy 0-100% Hidden Cam / Rogue Router Finder with Geiger Beep
    SCAN = 1,   // 38-Ch Thermal Heat-Map + Strongest / Best Free Channel
    ALARM = 2,  // Live Jammer / Deauth Flood Watchdog Log
    HELP = 3,   // Built-In On-Screen Instructions
    COUNT = 4
};

struct WifiChState {
    uint16_t ch_num;
    int64_t freq_hz;
    uint8_t live_db;
    uint8_t peak_db;
    uint8_t floor_db;
    uint16_t jam_hits;
    float peak_lat{0.0f};
    float peak_lon{0.0f};
    bool has_gps{false};
};

struct JamEvent {
    bool used{false};
    uint16_t seq{0};
    uint16_t ch_num{0};
    uint16_t freq_mhz{0};
    uint8_t rssi{0};
    uint8_t delta{0};
    float lat{0.0f};
    float lon{0.0f};
    bool has_gps{false};
};

class WifiMatrixCanvas : public ui::Widget {
   public:
    using Widget::Widget;
    void set_data(const std::array<WifiChState, MAX_CH>* chs, size_t count, size_t active,
                  uint8_t band_id, WifiMode mode, size_t busiest, size_t cleanest,
                  const std::array<std::array<uint8_t, MAX_CH>, WF_ROWS>* wfall, size_t wf_head,
                  const std::array<uint8_t, TRACE_LEN>* trace, size_t trace_head,
                  uint8_t duty_pct, const std::array<JamEvent, MAX_EVENTS>* events, size_t ev_cnt,
                  bool jam_alert, uint32_t total_jams, bool logging);
    void paint(ui::Painter& painter) override;

   private:
    const std::array<WifiChState, MAX_CH>* chs_{nullptr};
    const std::array<std::array<uint8_t, MAX_CH>, WF_ROWS>* wfall_{nullptr};
    const std::array<uint8_t, TRACE_LEN>* trace_{nullptr};
    const std::array<JamEvent, MAX_EVENTS>* events_{nullptr};
    size_t count_{14};
    size_t active_{0};
    uint8_t band_id_{0};
    WifiMode mode_{WifiMode::FIND};
    size_t busiest_{0};
    size_t cleanest_{0};
    size_t wf_head_{0};
    size_t trace_head_{0};
    uint8_t duty_pct_{0};
    size_t ev_cnt_{0};
    bool jam_alert_{false};
    uint32_t total_jams_{0};
    bool logging_{false};
};

class WifiAuditView : public ui::View {
   public:
    explicit WifiAuditView(ui::NavigationView& nav);
    ~WifiAuditView();

    WifiAuditView(const WifiAuditView&) = delete;
    WifiAuditView& operator=(const WifiAuditView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "Wi-Fi / Cams"; }

   private:
    void load_band(uint8_t band_id);
    void load_home_gps();
    void tune_channel(size_t idx);
    void set_mode(WifiMode m);
    void record_jam_event(uint16_t ch, int64_t freq_hz, uint8_t rssi, uint8_t delta);
    void log_ch_gps(const WifiChState& c);
    void on_rssi_stats(const RSSIStatistics& stats);
    void on_gps(const GPSPosDataMessage& msg);

    ui::NavigationView& nav_;
    RxRadioState radio_state_{2412000000u, 15000000, 20000000, ReceiverModel::Mode::Capture};
    app_settings::SettingsManager settings_{"rx_wifi_audit", app_settings::Mode::RX};

    std::array<WifiChState, MAX_CH> chs_{};
    std::array<std::array<uint8_t, MAX_CH>, WF_ROWS> wfall_{};
    size_t wf_head_{0};
    std::array<uint8_t, TRACE_LEN> trace_{};
    size_t trace_head_{0};
    std::array<JamEvent, MAX_EVENTS> events_{};
    size_t ev_cnt_{0};
    uint16_t ev_seq_{0};
    uint8_t duty_pct_{0};

    size_t ch_count_{14};
    size_t cur_idx_{0};
    uint8_t band_id_{0};
    WifiMode mode_{WifiMode::FIND};
    bool hold_ch_{true};
    bool logging_{false};
    bool jam_alert_{false};
    uint32_t total_jams_{0};
    uint8_t settle_frames_{0};
    uint16_t acc_{0};
    uint8_t samples_{0};
    float my_lat_{0.0f};
    float my_lon_{0.0f};
    bool has_live_gps_{false};
    bool has_home_gps_{false};

    // Row 0
    ui::Text txt_band{{0, 0, 126, 16}, "2.4G Ch 1-14"};
    ui::LNAGainField field_lna{{128, 0}};
    ui::VGAGainField field_vga{{154, 0}};
    ui::RFAmpField field_amp{{180, 0}};
    ui::Text txt_best{{198, 0, 42, 16}, "C01"};

    WifiMatrixCanvas canvas{{0, 18, 240, 204}};

    ui::Text txt_status{{2, 226, 236, 16}, "SPIN WHEEL: PICK CH | [FIND]:MODE"};

    ui::Button btn_band{{2, 252, 46, 40}, "2.4G"};
    ui::Button btn_mode{{50, 252, 46, 40}, "FIND"};
    ui::Button btn_hold{{98, 252, 46, 40}, "LOCK"};
    ui::Button btn_log{{146, 252, 44, 40}, "SAVE"};
    ui::Button btn_clr{{192, 252, 46, 40}, "CLR"};

    MessageHandlerRegistration msg_rssi_{
        Message::ID::RSSIStatistics,
        [this](const Message* const p) {
            const auto msg = static_cast<const RSSIStatisticsMessage*>(p);
            this->on_rssi_stats(msg->statistics);
        }};

    MessageHandlerRegistration msg_gps_{
        Message::ID::GPSPosData,
        [this](const Message* const p) {
            const auto msg = static_cast<const GPSPosDataMessage*>(p);
            this->on_gps(*msg);
        }};
};

}  // namespace ui::external_app::wifi_audit

#endif
