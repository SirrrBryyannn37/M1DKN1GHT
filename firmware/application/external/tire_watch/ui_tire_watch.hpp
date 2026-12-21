/*
 * ARMED-GHOST-v9 TireWatch - Live 2D Vehicle & TPMS Arrival Radar Header
 */
#ifndef __UI_TIRE_WATCH_HPP__
#define __UI_TIRE_WATCH_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_receiver.hpp"
#include "ui_navigation.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "tpms_packet.hpp"
#include "log_file.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::tire_watch {

static constexpr size_t MAX_SENSORS = 12;

struct TireSensor {
    bool used{false};
    uint32_t id{0};
    tpms::Reading::Type type{tpms::Reading::Type::None};
    int32_t psi{-1};
    int32_t temp_f{-999};
    uint16_t hits{0};
    uint16_t age{0};
    uint8_t flash{0};
};

class CarChassisCanvas : public ui::Widget {
   public:
    explicit CarChassisCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}

    CarChassisCanvas(const CarChassisCanvas&) = delete;
    CarChassisCanvas& operator=(const CarChassisCanvas&) = delete;

    void paint(ui::Painter& painter) override;

    void set_data(const std::array<TireSensor, MAX_SENSORS>* sensors, size_t selected, const char* band_tag);

   private:
    const std::array<TireSensor, MAX_SENSORS>* sensors_{nullptr};
    size_t selected_{0};
    const char* band_tag_{"315M"};
};

class TireWatchView : public ui::View {
   public:
    explicit TireWatchView(ui::NavigationView& nav);
    ~TireWatchView();

    TireWatchView(const TireWatchView&) = delete;
    TireWatchView& operator=(const TireWatchView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;

    std::string title() const override { return "TireWatch TPMS"; }

   private:
    const char* current_band_tag() const;
    void on_packet(const tpms::Packet& packet);
    void on_tick_second();
    void cycle_band();
    void select_next(int32_t delta);
    void clear_sensors();
    void update_text();

    ui::NavigationView& nav_;
    RxRadioState radio_state_{315000000, 1750000, 2457600};
    app_settings::SettingsManager settings_{"rx_tire_watch", app_settings::Mode::RX};

    std::array<TireSensor, MAX_SENSORS> sensors_{};
    size_t selected_{0};
    uint8_t band_mode_{0};  // 0:Auto 315/433.92, 1:314.9, 2:315.0, 3:433.92
    uint8_t hop_sec_{0};
    bool cur_433_{false};
    uint16_t total_rx_{0};
    LogFile log_file_{};
    SignalToken sig_tick_{};

    // Row 0 (y=0..15): Gains, RSSI, Volume
    ui::Labels lbl_top{{{0, 0}, "LNA:   VGA:   AMP:", ui::Theme::getInstance()->fg_light->foreground}};
    ui::LNAGainField field_lna{{32, 0}};
    ui::VGAGainField field_vga{{88, 0}};
    ui::RFAmpField field_amp{{144, 0}};
    ui::RSSI rssi{{162, 4, 54, 8}};
    ui::AudioVolumeField field_vol{{222, 0}};

    // 2D Top-Down Vehicle Chassis + 4 Live Tire Telemetry Cards (y=18..196 -> 232 x 178)
    CarChassisCanvas chassis{{4, 18, 232, 178}};

    // Selected Sensor & Arrival Log Strip (y=200..256)
    ui::Text txt_sel1{{4, 200, 232, 16}, "TPMS WATCH: AWAITING VEHICLE"};
    ui::Text txt_sel2{{4, 218, 232, 16}, "ID:-------- PSI:-- TEMP:--"};
    ui::Text txt_stat{{4, 236, 232, 16}, "SENSORS:00 | RX:0000 | LOG:ON"};

    // Bottom Control Deck (y=260..298)
    ui::Button btn_band{{4, 260, 78, 38}, "AUTO 315"};
    ui::Button btn_next{{86, 260, 74, 38}, "NEXT ID"};
    ui::Button btn_clear{{164, 260, 72, 38}, "CLEAR"};

    MessageHandlerRegistration msg_tpms_{
        Message::ID::TPMSPacket,
        [this](Message* const p) {
            const auto msg = static_cast<const TPMSPacketMessage*>(p);
            const tpms::Packet pkt{msg->packet, msg->signal_type};
            this->on_packet(pkt);
        }};
};

}  // namespace ui::external_app::tire_watch

#endif
