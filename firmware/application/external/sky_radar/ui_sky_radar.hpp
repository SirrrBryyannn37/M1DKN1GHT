/*
 * ARMED-GHOST-v8 SkyRadar — Live 2D Aviation Radar Scope Header
 */
#ifndef __UI_SKY_RADAR_HPP__
#define __UI_SKY_RADAR_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_receiver.hpp"
#include "ui_geomap.hpp"
#include "ui_navigation.hpp"
#include "adsb.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "receiver_model.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::sky_radar {

static constexpr size_t MAX_TRACKS = 16;

struct SkyTrack {
    bool used{false};
    uint32_t icao{0};
    uint16_t hits{0};
    uint16_t age{0};
    uint16_t squawk{0};
    uint32_t amp{0};
    char callsign[10]{};
    adsb::adsb_pos pos{false, false, 0.0f, 0.0f, 0};
    adsb::adsb_vel vel{false, adsb::SPD_GND, 0, 999, 0};
    adsb::ADSBFrame frame_even{};
    adsb::ADSBFrame frame_odd{};

    std::string label() const;
    int32_t ground_speed() const;
};

class SkyScopeCanvas : public ui::Widget {
   public:
    explicit SkyScopeCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}

    SkyScopeCanvas(const SkyScopeCanvas&) = delete;
    SkyScopeCanvas& operator=(const SkyScopeCanvas&) = delete;

    void paint(ui::Painter& painter) override;

    void set_state(const std::array<SkyTrack, MAX_TRACKS>* tracks,
                   size_t selected_idx,
                   uint16_t range_nm,
                   uint16_t sweep_idx,
                   float home_lat,
                   float home_lon);

   private:
    const std::array<SkyTrack, MAX_TRACKS>* tracks_{nullptr};
    size_t selected_idx_{0};
    uint16_t range_nm_{100};
    uint16_t sweep_idx_{0};
    float home_lat_{40.00f};
    float home_lon_{-74.20f};
};

class SkyRadarView : public ui::View {
   public:
    explicit SkyRadarView(ui::NavigationView& nav);
    ~SkyRadarView();

    SkyRadarView(const SkyRadarView&) = delete;
    SkyRadarView& operator=(const SkyRadarView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;

    std::string title() const override { return "SkyRadar ATC"; }

   private:
    SkyTrack* find_or_alloc_track(uint32_t icao);
    void on_frame(const ADSBFrameMessage* message);
    void on_gps(const GPSPosDataMessage* msg);
    void on_tick_second();
    void on_frame_sync();
    void select_next(int32_t delta);
    void cycle_range();
    void open_world_map();
    void clear_tracks();
    void update_telemetry_text();
    void push_map_markers();
    ui::Color alt_color(int32_t alt_ft) const;

    ui::NavigationView& nav_;
    RxRadioState radio_state_{
        1'090'000'000,
        2'500'000,
        2'000'000,
        ReceiverModel::Mode::SpectrumAnalysis};
    app_settings::SettingsManager settings_{
        "rx_sky_radar", app_settings::Mode::RX};

    std::array<SkyTrack, MAX_TRACKS> tracks_{};
    size_t selected_idx_{0};
    uint8_t range_idx_{2};  // 0:25, 1:50, 2:100, 3:200 NM
    uint16_t sweep_idx_{0};
    uint8_t sweep_div_{0};
    float home_lat_{40.00f};
    float home_lon_{-74.20f};
    bool has_gps_fix_{false};
    bool auto_centered_{false};
    uint16_t total_frames_{0};
    uint8_t map_refresh_ticks_{0};

    GeoMapView* geomap_view_{nullptr};
    SignalToken signal_token_tick_second_{};

    // Row 0 (y=0..15): Gain, RSSI, Activity dots, Volume
    ui::Labels labels_top{
        {{0, 0}, "LNA:   VGA:   AMP:", ui::Theme::getInstance()->fg_light->foreground}};
    ui::LNAGainField field_lna{{32, 0}};
    ui::VGAGainField field_vga{{88, 0}};
    ui::RFAmpField field_rf_amp{{144, 0}};
    ui::RSSI rssi{{162, 4, 48, 8}};
    ui::ActivityDot dot_rx{{214, 4, 3, 3}, ui::Theme::getInstance()->fg_yellow->foreground};
    ui::ActivityDot dot_ok{{214, 9, 3, 3}, ui::Theme::getInstance()->fg_green->foreground};
    ui::AudioVolumeField field_volume{{222, 0}};

    // 2D Circular Aviation Radar Scope (y=18..211 -> 232 x 194)
    SkyScopeCanvas scope{{4, 18, 232, 194}};

    // Target Telemetry Card (y=214..262)
    ui::Text txt_target{{4, 214, 232, 16}, "SCANNING 1090 MHz ADS-B..."};
    ui::Text txt_kinematics{{4, 230, 232, 16}, "ALT: --- | SPD: --- | HDG: ---"};
    ui::Text txt_summary{{4, 246, 232, 16}, "AC: 00 | POS: 00 | RNG: 100NM"};

    // Bottom Control Deck (y=266..300)
    ui::Button btn_range{{2, 266, 56, 34}, "100NM"};
    ui::Button btn_next{{62, 266, 62, 34}, "NEXT"};
    ui::Button btn_map{{128, 266, 62, 34}, "MAP"};
    ui::Button btn_clear{{194, 266, 44, 34}, "CLR"};

    MessageHandlerRegistration msg_adsb_{
        Message::ID::ADSBFrame,
        [this](Message* const p) {
            this->on_frame(static_cast<const ADSBFrameMessage*>(p));
        }};

    MessageHandlerRegistration msg_gps_{
        Message::ID::GPSPosData,
        [this](Message* const p) {
            this->on_gps(static_cast<const GPSPosDataMessage*>(p));
        }};

    MessageHandlerRegistration msg_frame_sync_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            this->on_frame_sync();
        }};
};

}  // namespace ui::external_app::sky_radar

#endif
