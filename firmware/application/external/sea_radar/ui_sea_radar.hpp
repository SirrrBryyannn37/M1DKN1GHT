/*
 * ARMED-GHOST-v9 SeaRadar - Live 2D Maritime AIS Ship Radar Header
 */
#ifndef __UI_SEA_RADAR_HPP__
#define __UI_SEA_RADAR_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_receiver.hpp"
#include "ui_geomap.hpp"
#include "ui_navigation.hpp"
#include "ais_packet.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::sea_radar {

static constexpr size_t MAX_VESSELS = 16;

struct VesselTrack {
    bool used{false};
    uint32_t mmsi{0};
    char name[14]{};
    bool has_pos{false};
    float lat{0.0f};
    float lon{0.0f};
    uint16_t sog_x10{0};
    uint16_t heading{511};
    uint8_t nav_status{15};
    uint16_t hits{0};
    uint16_t age{0};

    std::string label() const;
};

class NauticalRadarCanvas : public ui::Widget {
   public:
    explicit NauticalRadarCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}

    NauticalRadarCanvas(const NauticalRadarCanvas&) = delete;
    NauticalRadarCanvas& operator=(const NauticalRadarCanvas&) = delete;

    void paint(ui::Painter& painter) override;

    void set_state(const std::array<VesselTrack, MAX_VESSELS>* vessels,
                   size_t selected,
                   uint16_t range_nm,
                   uint16_t sweep_idx,
                   float home_lat,
                   float home_lon,
                   const char* ch_tag);

   private:
    const std::array<VesselTrack, MAX_VESSELS>* vessels_{nullptr};
    size_t selected_{0};
    uint16_t range_nm_{30};
    uint16_t sweep_idx_{0};
    float home_lat_{40.00f};
    float home_lon_{-74.05f};
    const char* ch_tag_{"88B"};
};

class SeaRadarView : public ui::View {
   public:
    explicit SeaRadarView(ui::NavigationView& nav);
    ~SeaRadarView();

    SeaRadarView(const SeaRadarView&) = delete;
    SeaRadarView& operator=(const SeaRadarView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;

    std::string title() const override { return "SeaRadar AIS"; }

   private:
    VesselTrack* find_or_alloc(uint32_t mmsi);
    void on_packet(const ais::Packet& packet);
    void on_gps(const GPSPosDataMessage* msg);
    void on_tick_second();
    void on_frame_sync();
    void cycle_range();
    void cycle_channel();
    void select_next(int32_t delta);
    void open_map();
    void update_text();

    ui::NavigationView& nav_;
    RxRadioState radio_state_{162025000, 1750000, 2457600};
    app_settings::SettingsManager settings_{"rx_sea_radar", app_settings::Mode::RX};

    std::array<VesselTrack, MAX_VESSELS> vessels_{};
    size_t selected_{0};
    uint8_t range_idx_{2};  // 5, 15, 30, 60 NM
    uint8_t ch_mode_{0};    // 0:Auto 87B/88B, 1:87B, 2:88B
    bool on_87b_{false};
    uint8_t hop_sec_{0};
    uint16_t sweep_idx_{0};
    uint8_t sweep_div_{0};
    float home_lat_{40.00f};
    float home_lon_{-74.05f};
    bool has_gps_{false};
    bool auto_centered_{false};
    uint16_t total_rx_{0};

    GeoMapView* geomap_{nullptr};
    SignalToken sig_tick_{};

    // Row 0 (y=0..15)
    ui::Labels lbl_top{{{0, 0}, "LNA:   VGA:   AMP:", ui::Theme::getInstance()->fg_light->foreground}};
    ui::LNAGainField field_lna{{32, 0}};
    ui::VGAGainField field_vga{{88, 0}};
    ui::RFAmpField field_amp{{144, 0}};
    ui::RSSI rssi{{162, 4, 54, 8}};
    ui::AudioVolumeField field_vol{{222, 0}};

    // 2D Maritime Radar Scope (y=18..211 -> 232 x 194)
    NauticalRadarCanvas scope{{4, 18, 232, 194}};

    // Vessel Telemetry Card (y=214..262)
    ui::Text txt_ship{{4, 214, 232, 16}, "AIS MARINE: SCANNING 87B/88B"};
    ui::Text txt_nav{{4, 230, 232, 16}, "SOG:--.-kt HDG:--- STAT:--"};
    ui::Text txt_stat{{4, 246, 232, 16}, "SHIPS:00 | POS:00 | RNG:30NM"};

    // Bottom Control Deck (y=266..300)
    ui::Button btn_rng{{2, 266, 54, 34}, "30NM"};
    ui::Button btn_ch{{60, 266, 56, 34}, "AUTO"};
    ui::Button btn_next{{120, 266, 56, 34}, "NEXT"};
    ui::Button btn_map{{180, 266, 58, 34}, "MAP"};

    MessageHandlerRegistration msg_ais_{
        Message::ID::AISPacket,
        [this](Message* const p) {
            const auto msg = static_cast<const AISPacketMessage*>(p);
            const ais::Packet pkt{msg->packet};
            if (pkt.is_valid()) this->on_packet(pkt);
        }};

    MessageHandlerRegistration msg_gps_{
        Message::ID::GPSPosData,
        [this](Message* const p) {
            this->on_gps(static_cast<const GPSPosDataMessage*>(p));
        }};

    MessageHandlerRegistration msg_frame_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            this->on_frame_sync();
        }};
};

}  // namespace ui::external_app::sea_radar

#endif
