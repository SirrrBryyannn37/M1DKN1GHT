/*
 * GH0STD34D GPS Live - Live Moving Own-GPS Map, Breadcrumb Trail & RF APRS Target Tracker Header
 */
#ifndef __UI_GPS_LIVE_HPP__
#define __UI_GPS_LIVE_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "ui_geomap.hpp"
#include "radio_state.hpp"
#include "receiver_model.hpp"
#include "baseband_api.hpp"
#include "message.hpp"
#include "aprs_packet.hpp"
#include "file.hpp"
#include "rtc_time.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::gps_live {

enum class GpsTrackMode : uint8_t {
    OWN_ONLY = 0,
    APRS_US = 1,   // 144.390 MHz North America APRS GPS trackers
    APRS_EU = 2,   // 144.800 MHz Europe APRS GPS trackers
    APRS_ISS = 3,  // 145.825 MHz ISS Digipeater GPS
    COUNT = 4,
};

struct TrailPoint {
    bool valid{false};
    float lat{0.0f};
    float lon{0.0f};
};

struct TargetEntry {
    bool used{false};
    float lat{0.0f};
    float lon{0.0f};
    uint16_t hits{0};
    uint16_t bearing{0};
    char callsign[12]{};
};

class GpsLiveView : public ui::View {
   public:
    explicit GpsLiveView(ui::NavigationView& nav);
    ~GpsLiveView();

    GpsLiveView(const GpsLiveView&) = delete;
    GpsLiveView& operator=(const GpsLiveView&) = delete;

    void focus() override;
    std::string title() const override { return "GPS Live"; }

   private:
    static constexpr size_t MAX_TRAIL = 12;
    static constexpr size_t MAX_TARGETS = 10;

    void on_gps(const GPSPosDataMessage* msg);
    void on_orientation(const OrientationDataMessage* msg);
    void on_aprs_packet(const APRSPacketMessage* msg);

    void set_mode(GpsTrackMode mode);
    void start_rf_aprs(int64_t freq_hz);
    void stop_rf_aprs();
    void rebuild_map_markers();
    void update_hud();
    void log_track_point(float lat, float lon, int32_t alt, int32_t spd, uint8_t sats);

    static float approx_dist_meters(float lat1, float lon1, float lat2, float lon2);
    static uint16_t approx_bearing_deg(float lat1, float lon1, float lat2, float lon2);
    static const char* compass_dir(uint16_t deg);
    static bool parse_aprs_latlon(const std::string& info, float& out_lat, float& out_lon);

    ui::NavigationView& nav_;
    RxRadioState radio_state_{
        144390000,
        1750000,
        3072000};

    GpsTrackMode mode_{GpsTrackMode::APRS_US};
    bool rf_running_{false};
    bool follow_me_{true};
    bool logging_{false};
    bool has_my_fix_{false};
    bool has_compass_{false};

    float my_lat_{39.9537f};
    float my_lon_{-74.1979f};
    uint8_t city_idx_{0};
    int32_t my_alt_{0};
    int32_t my_spd_kmh_{0};
    uint8_t my_sats_{0};
    uint16_t my_heading_{0};
    uint32_t fix_count_{0};
    uint32_t total_dist_m_{0};

    std::array<TrailPoint, MAX_TRAIL> trail_{};
    size_t trail_head_{0};
    size_t trail_count_{0};
    float last_trail_lat_{0.0f};
    float last_trail_lon_{0.0f};

    std::array<TargetEntry, MAX_TARGETS> targets_{};
    size_t target_count_{0};
    int8_t focus_target_{-1};
    uint32_t aprs_rx_count_{0};

    // Row 0 (y=0..15): Fix badge, Sats, Speed, Heading, RF Mode
    ui::Text txt_fix{{0, 0, 50, 16}, "NO GPS"};
    ui::Text txt_sats{{52, 0, 36, 16}, "S:--"};
    ui::Text txt_spd{{90, 0, 44, 16}, "0mph"};
    ui::Text txt_hdg{{136, 0, 34, 16}, "---"};
    ui::Text txt_mode{{174, 0, 66, 16}, "144.39"};

    // Row 1 (y=16..31): Own live coordinates + alt
    ui::Text txt_coords{{0, 16, 240, 16}, "Plug USB/I2C GPS for own dot"};

    // Row 2 (y=32..47): Tracked RF GPS target distance/bearing OR trail status
    ui::Text txt_target{{0, 32, 240, 16}, "TRK: Listening 144.390 APRS"};

    // Interactive Live Moving Map (y=48..259 -> 240x212)
    ui::GeoMap geomap{{0, 48, 240, 212}};

    // Bottom Control Deck (y=262..300 -> 5 buttons)
    ui::Button btn_mode{{2, 262, 46, 38}, "US"};
    ui::Button btn_follow{{50, 262, 46, 38}, "Z+"};
    ui::Button btn_center{{98, 262, 46, 38}, "Z-"};
    ui::Button btn_log{{146, 262, 46, 38}, "CITY"};
    ui::Button btn_clear{{194, 262, 44, 38}, "CLR"};

    MessageHandlerRegistration msg_gps_{
        Message::ID::GPSPosData,
        [this](Message* const p) {
            this->on_gps(static_cast<const GPSPosDataMessage*>(p));
        }};

    MessageHandlerRegistration msg_orientation_{
        Message::ID::OrientationData,
        [this](Message* const p) {
            this->on_orientation(static_cast<const OrientationDataMessage*>(p));
        }};

    MessageHandlerRegistration msg_aprs_{
        Message::ID::APRSPacket,
        [this](Message* const p) {
            this->on_aprs_packet(static_cast<const APRSPacketMessage*>(p));
        }};
};

}  // namespace ui::external_app::gps_live

#endif
