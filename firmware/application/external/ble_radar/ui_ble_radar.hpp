/*
 * ARMED-GHOST-v9 BleRadar - 2D BLE/AirTag Proximity Radar & Beacon Header
 */
#ifndef __UI_BLE_RADAR_HPP__
#define __UI_BLE_RADAR_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_receiver.hpp"
#include "ui_navigation.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "receiver_model.hpp"
#include "transmitter_model.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::ble_radar {

static constexpr size_t MAX_BLE_DEV = 16;

enum class BleVendor : uint8_t {
    OTHER = 0,
    AIRTAG = 1,
    APPLE = 2,
    SAMSUNG = 3,
    GOOGLE = 4,
    MSFT = 5,
    TILE = 6,
};

struct BleDevice {
    bool used{false};
    uint8_t mac[6]{};
    int16_t rssi{-95};
    uint16_t hits{0};
    uint16_t age{0};
    uint8_t channel{37};
    uint8_t angle_slot{0};  // 0..35 deterministic MAC slot
    BleVendor vendor{BleVendor::OTHER};
    char name[14]{};

    std::string mac_str() const;
    const char* vendor_tag() const;
};

class BleScopeCanvas : public ui::Widget {
   public:
    explicit BleScopeCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}

    BleScopeCanvas(const BleScopeCanvas&) = delete;
    BleScopeCanvas& operator=(const BleScopeCanvas&) = delete;

    void paint(ui::Painter& painter) override;

    void set_state(const std::array<BleDevice, MAX_BLE_DEV>* devs,
                   size_t selected,
                   uint16_t sweep_idx,
                   bool tx_beacon,
                   uint8_t active_ch);

   private:
    const std::array<BleDevice, MAX_BLE_DEV>* devs_{nullptr};
    size_t selected_{0};
    uint16_t sweep_idx_{0};
    bool tx_beacon_{false};
    uint8_t active_ch_{37};
};

class BleRadarView : public ui::View {
   public:
    explicit BleRadarView(ui::NavigationView& nav);
    ~BleRadarView();

    BleRadarView(const BleRadarView&) = delete;
    BleRadarView& operator=(const BleRadarView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;

    std::string title() const override { return "BleRadar 2.4G"; }

   private:
    static uint64_t ch_to_freq(uint8_t ch);
    void enter_rx_mode();
    void enter_beacon_tx_mode();
    void stop_all_radio();
    void send_next_beacon();
    void on_ble_packet(const BlePacketData* pkt);
    void on_frame_sync();
    void on_tick_second();
    void select_next(int32_t delta);
    void cycle_channel_mode();
    void clear_devices();
    void update_readouts();

    ui::NavigationView& nav_;
    RxRadioState radio_state_{2402000000, 4000000, 4000000, ReceiverModel::Mode::WidebandFMAudio};
    app_settings::SettingsManager settings_{"rx_ble_radar", app_settings::Mode::RX};

    std::array<BleDevice, MAX_BLE_DEV> devices_{};
    size_t selected_{0};
    uint16_t sweep_idx_{0};
    uint8_t sweep_div_{0};
    uint8_t ch_mode_{0};  // 0:Auto 37/38/39, 1:37, 2:38, 3:39
    uint8_t cur_ch_{37};
    uint8_t hop_div_{0};
    bool tx_beacon_{false};
    uint8_t tx_block_hold_s_{0};
    uint32_t tx_pkts_{0};
    uint32_t rx_pkts_{0};
    char tx_mac_[13]{"DEADBEEF1337"};
    char tx_adv_[64]{};

    SignalToken sig_tick_second_{};

    // Row 0 (y=0..15): LNA, VGA, AMP, Channel badge, RSSI
    ui::Labels lbl_top{{{0, 0}, "LNA:   VGA:   AMP:", ui::Theme::getInstance()->fg_light->foreground}};
    ui::LNAGainField field_lna{{32, 0}};
    ui::VGAGainField field_vga{{88, 0}};
    ui::RFAmpField field_amp{{144, 0}};
    ui::RSSI rssi{{162, 4, 44, 8}};
    ui::Text txt_ch{{208, 0, 32, 16}, "AUTO"};

    // 2D Concentric Proximity Radar Scope (y=18..209 -> 232 x 192)
    BleScopeCanvas scope{{4, 18, 232, 192}};

    // Selected Device Telemetry Strip (y=212..260)
    ui::Text txt_sel1{{4, 212, 232, 16}, "SCANNING BLE CH 37/38/39..."};
    ui::Text txt_sel2{{4, 228, 232, 16}, "MAC: --:--:--:--:--:-- | -- dB"};
    ui::Text txt_stat{{4, 244, 232, 16}, "DEV:00 | TAG:00 | RX:0000"};

    // Bottom Control Deck (y=264..300)
    ui::Button btn_ch{{2, 264, 54, 36}, "CH:AU"};
    ui::Button btn_next{{60, 264, 56, 36}, "NEXT"};
    ui::Button btn_beacon{{120, 264, 68, 36}, "BEACON"};
    ui::Button btn_clear{{192, 264, 46, 36}, "CLR"};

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
            if (msg.done && this->tx_beacon_) {
                this->send_next_beacon();
            }
        }};

    MessageHandlerRegistration msg_frame_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            this->on_frame_sync();
        }};
};

}  // namespace ui::external_app::ble_radar

#endif
