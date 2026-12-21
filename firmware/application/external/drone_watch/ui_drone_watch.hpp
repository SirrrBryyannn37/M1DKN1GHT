/*
 * M1DKN1GHT Drone Watch v1.8.1 - FAA Remote ID (BLE 0xFFFA) + Multi-Band Drone Link Detector
 * Upgrades: Calibrated BLE -dBm RSSI, GPS-stamped /LOGS/DRONE_WATCH.CSV, M1DKN1GHT Cobalt Blue UI,
 * and zero-crash 1-tap [HUNT] handoff directly into RF Geiger!
 */
#ifndef __UI_DRONE_WATCH_HPP__
#define __UI_DRONE_WATCH_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "receiver_model.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::drone_watch {

struct RemoteIdHit {
    bool used{false};
    uint8_t mac[6]{};
    char uas_id[17]{};
    int16_t rssi{-90};
    uint16_t hits{0};
};

class DroneCanvasWidget : public ui::Widget {
   public:
    explicit DroneCanvasWidget(ui::Rect r) : ui::Widget{r} {}
    DroneCanvasWidget(const DroneCanvasWidget&) = delete;
    DroneCanvasWidget& operator=(const DroneCanvasWidget&) = delete;

    void set_state(bool rid_mode, const std::array<RemoteIdHit, 6>* rid, size_t rid_cnt,
                   uint8_t p915, uint8_t p24, uint8_t p58, uint32_t rx_ble,
                   bool alert, bool logging, bool has_gps, const char* msg) {
        rid_mode_ = rid_mode;
        rid_ = rid;
        rid_cnt_ = rid_cnt;
        p915_ = p915;
        p24_ = p24;
        p58_ = p58;
        rx_ble_ = rx_ble;
        alert_ = alert;
        logging_ = logging;
        has_gps_ = has_gps;
        msg_ = msg;
        set_dirty();
    }
    void paint(ui::Painter& painter) override;

   private:
    bool rid_mode_{true};
    const std::array<RemoteIdHit, 6>* rid_{nullptr};
    size_t rid_cnt_{0};
    uint8_t p915_{0};
    uint8_t p24_{0};
    uint8_t p58_{0};
    uint32_t rx_ble_{0};
    bool alert_{false};
    bool logging_{false};
    bool has_gps_{false};
    const char* msg_{"WATCHING FAA REMOTE ID + DRONE BANDS"};
};

class DroneWatchView : public ui::View {
   public:
    explicit DroneWatchView(ui::NavigationView& nav);
    ~DroneWatchView();

    DroneWatchView(const DroneWatchView&) = delete;
    DroneWatchView& operator=(const DroneWatchView&) = delete;

    void focus() override;
    std::string title() const override { return "Drone Watch"; }

   private:
    ui::NavigationView& nav_;
    bool rid_mode_{true};
    bool logging_{false};
    bool alert_{false};
    uint8_t ble_idx_{0};
    uint8_t rf_idx_{0};
    uint8_t settle_{0};
    uint16_t ticks_{0};
    uint8_t p915_{0}, p24_{0}, p58_{0};
    uint32_t rx_ble_{0};
    float my_lat_{0.0f};
    float my_lon_{0.0f};
    bool has_live_gps_{false};
    bool has_home_gps_{false};
    std::array<RemoteIdHit, 6> rid_{};
    size_t rid_cnt_{0};
    const char* msg_{"LISTENING FAA REMOTE ID (BLE 0xFFFA)"};

    DroneCanvasWidget canvas{{0, 0, 240, 256}};
    ui::Button btn_mode{{4, 260, 76, 38}, "REMOTE ID"};
    ui::Button btn_hunt{{84, 260, 56, 38}, "HUNT"};
    ui::Button btn_log{{144, 260, 48, 38}, "SAVE"};
    ui::Button btn_clr{{196, 260, 40, 38}, "CLR"};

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

    MessageHandlerRegistration msg_gps_{
        Message::ID::GPSPosData,
        [this](const Message* const p) {
            const auto msg = static_cast<const GPSPosDataMessage*>(p);
            if (msg) on_gps(*msg);
        }};

    MessageHandlerRegistration msg_tick_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            on_tick();
        }};

    void load_home_gps();
    void start_rid_mode();
    void start_rf_mode();
    void handoff_geiger();
    void on_ble(const BlePacketData* pkt);
    void on_rssi(const RSSIStatistics& st);
    void on_gps(const GPSPosDataMessage& msg);
    void on_tick();
    void refresh();
};

}  // namespace ui::external_app::drone_watch

#endif
