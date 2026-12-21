/*
 * M1DKN1GHT IoT Ops - Real Sub-GHz Protocol Decoder + BLE Smart/Tracker Scanner + OOK Replay Header
 */
#ifndef __UI_IOT_OPS_HPP__
#define __UI_IOT_OPS_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "ui_receiver.hpp"
#include "ui_freq_field.hpp"
#include "ui_rssi.hpp"
#include "receiver_model.hpp"
#include "ook_file.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <cstddef>
#include <string>

namespace ui::external_app::iot_ops {

static constexpr size_t MAX_SUBG_DEV = 16;
static constexpr size_t MAX_BLE_DEV = 16;

enum class IotMode : uint8_t {
    SUBGHZ = 0,  // Real M4 Sub-GHz protocol decoder (Princeton/KeeLoq/CAME/Linear/Chamberlain/etc.)
    BLE = 1,     // Real M4 BLE smart-home & AirTag/Tile/SmartTag/Lock decoder
};

struct SubgDevice {
    bool used{false};
    uint8_t proto_id{0};
    uint16_t bits{0};
    uint64_t code{0};
    int64_t freq_hz{433920000LL};
    uint16_t hits{0};
};

struct BleSmartDev {
    bool used{false};
    uint8_t mac[6]{};
    int16_t rssi{-90};
    uint16_t hits{0};
    char tag[10]{};   // e.g. AIRTAG, SMARTTAG, TILE, HUE, LOCK, WYZE, BLE
    char name[13]{};  // decoded BLE Complete Local Name if advertised
};

class IotDeviceTableWidget : public ui::Widget {
   public:
    explicit IotDeviceTableWidget(ui::Rect parent_rect) : ui::Widget{parent_rect} {}
    IotDeviceTableWidget(const IotDeviceTableWidget&) = delete;
    IotDeviceTableWidget& operator=(const IotDeviceTableWidget&) = delete;

    void paint(ui::Painter& painter) override;

    void set_state(IotMode mode,
                   const std::array<SubgDevice, MAX_SUBG_DEV>* subg, size_t subg_cnt,
                   const std::array<BleSmartDev, MAX_BLE_DEV>* ble, size_t ble_cnt,
                   size_t selected, bool hopping, bool tx_busy,
                   uint32_t rx_total, int64_t cur_freq, uint8_t ble_ch,
                   const char* status_msg, bool status_err) {
        mode_ = mode;
        subg_ = subg;
        subg_cnt_ = subg_cnt;
        ble_ = ble;
        ble_cnt_ = ble_cnt;
        selected_ = selected;
        hopping_ = hopping;
        tx_busy_ = tx_busy;
        rx_total_ = rx_total;
        cur_freq_ = cur_freq;
        ble_ch_ = ble_ch;
        status_msg_ = status_msg;
        status_err_ = status_err;
        set_dirty();
    }

    static const char* subg_proto_name(uint8_t id);

   private:
    IotMode mode_{IotMode::SUBGHZ};
    const std::array<SubgDevice, MAX_SUBG_DEV>* subg_{nullptr};
    size_t subg_cnt_{0};
    const std::array<BleSmartDev, MAX_BLE_DEV>* ble_{nullptr};
    size_t ble_cnt_{0};
    size_t selected_{0};
    bool hopping_{false};
    bool tx_busy_{false};
    uint32_t rx_total_{0};
    int64_t cur_freq_{433920000LL};
    uint8_t ble_ch_{37};
    const char* status_msg_{"LISTENING FOR LIVE SMART DEVICES"};
    bool status_err_{false};
};

class IotOpsView : public ui::View {
   public:
    explicit IotOpsView(ui::NavigationView& nav);
    ~IotOpsView();
    IotOpsView(const IotOpsView&) = delete;
    IotOpsView& operator=(const IotOpsView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "IoT Ops"; }

   private:
    static constexpr size_t kNumSubgBands = 8;

    ui::NavigationView& nav_;
    IotMode mode_{IotMode::SUBGHZ};
    size_t band_idx_{6};  // Default 433.920 MHz
    uint8_t ble_ch_idx_{0};
    size_t selected_{0};
    bool hopping_{false};
    bool tx_busy_{false};
    uint16_t hop_ticks_{0};
    uint32_t rx_total_{0};
    const char* status_str_{"PRESS ANY REMOTE OR TAP [AIRTAGS]"};
    bool status_err_{false};
    ook_file_data ook_data_{};

    std::array<SubgDevice, MAX_SUBG_DEV> subg_devs_{};
    size_t subg_cnt_{0};
    std::array<BleSmartDev, MAX_BLE_DEV> ble_devs_{};
    size_t ble_cnt_{0};

    // Row 0 (y=0..16): Band selector + Gains + RSSI
    ui::OptionsField field_band{{0, 0}, 14, {}};
    ui::LNAGainField field_lna{{118, 0}};
    ui::VGAGainField field_vga{{152, 0}};
    ui::RSSI rssi{{188, 0, 52, 16}};

    // Row 1 (y=18..36): Frequency + Mode (SUBG/BLE) + Hop
    ui::RxFrequencyField field_freq{{0, 18}, nav_};
    ui::Button btn_mode{{106, 18, 72, 18}, "REMOTES"};
    ui::Button btn_hop{{180, 18, 60, 18}, "AUTO"};

    // Row 2 (y=40..64): Action Deck (Replay Selected / Save .SUB / Next / Clear)
    ui::Button btn_replay{{0, 40, 68, 24}, "REPLAY"};
    ui::Button btn_save{{70, 40, 58, 24}, "SAVE"};
    ui::Button btn_next{{130, 40, 54, 24}, "NEXT"};
    ui::Button btn_clr{{186, 40, 54, 24}, "CLR"};

    // Main Decoded Smart-Device Table & Detail Inspector (y=68..302)
    IotDeviceTableWidget table{{0, 68, 240, 234}};

    MessageHandlerRegistration msg_subgd_{
        Message::ID::SubGhzDData,
        [this](const Message* const p) {
            on_subgd(static_cast<const SubGhzDDataMessage*>(p));
        }};

    MessageHandlerRegistration msg_ble_{
        Message::ID::BlePacket,
        [this](Message* const p) {
            const auto msg = static_cast<const BLEPacketMessage*>(p);
            if (msg && msg->packet) on_ble(msg->packet);
        }};

    MessageHandlerRegistration msg_txprog_{
        Message::ID::TXProgress,
        [this](const Message* const p) {
            const auto msg = *reinterpret_cast<const TXProgressMessage*>(p);
            if (msg.done) finish_tx_return_rx();
        }};

    MessageHandlerRegistration msg_tick_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            on_frame_tick();
        }};

    void start_subghz_rx();
    void start_ble_rx();
    void select_band(size_t idx);
    void replay_selected();
    void finish_tx_return_rx();
    void save_selected();
    void on_subgd(const SubGhzDDataMessage* msg);
    void on_ble(const BlePacketData* pkt);
    void on_frame_tick();
    void refresh_hud();
};

}  // namespace ui::external_app::iot_ops

#endif /* __UI_IOT_OPS_HPP__ */
