/*
 * M1DKN1GHT Threat Sweep - 1-Tap Automated Hotel / Airbnb / Car Counter-Surveillance Sweep Header
 */
#ifndef __UI_THREAT_SWEEP_HPP__
#define __UI_THREAT_SWEEP_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "receiver_model.hpp"
#include "message.hpp"

#include <cstdint>
#include <string>

namespace ui::external_app::threat_sweep {

enum class SweepStage : uint8_t {
    IDLE = 0,
    STAGE1_TRACKERS = 1,  // BLE AirTag / Tile / SmartTag / FindMy close proximity
    STAGE2_WIFI_CAM = 2,  // 2.4G Ch 1/6/11 continuous streaming camera check
    STAGE3_RF_BUGS = 3,   // 315 / 433.92 / 915 / 1200 MHz covert transmitter sweep
    DONE = 4,
};

struct SeenMac {
    uint8_t mac[6]{};
    int16_t best_rssi{-120};
    float lat{0.0f};
    float lon{0.0f};
    bool has_gps{false};
};

struct SweepReport {
    SweepStage stage{SweepStage::IDLE};
    uint8_t progress_pct{0};
    uint8_t risk_score{0};  // 0..100
    uint8_t trackers_close{0};
    uint8_t trackers_any{0};
    uint8_t wifi_cam_flags{0};
    uint8_t wifi_peak_pct{0};
    uint8_t wifi_hot_ch{1};
    uint8_t rf_bug_flags{0};
    uint8_t rf_peak_pct{0};
    uint16_t rf_hot_mhz{433};
    float gps_lat{0.0f};
    float gps_lon{0.0f};
    bool gps_live{false};
    bool gps_home{false};
    const char* status_msg{"TAP [START] FOR 20s ROOM/CAR SWEEP"};
    bool saved_ok{false};
};

class SweepDashboardWidget : public ui::Widget {
   public:
    explicit SweepDashboardWidget(ui::Rect r) : ui::Widget{r} {}
    SweepDashboardWidget(const SweepDashboardWidget&) = delete;
    SweepDashboardWidget& operator=(const SweepDashboardWidget&) = delete;

    void set_report(const SweepReport& rep) {
        rep_ = rep;
        set_dirty();
    }
    void paint(ui::Painter& painter) override;

   private:
    SweepReport rep_{};
};

class ThreatSweepView : public ui::View {
   public:
    explicit ThreatSweepView(ui::NavigationView& nav);
    ~ThreatSweepView();

    ThreatSweepView(const ThreatSweepView&) = delete;
    ThreatSweepView& operator=(const ThreatSweepView&) = delete;

    void focus() override;
    std::string title() const override { return "Threat Sweep"; }

   private:
    ui::NavigationView& nav_;
    SweepReport rep_{};
    uint16_t stage_ticks_{0};
    uint8_t sub_idx_{0};
    uint8_t cam_high_cnt_{0};
    uint8_t cam_samples_{0};
    uint8_t bug_high_cnt_{0};
    uint8_t bug_samples_{0};
    uint8_t settle_{0};
    SeenMac seen_macs_[8]{};
    uint8_t seen_cnt_{0};
    float my_lat_{0.0f};
    float my_lon_{0.0f};
    bool has_live_gps_{false};
    bool has_home_gps_{false};

    SweepDashboardWidget dash{{0, 0, 240, 256}};
    ui::Button btn_start{{4, 260, 114, 38}, "START SWEEP"};
    ui::Button btn_save{{122, 260, 114, 38}, "SAVE REPORT"};

    MessageHandlerRegistration msg_ble_{
        Message::ID::BlePacket,
        [this](Message* const p) {
            const auto msg = static_cast<const BLEPacketMessage*>(p);
            if (msg && msg->packet) on_ble(msg->packet);
        }};

    MessageHandlerRegistration msg_rssi_{
        Message::ID::RSSIStatistics,
        [this](const Message* const p) {
            const auto msg = static_cast<const RSSIStatisticsMessage*>(p);
            on_rssi(msg->statistics);
        }};

    MessageHandlerRegistration msg_tick_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            on_tick();
        }};

    MessageHandlerRegistration msg_gps_{
        Message::ID::GPSPosData,
        [this](const Message* const p) {
            on_gps(static_cast<const GPSPosDataMessage*>(p));
        }};

    void begin_sweep();
    void stop_radio();
    void enter_stage1_ble();
    void enter_stage2_wifi();
    void enter_stage3_bugs();
    void finish_sweep();
    void save_report();
    void on_ble(const BlePacketData* pkt);
    void on_rssi(const RSSIStatistics& st);
    void on_gps(const GPSPosDataMessage* msg);
    void on_tick();
};

}  // namespace ui::external_app::threat_sweep

#endif
