/*
 * ARMED-GHOST-v9 WardriveHud - Emitter Fingerprinting & Activity Sparkline HUD Header
 */
#ifndef __UI_WARDRIVE_HUD_HPP__
#define __UI_WARDRIVE_HUD_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_receiver.hpp"
#include "ui_navigation.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "rtc_time.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::wardrive_hud {

static constexpr size_t MAX_EMITTERS = 18;
static constexpr size_t HIST_BINS = 56;

struct Emitter {
    bool used{false};
    uint8_t mac[6]{};
    uint8_t vendor_id{0};
    uint8_t ch{37};
    int16_t rssi{-95};
    uint16_t hits{0};
    uint16_t age_s{0};
    char name[12]{};
};

class WardriveCanvas : public ui::Widget {
   public:
    using Widget::Widget;
    void set_data(const std::array<Emitter, MAX_EMITTERS>* list,
                  const std::array<uint8_t, HIST_BINS>* hist,
                  size_t scroll,
                  uint8_t ch,
                  uint32_t total_pkts);
    void paint(ui::Painter& painter) override;

   private:
    const std::array<Emitter, MAX_EMITTERS>* list_{nullptr};
    const std::array<uint8_t, HIST_BINS>* hist_{nullptr};
    size_t scroll_{0};
    uint8_t ch_{37};
    uint32_t total_pkts_{0};
};

class WardriveHudView : public ui::View {
   public:
    explicit WardriveHudView(ui::NavigationView& nav);
    ~WardriveHudView();

    WardriveHudView(const WardriveHudView&) = delete;
    WardriveHudView& operator=(const WardriveHudView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "Wardrive HUD"; }

   private:
    void on_ble_packet(const BlePacketData* pkt);
    void on_tick_second();
    void export_csv();
    void refresh_hud();

    ui::NavigationView& nav_;
    RxRadioState radio_state_{2402000000u, 4000000, 4000000, ReceiverModel::Mode::WidebandFMAudio};
    app_settings::SettingsManager settings_{"rx_wardrive_hud", app_settings::Mode::RX};

    std::array<Emitter, MAX_EMITTERS> emitters_{};
    std::array<uint8_t, HIST_BINS> hist_{};
    size_t scroll_{0};
    uint8_t ch_idx_{0};
    uint8_t cur_ch_{37};
    uint16_t sec_pkts_{0};
    uint32_t total_pkts_{0};
    uint32_t unique_cnt_{0};
    SignalToken sig_tick_{};

    // Row 0
    ui::Text txt_hdr{{0, 0, 128, 16}, "WARDRIVE: CH37"};
    ui::LNAGainField field_lna{{130, 0}};
    ui::VGAGainField field_vga{{156, 0}};
    ui::RFAmpField field_amp{{182, 0}};
    ui::Text txt_uniq{{198, 0, 42, 16}, "U:00"};

    // 2D Sparkline + Color-Coded Emitter Roster Canvas (y=18..221 -> 240 x 204)
    WardriveCanvas canvas{{0, 18, 240, 204}};

    // Status line (y=224..247)
    ui::Text txt_status{{2, 226, 236, 16}, "ROTARY: SCROLL | CSV /LOGS/"};

    // Bottom Control Deck (y=252..294)
    ui::Button btn_csv{{2, 252, 86, 40}, "EXPORT CSV"};
    ui::Button btn_next{{92, 252, 74, 40}, "SCROLL"};
    ui::Button btn_clr{{170, 252, 68, 40}, "CLEAR"};

    MessageHandlerRegistration msg_ble_{
        Message::ID::BlePacket,
        [this](Message* const p) {
            const auto msg = static_cast<const BLEPacketMessage*>(p);
            if (msg && msg->packet) this->on_ble_packet(msg->packet);
        }};
};

}  // namespace ui::external_app::wardrive_hud

#endif
