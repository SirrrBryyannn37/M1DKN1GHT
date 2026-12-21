/*
 * M1DKN1GHT BLE Lab - Interactive BLE Advertising RX + Lab Beacon / Clone-Self TXRX Header
 */
#ifndef __UI_BLE_LAB_HPP__
#define __UI_BLE_LAB_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "receiver_model.hpp"
#include "transmitter_model.hpp"
#include "rtc_time.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <cstddef>
#include <string>

namespace ui::external_app::ble_lab {

static constexpr size_t MAX_LAB_BLE = 12;

struct BleLabDev {
    bool used{false};
    uint8_t mac[6]{};
    int16_t rssi{-95};
    int16_t best_rssi{-120};
    uint16_t hits{0};
    uint8_t ch{37};
    uint8_t raw_len{0};
    uint8_t raw_ad[31]{};
    float best_lat{0.0f};
    float best_lon{0.0f};
    bool has_gps{false};
    char tag[9]{};
    char name[13]{};
};

enum class BeaconProfile : uint8_t {
    CLONE_SEL = 0,  // Re-broadcast exact MAC + captured raw AD of selected lab device
    HORNET_01 = 1,  // Custom named lab beacon "M1DKN1GHT-01"
    IBEACON = 2,    // Standard Apple iBeacon test frame
    EDDYSTONE = 3,  // Eddystone-URL "https://hornet.lab"
    TAG_TEST = 4,   // Synthetic lab tracker-pattern test beacon (C0:FF:EE:12:34:56)
};

class BleLabCanvas : public ui::Widget {
   public:
    explicit BleLabCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}
    BleLabCanvas(const BleLabCanvas&) = delete;
    BleLabCanvas& operator=(const BleLabCanvas&) = delete;

    void paint(ui::Painter& painter) override;

    void set_state(const std::array<BleLabDev, MAX_LAB_BLE>* devs, size_t dev_cnt, size_t sel,
                   BeaconProfile prof, bool tx_live, bool armed, uint8_t cur_ch, uint8_t ch_mode,
                   uint32_t rx_pkts, uint32_t tx_pkts, const char* tx_mac, const char* tx_adv,
                   const char* status_msg, bool status_err) {
        devs_ = devs;
        dev_cnt_ = dev_cnt;
        sel_ = sel;
        prof_ = prof;
        tx_live_ = tx_live;
        armed_ = armed;
        cur_ch_ = cur_ch;
        ch_mode_ = ch_mode;
        rx_pkts_ = rx_pkts;
        tx_pkts_ = tx_pkts;
        tx_mac_ = tx_mac;
        tx_adv_ = tx_adv;
        status_msg_ = status_msg;
        status_err_ = status_err;
        set_dirty();
    }

   private:
    const std::array<BleLabDev, MAX_LAB_BLE>* devs_{nullptr};
    size_t dev_cnt_{0};
    size_t sel_{0};
    BeaconProfile prof_{BeaconProfile::HORNET_01};
    bool tx_live_{false};
    bool armed_{false};
    uint8_t cur_ch_{37};
    uint8_t ch_mode_{0};
    uint32_t rx_pkts_{0};
    uint32_t tx_pkts_{0};
    const char* tx_mac_{"DEADBEEF1337"};
    const char* tx_adv_{""};
    const char* status_msg_{"RX CH 37/38/39 -> TAP PROF / TX"};
    bool status_err_{false};
};

class BleLabView : public ui::View {
   public:
    explicit BleLabView(ui::NavigationView& nav);
    ~BleLabView();
    BleLabView(const BleLabView&) = delete;
    BleLabView& operator=(const BleLabView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "NL BLE Lab"; }

   private:
    static uint64_t ch_to_freq(uint8_t ch);
    void stop_all_radio();
    void enter_rx_mode();
    void enter_tx_mode();
    void build_tx_payload();
    void send_next_tx_pkt();
    void on_ble_packet(const BlePacketData* pkt);
    void on_gps(const GPSPosDataMessage* msg);
    void log_mac_gps(const BleLabDev& d);
    void on_tick_second();
    void cycle_profile();
    void cycle_ch_mode();
    void refresh_hud();

    ui::NavigationView& nav_;
    std::array<BleLabDev, MAX_LAB_BLE> devs_{};
    size_t dev_cnt_{0};
    size_t sel_{0};
    BeaconProfile prof_{BeaconProfile::HORNET_01};
    bool tx_live_{false};
    bool has_live_gps_{false};
    bool has_home_gps_{false};
    float my_lat_{0.0f};
    float my_lon_{0.0f};
    uint8_t ch_mode_{0};  // 0=AUTO 37/38/39, 1=37, 2=38, 3=39
    uint8_t cur_ch_{37};
    uint32_t rx_pkts_{0};
    uint32_t tx_pkts_{0};
    char tx_mac_[13]{"DEADBEEF1337"};
    char tx_adv_[64]{};
    const char* status_msg_{"RX CH 37/38/39 -> SELECT OR TX"};
    bool status_err_{false};
    SignalToken sig_tick_{};

    BleLabCanvas hud{{0, 0, 240, 256}};

    // Bottom 5-button deck (y=260..298)
    ui::Button btn_prof{{2, 260, 56, 38}, "P:HRNT"};
    ui::Button btn_tx{{60, 260, 56, 38}, "TX!"};
    ui::Button btn_ch{{118, 260, 44, 38}, "C:AU"};
    ui::Button btn_next{{164, 260, 38, 38}, "NXT"};
    ui::Button btn_clr{{204, 260, 34, 38}, "CLR"};

    MessageHandlerRegistration msg_ble_{
        Message::ID::BlePacket,
        [this](Message* const p) {
            const auto msg = static_cast<const BLEPacketMessage*>(p);
            if (msg && msg->packet) this->on_ble_packet(msg->packet);
        }};

    MessageHandlerRegistration msg_tx_done_{
        Message::ID::TXProgress,
        [this](const Message* const p) {
            const auto msg = *reinterpret_cast<const TXProgressMessage*>(p);
            if (msg.done && this->tx_live_) {
                this->send_next_tx_pkt();
            }
        }};

    MessageHandlerRegistration msg_gps_{
        Message::ID::GPSPosData,
        [this](const Message* const p) {
            this->on_gps(static_cast<const GPSPosDataMessage*>(p));
        }};
};

}  // namespace ui::external_app::ble_lab

#endif
