/*
 * HORNET-1 WiFi Ops - 38-Ch 2.4/5G Thermal Waterfall, Hidden Cam/AP Compass & Jammer Event Log Header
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
    WFALL = 0,  // True scrolling 28-row thermal waterfall + Top-3 Busy / Cleanest table
    HUNT = 1,   // Hidden Wi-Fi Camera / Rogue AP radar reticle + duty-cycle classifier + waveform
    GUARD = 2,  // Live scrolling 8-row Jammer / Deauth Flood event log table
    COUNT = 3
};

struct WifiChState {
    uint16_t ch_num;
    int64_t freq_hz;
    uint8_t live_db;
    uint8_t peak_db;
    uint8_t floor_db;
    uint16_t jam_hits;
};

struct JamEvent {
    bool used{false};
    uint16_t seq{0};
    uint16_t ch_num{0};
    uint16_t freq_mhz{0};
    uint8_t rssi{0};
    uint8_t delta{0};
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
    WifiMode mode_{WifiMode::WFALL};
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
    std::string title() const override { return "WiFi Ops"; }

   private:
    void load_band(uint8_t band_id);
    void tune_channel(size_t idx);
    void set_mode(WifiMode m);
    void record_jam_event(uint16_t ch, int64_t freq_hz, uint8_t rssi, uint8_t delta);
    void on_rssi_stats(const RSSIStatistics& stats);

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
    uint8_t band_id_{0};  // 0=2.4G (14ch), 1=5G-L (12ch), 2=5G-H (12ch)
    WifiMode mode_{WifiMode::WFALL};
    bool hold_ch_{false};
    bool logging_{false};
    bool jam_alert_{false};
    uint32_t total_jams_{0};
    uint8_t settle_frames_{0};
    uint16_t acc_{0};
    uint8_t samples_{0};

    // Row 0 (y=0..16)
    ui::Text txt_band{{0, 0, 126, 16}, "2.4G CH 1-14"};
    ui::LNAGainField field_lna{{128, 0}};
    ui::VGAGainField field_vga{{154, 0}};
    ui::RFAmpField field_amp{{180, 0}};
    ui::Text txt_best{{198, 0, 42, 16}, "C01"};

    // Multi-View Tactical Canvas (y=18..221 -> 240 x 204)
    WifiMatrixCanvas canvas{{0, 18, 240, 204}};

    // Status line (y=226..245)
    ui::Text txt_status{{2, 226, 236, 16}, "WHEEL:STEP CH | [WFAL]:HUNT/GUARD"};

    // Bottom 5-Button Tactical Deck (y=252..294)
    ui::Button btn_band{{2, 252, 46, 40}, "2.4G"};
    ui::Button btn_mode{{50, 252, 46, 40}, "WFAL"};
    ui::Button btn_hold{{98, 252, 46, 40}, "SWP"};
    ui::Button btn_log{{146, 252, 44, 40}, "LOG"};
    ui::Button btn_clr{{192, 252, 46, 40}, "CLR"};

    MessageHandlerRegistration msg_rssi_{
        Message::ID::RSSIStatistics,
        [this](const Message* const p) {
            const auto msg = static_cast<const RSSIStatisticsMessage*>(p);
            this->on_rssi_stats(msg->statistics);
        }};
};

}  // namespace ui::external_app::wifi_audit

#endif
