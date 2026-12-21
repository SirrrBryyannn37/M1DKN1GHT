/*
 * M1DKN1GHT Sensor Map - Passive Device Identifier & Live GPS Map Tracker Header
 */
#ifndef __UI_SENSOR_MAP_HPP__
#define __UI_SENSOR_MAP_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "ui_geomap.hpp"
#include "radio_state.hpp"
#include "receiver_model.hpp"
#include "baseband_api.hpp"
#include "message.hpp"
#include "tpms_packet.hpp"
#include "aprs_packet.hpp"
#include "file.hpp"
#include "rtc_time.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::sensor_map {

enum class ScanBand : uint8_t {
    BLE_24G = 0,
    TPMS_315 = 1,
    TPMS_433 = 2,
    APRS_144 = 3,
    COUNT = 4,
};

enum class SensorKind : uint8_t {
    BLE = 0,
    TPMS = 1,
    APRS = 2,
};

static constexpr size_t MAX_ITEMS = 18;

struct CapturedSensor {
    bool used{false};
    SensorKind kind{SensorKind::BLE};
    uint8_t flags{0};  // bit0=tracker/drone, bit1=following(>150m), bit2=has_gps
    uint8_t sig_pct{0};
    int8_t last_db{-90};
    int8_t best_db{-127};
    uint8_t gps_src{0};  // 0=none, 1=HOME, 2=LIVE/APRS
    uint16_t company_id{0xFFFF};
    uint16_t svc_uuid{0};
    uint8_t pdu_type{0};
    uint8_t ad_flags{0};
    uint8_t sec_code{0};
    int8_t tx_pwr{-128};
    uint8_t ble_ch{37};
    uint8_t raw_len{0};
    uint8_t raw_ad[8]{};
    uint16_t hits{0};
    uint16_t age_s{0};
    uint32_t moved_m{0};
    int16_t psi{-1};
    int16_t temp_f{-999};
    float first_lat{0.0f};
    float first_lon{0.0f};
    float last_lat{0.0f};
    float last_lon{0.0f};
    float best_lat{0.0f};
    float best_lon{0.0f};
    uint32_t key_hi{0};  // TPMS ID or upper MAC bytes
    uint32_t key_lo{0};  // lower MAC bytes or APRS hash
    char type_tag[8]{};  // Plain-English type: IPHONE, AIRTAG, FORD, DRONE!, etc.
    char label[12]{};    // Short ID/Name/Callsign
};

class SensorListCanvas : public ui::Widget {
   public:
    explicit SensorListCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}
    SensorListCanvas(const SensorListCanvas&) = delete;
    SensorListCanvas& operator=(const SensorListCanvas&) = delete;

    void paint(ui::Painter& painter) override;
    void set_data(const std::array<CapturedSensor, MAX_ITEMS>* items,
                  size_t selected,
                  size_t count,
                  ScanBand band,
                  bool has_gps,
                  uint8_t anim_pos = 0,
                  bool detail_mode = false);

   private:
    const std::array<CapturedSensor, MAX_ITEMS>* items_{nullptr};
    size_t selected_{0};
    size_t count_{0};
    ScanBand band_{ScanBand::BLE_24G};
    bool has_gps_{false};
    uint8_t anim_pos_{0};
    bool detail_mode_{false};
};

class SensorMapView : public ui::View {
   public:
    explicit SensorMapView(ui::NavigationView& nav);
    ~SensorMapView();

    SensorMapView(const SensorMapView&) = delete;
    SensorMapView& operator=(const SensorMapView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "Sensor Map"; }

   private:
    void set_band(ScanBand b);
    void stop_rf();
    void toggle_view();
    void on_tick_second();
    void on_gps(const GPSPosDataMessage* msg);
    void on_ble(const BlePacketData* pkt);
    void on_tpms(const TPMSPacketMessage* msg);
    void on_aprs(const APRSPacketMessage* msg);

    CapturedSensor* upsert_sensor(SensorKind kind, uint32_t khi, uint32_t klo);
    void stamp_gps(CapturedSensor& s, float lat, float lon, bool explicit_pos);
    void log_csv_row(const CapturedSensor& s);
    void rebuild_markers();
    void update_hud();

    static float dist_m(float lat1, float lon1, float lat2, float lon2);
    static bool parse_aprs_pos(const std::string& info, float& out_lat, float& out_lon);
    static uint8_t db_to_pct(int32_t db);

    ui::NavigationView& nav_;
    RxRadioState radio_state_{2402000000LL, 4000000, 4000000};

    ScanBand band_{ScanBand::BLE_24G};
    bool rf_running_{false};
    uint8_t view_mode_{0};  // 0=LIST, 1=INFO dossier, 2=MAP  // Start on plain-English Device List; 1 tap flips to Live GPS Map
    bool logging_{false};
    bool has_gps_{false};
    bool has_home_gps_{false};
    uint8_t anim_pos_{0};
    bool detail_mode_{false};
    uint8_t ble_ch_{37};
    uint8_t hop_sec_{0};
    uint8_t anim_tick_{0};

    float my_lat_{39.9537f};
    float my_lon_{-74.1979f};
    uint8_t my_sats_{0};

    std::array<CapturedSensor, MAX_ITEMS> items_{};
    size_t count_{0};
    size_t selected_{0};
    uint16_t follow_count_{0};
    uint32_t total_rx_{0};

    // Top HUD (3 rows = 48px)
    ui::Text txt_band{{0, 0, 64, 16}, "BLE 2.4"};
    ui::Text txt_gps{{66, 0, 56, 16}, "NO GPS"};
    ui::Text txt_cap{{124, 0, 58, 16}, "DEV:0"};
    ui::Text txt_flw{{184, 0, 56, 16}, "FLW:0"};
    ui::Text txt_latest{{0, 16, 240, 16}, "Scanning nearby devices..."};
    ui::Text txt_sub{{0, 32, 240, 16}, "Tap MAP for GPS | MODE=TPMS/APRS"};

    // Main Deck (y=48..259 -> 240x212): List Canvas & Interactive GeoMap
    SensorListCanvas list_view{{0, 48, 240, 212}};
    ui::GeoMap geomap{{0, 48, 240, 212}};

    // Bottom Control Deck (y=262..300)
    ui::Button btn_mode{{2, 262, 48, 38}, "MODE"};
    ui::Button btn_view{{52, 262, 46, 38}, "INFO"};
    ui::Button btn_log{{100, 262, 46, 38}, "LOG"};
    ui::Button btn_find{{148, 262, 44, 38}, "PIN"};
    ui::Button btn_clr{{194, 262, 44, 38}, "CLR"};

    SignalToken sig_tick_{};

    MessageHandlerRegistration msg_gps_{
        Message::ID::GPSPosData,
        [this](Message* const p) {
            this->on_gps(static_cast<const GPSPosDataMessage*>(p));
        }};

    MessageHandlerRegistration msg_ble_{
        Message::ID::BlePacket,
        [this](Message* const p) {
            const auto* m = static_cast<const BLEPacketMessage*>(p);
            if (m && m->packet) this->on_ble(m->packet);
        }};

    MessageHandlerRegistration msg_tpms_{
        Message::ID::TPMSPacket,
        [this](Message* const p) {
            this->on_tpms(static_cast<const TPMSPacketMessage*>(p));
        }};

    MessageHandlerRegistration msg_aprs_{
        Message::ID::APRSPacket,
        [this](Message* const p) {
            this->on_aprs(static_cast<const APRSPacketMessage*>(p));
        }};
};

}  // namespace ui::external_app::sensor_map

#endif
