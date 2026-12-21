/*
 * ARMED-GHOST-v9 OpsecGuard - 6-Band RF TSCM & BLE Tail-Guard Header
 */
#ifndef __UI_OPSEC_GUARD_HPP__
#define __UI_OPSEC_GUARD_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_receiver.hpp"
#include "ui_navigation.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "log_file.hpp"
#include "rtc_time.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::opsec_guard {

static constexpr size_t NUM_BANDS = 6;
static constexpr size_t MAX_TAILS = 10;

struct BandState {
    const char* name;
    int64_t freq_hz;
    int16_t live_db;
    int16_t base_db;
    int16_t peak_db;
    bool alert;
};

struct TailEntry {
    bool used{false};
    uint8_t mac[6]{};
    uint8_t tag_kind{0};  // 0=BLE, 1=AirTag/FindMy, 2=Tile, 3=SmartTag
    int16_t rssi{-95};
    int16_t peak_rssi{-95};
    uint16_t dwell_s{0};
    uint16_t hits{0};
    uint16_t age_s{0};
    float peak_lat{0.0f};
    float peak_lon{0.0f};
    bool has_gps{false};
};

class ThreatCanvas : public ui::Widget {
   public:
    using Widget::Widget;
    void set_rf_state(const std::array<BandState, NUM_BANDS>* bands, size_t cur_band, bool calibrated, uint8_t threat_lvl);
    void set_ble_state(const std::array<TailEntry, MAX_TAILS>* tails, uint8_t ch, uint8_t threat_lvl);
    void paint(ui::Painter& painter) override;

   private:
    bool ble_mode_{false};
    const std::array<BandState, NUM_BANDS>* bands_{nullptr};
    const std::array<TailEntry, MAX_TAILS>* tails_{nullptr};
    size_t cur_band_{0};
    uint8_t ble_ch_{37};
    bool calibrated_{false};
    uint8_t threat_lvl_{0};  // 0=CLEAR, 1=ELEVATED, 2=ALERT
};

class OpsecGuardView : public ui::View {
   public:
    explicit OpsecGuardView(ui::NavigationView& nav);
    ~OpsecGuardView();

    OpsecGuardView(const OpsecGuardView&) = delete;
    OpsecGuardView& operator=(const OpsecGuardView&) = delete;

    void focus() override;
    std::string title() const override { return "OpsecGuard"; }

   private:
    void enter_rf_mode();
    void enter_ble_mode();
    void stop_radio();
    void tune_band(size_t idx);
    void calibrate_floor();
    void on_rssi_stats(const RSSIStatistics& stats);
    void on_ble_packet(const BlePacketData* pkt);
    void on_gps(const GPSPosDataMessage* msg);
    void log_gps_csv(const char* kind, const char* id, int16_t rssi, uint16_t dwell_s, float lat, float lon, bool has_gps);
    void on_tick_second();
    void update_banner();

    ui::NavigationView& nav_;
    RxRadioState radio_state_{433920000, 2500000, 4000000, ReceiverModel::Mode::Capture};
    app_settings::SettingsManager settings_{"util_opsec_guard", app_settings::Mode::RX};
    LogFile log_file_{};

    bool ble_mode_{false};
    bool calibrated_{false};
    bool mute_{false};
    bool has_live_gps_{false};
    bool has_home_gps_{false};
    float my_lat_{0.0f};
    float my_lon_{0.0f};
    uint8_t my_sats_{0};
    size_t cur_band_{0};
    uint8_t ble_ch_{37};
    uint8_t threat_lvl_{0};
    uint32_t alerts_{0};
    uint8_t dwell_ticks_{0};
    uint8_t settle_frames_{0};
    int16_t band_acc_{0};
    uint8_t band_cnt_{0};

    std::array<BandState, NUM_BANDS> bands_{};
    std::array<TailEntry, MAX_TAILS> tails_{};
    SignalToken sig_tick_{};

    // Row 0 (y=0..15)
    ui::Text txt_hdr{{0, 0, 128, 16}, "OPSEC: 6-BAND"};
    ui::LNAGainField field_lna{{130, 0}};
    ui::VGAGainField field_vga{{156, 0}};
    ui::RFAmpField field_amp{{182, 0}};
    ui::Text txt_lvl{{200, 0, 40, 16}, "SAFE"};

    // Main 2D Threat Matrix / BLE Tail-Guard Canvas (y=18..209 -> 240 x 192)
    ThreatCanvas canvas{{0, 18, 240, 192}};

    // Status lines (y=212..247)
    ui::Text txt_stat1{{2, 212, 236, 16}, "SWEEPING 315M..5.8G TSCM"};
    ui::Text txt_stat2{{2, 228, 236, 16}, "TAP CALIB TO LOCK ROOM FLOOR"};

    // Bottom Control Deck (y=252..294)
    ui::Button btn_mode{{2, 252, 66, 40}, "BLE/RF"};
    ui::Button btn_calib{{72, 252, 62, 40}, "CALIB"};
    ui::Button btn_mute{{138, 252, 50, 40}, "BEEP"};
    ui::Button btn_clear{{192, 252, 46, 40}, "CLR"};

    MessageHandlerRegistration msg_rssi_{
        Message::ID::RSSIStatistics,
        [this](const Message* const p) {
            if (!this->ble_mode_) {
                const auto msg = static_cast<const RSSIStatisticsMessage*>(p);
                this->on_rssi_stats(msg->statistics);
            }
        }};

    MessageHandlerRegistration msg_ble_pkt_{
        Message::ID::BlePacket,
        [this](Message* const p) {
            if (this->ble_mode_) {
                const auto msg = static_cast<const BLEPacketMessage*>(p);
                if (msg && msg->packet) this->on_ble_packet(msg->packet);
            }
        }};

    MessageHandlerRegistration msg_gps_{
        Message::ID::GPSPosData,
        [this](const Message* const p) {
            this->on_gps(static_cast<const GPSPosDataMessage*>(p));
        }};
};

}  // namespace ui::external_app::opsec_guard

#endif
