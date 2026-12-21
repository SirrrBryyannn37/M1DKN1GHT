/*
 * ARMED-GHOST-v9 WifiAudit - 2.4/5 GHz Wi-Fi Channel & Interferer Spectrum Matrix Header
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

struct WifiChState {
    uint16_t ch_num;
    int64_t freq_hz;
    uint8_t live_db;
    uint8_t peak_db;
    uint8_t util_pct;
};

class WifiMatrixCanvas : public ui::Widget {
   public:
    using Widget::Widget;
    void set_data(const std::array<WifiChState, MAX_CH>* chs, size_t count, size_t active, bool band_5g, size_t busiest);
    void paint(ui::Painter& painter) override;

   private:
    const std::array<WifiChState, MAX_CH>* chs_{nullptr};
    size_t count_{14};
    size_t active_{0};
    bool band_5g_{false};
    size_t busiest_{0};
};

class WifiAuditView : public ui::View {
   public:
    explicit WifiAuditView(ui::NavigationView& nav);
    ~WifiAuditView();

    WifiAuditView(const WifiAuditView&) = delete;
    WifiAuditView& operator=(const WifiAuditView&) = delete;

    void focus() override;
    std::string title() const override { return "WiFi RF Audit"; }

   private:
    void load_band(bool five_ghz);
    void tune_channel(size_t idx);
    void on_rssi_stats(const RSSIStatistics& stats);

    ui::NavigationView& nav_;
    RxRadioState radio_state_{2412000000u, 15000000, 20000000, ReceiverModel::Mode::Capture};
    app_settings::SettingsManager settings_{"rx_wifi_audit", app_settings::Mode::RX};

    std::array<WifiChState, MAX_CH> chs_{};
    size_t ch_count_{14};
    size_t cur_idx_{0};
    bool band_5g_{false};
    bool hold_ch_{false};
    uint8_t settle_frames_{0};
    uint16_t acc_{0};
    uint8_t samples_{0};

    // Row 0
    ui::Text txt_band{{0, 0, 128, 16}, "2.4G CH 1-14"};
    ui::LNAGainField field_lna{{130, 0}};
    ui::VGAGainField field_vga{{156, 0}};
    ui::RFAmpField field_amp{{182, 0}};
    ui::Text txt_best{{200, 0, 40, 16}, "C01"};

    // 2D Channel Spectrum Bar Matrix (y=18..221 -> 240 x 204)
    WifiMatrixCanvas canvas{{0, 18, 240, 204}};

    // Status line (y=226..245)
    ui::Text txt_status{{2, 226, 236, 16}, "PAIR PANDA MT7612U ON BUSY CH"};

    // Bottom Control Deck (y=252..294)
    ui::Button btn_band{{2, 252, 74, 40}, "2.4G/5G"};
    ui::Button btn_hold{{80, 252, 74, 40}, "SWEEP"};
    ui::Button btn_clr{{158, 252, 80, 40}, "CLR PK"};

    MessageHandlerRegistration msg_rssi_{
        Message::ID::RSSIStatistics,
        [this](const Message* const p) {
            const auto msg = static_cast<const RSSIStatisticsMessage*>(p);
            this->on_rssi_stats(msg->statistics);
        }};
};

}  // namespace ui::external_app::wifi_audit

#endif
