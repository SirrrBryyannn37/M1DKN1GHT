/*
 * M1DKN1GHT Wardrive HUD - Deep Passive BLE Inspector (Full MAC, Manufacturer/CID, Security/PDU, UUID, TX Pwr & CSV)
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
    uint16_t company_id{0xFFFF};
    uint16_t svc_uuid{0};
    uint8_t vendor_id{0};
    uint8_t pdu_type{0};
    uint8_t ad_flags{0};
    uint8_t sec_code{0};  // 0=OPEN-BCN, 1=PAIRABLE, 2=CONN-BND, 3=ENC-FMY, 4=ENC-CONT, 5=ACTIVE
    uint8_t ch{37};
    int8_t tx_pwr{-128};
    int16_t rssi{-95};
    int16_t best_rssi{-127};
    uint8_t gps_src{0};  // 0=none, 1=HOME, 2=LIVE
    float best_lat{0.0f};
    float best_lon{0.0f};
    uint16_t hits{0};
    uint16_t age_s{0};
    uint8_t raw_len{0};
    uint8_t raw_ad[8]{};
    char name[12]{};
};

class WardriveCanvas : public ui::Widget {
   public:
    explicit WardriveCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}
    WardriveCanvas(const WardriveCanvas&) = delete;
    WardriveCanvas& operator=(const WardriveCanvas&) = delete;

    void set_data(const std::array<Emitter, MAX_EMITTERS>* list,
                  const std::array<uint8_t, HIST_BINS>* hist,
                  size_t selected,
                  uint8_t ch,
                  uint32_t total_pkts);
    void paint(ui::Painter& painter) override;

   private:
    const std::array<Emitter, MAX_EMITTERS>* list_{nullptr};
    const std::array<uint8_t, HIST_BINS>* hist_{nullptr};
    size_t selected_{0};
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
    std::string title() const override { return "AirTag / BLE"; }

   private:
    void on_ble_packet(const BlePacketData* pkt);
    void on_gps(const GPSPosDataMessage* msg);
    void on_tick_second();
    void export_csv();
    void handoff_geiger();
    void refresh_hud();

    ui::NavigationView& nav_;
    RxRadioState radio_state_{2402000000u, 4000000, 4000000, ReceiverModel::Mode::WidebandFMAudio};
    app_settings::SettingsManager settings_{"rx_wardrive_hud", app_settings::Mode::RX};

    std::array<Emitter, MAX_EMITTERS> emitters_{};
    std::array<uint8_t, HIST_BINS> hist_{};
    size_t selected_{0};
    uint8_t ch_idx_{0};
    uint8_t cur_ch_{37};
    uint16_t sec_pkts_{0};
    uint32_t total_pkts_{0};
    uint32_t unique_cnt_{0};
    bool has_live_gps_{false};
    bool has_home_gps_{false};
    float my_lat_{0.0f};
    float my_lon_{0.0f};
    uint8_t my_sats_{0};
    SignalToken sig_tick_{};

    // Row 0
    ui::Text txt_hdr{{0, 0, 128, 16}, "WARDRIVE CH37"};
    ui::LNAGainField field_lna{{130, 0}};
    ui::VGAGainField field_vga{{156, 0}};
    ui::RFAmpField field_amp{{182, 0}};
    ui::Text txt_uniq{{198, 0, 42, 16}, "U:00"};

    // Sparkline + Selectable Roster + Deep Inspector Dossier (y=18..241 -> 240 x 224)
    WardriveCanvas canvas{{0, 18, 240, 224}};

    // Status line (y=244..259)
    ui::Text txt_status{{2, 244, 236, 16}, "Wheel=Inspect | CSV=/LOGS/"};

    // Bottom Control Deck (y=262..300)
    ui::Button btn_csv{{2, 262, 62, 38}, "SAVE"};
    ui::Button btn_hunt{{66, 262, 60, 38}, "HUNT"};
    ui::Button btn_next{{128, 262, 56, 38}, "NEXT"};
    ui::Button btn_clr{{186, 262, 52, 38}, "CLR"};

    MessageHandlerRegistration msg_ble_{
        Message::ID::BlePacket,
        [this](Message* const p) {
            const auto msg = static_cast<const BLEPacketMessage*>(p);
            if (msg && msg->packet) this->on_ble_packet(msg->packet);
        }};

    MessageHandlerRegistration msg_gps_{
        Message::ID::GPSPosData,
        [this](Message* const p) {
            this->on_gps(static_cast<const GPSPosDataMessage*>(p));
        }};
};

}  // namespace ui::external_app::wardrive_hud

#endif
