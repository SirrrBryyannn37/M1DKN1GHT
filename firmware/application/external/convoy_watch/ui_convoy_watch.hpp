/*
 * M1DKN1GHT Tail & Tracker Guard v1.8 - Anti-Tail BLE + Car TPMS Follower Detector Header
 */
#ifndef __UI_CONVOY_WATCH_HPP__
#define __UI_CONVOY_WATCH_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "receiver_model.hpp"
#include "tpms_packet.hpp"
#include "message.hpp"
#include "rtc_time.hpp"
#include "file.hpp"

#include <array>
#include <cstdint>
#include <cstddef>
#include <string>

namespace ui::external_app::convoy_watch {

static constexpr size_t MAX_TRACKED = 16;
static constexpr size_t MAX_WHITELIST = 24;

enum class ConvoyMode : uint8_t {
    AUTO_DUAL = 0,  // Cycles BLE (8s) <-> TPMS 315/433 (6s)
    BLE_ONLY = 1,
    TPMS_ONLY = 2,
};

struct SafeId {
    bool used{false};
    bool is_tpms{false};
    uint8_t id[6]{};
};

struct TrackedEntity {
    bool used{false};
    bool is_tpms{false};  // false=BLE MAC, true=TPMS Tire ID
    bool is_mine{false};  // Whitelisted own phone/car/AirTag
    uint8_t id[6]{};      // 6-byte MAC or 4-byte TPMS ID in id[0..3]
    char tag[8]{};
    int16_t last_db{-90};
    uint16_t hits{0};
    uint16_t first_s{0};
    uint16_t last_s{0};
    uint16_t leg_mask{0};  // Bitmask of checkpoints/locations seen at (works WITHOUT GPS!)
    bool has_first_gps{false};
    float first_lat{0.0f};
    float first_lon{0.0f};
    float last_lat{0.0f};
    float last_lon{0.0f};
    uint32_t moved_m{0};
    uint8_t risk{0};      // 0..99, >=65 = TAIL ALERT!
    bool logged_alert{false};
};

class ConvoyCanvas : public ui::Widget {
   public:
    explicit ConvoyCanvas(ui::Rect r) : ui::Widget{r} {}
    ConvoyCanvas(const ConvoyCanvas&) = delete;
    ConvoyCanvas& operator=(const ConvoyCanvas&) = delete;

    void set_state(ConvoyMode mode, bool active_tpms, uint16_t uptime_s, uint8_t cur_leg,
                   const std::array<TrackedEntity, MAX_TRACKED>* items,
                   size_t cnt, size_t sel, uint8_t followers,
                   bool has_gps, bool live_gps, float lat, float lon,
                   const char* status) {
        mode_ = mode; active_tpms_ = active_tpms; uptime_s_ = uptime_s; cur_leg_ = cur_leg;
        items_ = items; cnt_ = cnt; sel_ = sel; followers_ = followers;
        has_gps_ = has_gps; live_gps_ = live_gps; lat_ = lat; lon_ = lon;
        status_ = status;
        set_dirty();
    }
    void paint(ui::Painter& painter) override;

   private:
    ConvoyMode mode_{ConvoyMode::AUTO_DUAL};
    bool active_tpms_{false};
    uint16_t uptime_s_{0};
    uint8_t cur_leg_{1};
    const std::array<TrackedEntity, MAX_TRACKED>* items_{nullptr};
    size_t cnt_{0};
    size_t sel_{0};
    uint8_t followers_{0};
    bool has_gps_{false};
    bool live_gps_{false};
    float lat_{0.0f};
    float lon_{0.0f};
    const char* status_{"WATCHING AIRTAGS, PHONES & CAR TIRES"};
};

class ConvoyWatchView : public ui::View {
   public:
    explicit ConvoyWatchView(ui::NavigationView& nav);
    ~ConvoyWatchView();

    ConvoyWatchView(const ConvoyWatchView&) = delete;
    ConvoyWatchView& operator=(const ConvoyWatchView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "Tail/Tracker"; }

   private:
    ui::NavigationView& nav_;
    ConvoyMode mode_{ConvoyMode::AUTO_DUAL};
    bool active_tpms_{false};
    uint8_t ble_ch_{37};
    bool tpms_433_{false};
    uint8_t cycle_sec_{0};
    uint16_t uptime_s_{0};
    uint8_t cur_leg_{1};

    std::array<TrackedEntity, MAX_TRACKED> items_{};
    std::array<SafeId, MAX_WHITELIST> safe_ids_{};
    size_t cnt_{0};
    size_t sel_{0};
    uint8_t followers_{0};

    float my_lat_{0.0f};
    float my_lon_{0.0f};
    float leg_lat_{0.0f};
    float leg_lon_{0.0f};
    bool has_live_gps_{false};
    bool has_home_gps_{false};
    bool has_leg_gps_{false};
    std::string status_str_{"[MINE]=IGNORE OWN | [LEG+]=NEW SPOT"};
    SignalToken sig_tick_{};

    ConvoyCanvas canvas{{0, 0, 240, 256}};
    ui::Button btn_mode{{2, 260, 48, 38}, "DUAL"};
    ui::Button btn_leg{{52, 260, 46, 38}, "LEG+"};
    ui::Button btn_mine{{100, 260, 46, 38}, "MINE"};
    ui::Button btn_geiger{{148, 260, 48, 38}, "HUNT"};
    ui::Button btn_log{{198, 260, 40, 38}, "LOG"};

    MessageHandlerRegistration msg_ble_{
        Message::ID::BlePacket,
        [this](Message* const p) {
            const auto* m = static_cast<const BLEPacketMessage*>(p);
            if (m && m->packet) on_ble(m->packet);
        }};

    MessageHandlerRegistration msg_tpms_{
        Message::ID::TPMSPacket,
        [this](Message* const p) {
            const auto* m = static_cast<const TPMSPacketMessage*>(p);
            if (m) {
                const tpms::Packet pkt{m->packet, m->signal_type};
                on_tpms(pkt);
            }
        }};

    MessageHandlerRegistration msg_gps_{
        Message::ID::GPSPosData,
        [this](const Message* const p) {
            on_gps(*static_cast<const GPSPosDataMessage*>(p));
        }};

    void load_home_gps();
    void load_whitelist();
    void save_whitelist();
    bool is_whitelisted(bool is_tpms, const uint8_t* id) const;
    void toggle_mine();
    void advance_leg(const char* why);
    void handoff_geiger();
    void enter_sensor(bool tpms);
    void update_entity_metrics(TrackedEntity& e);
    void recount_followers();
    void log_entity_csv(const TrackedEntity& e, const char* reason);
    void export_all_csv();
    void on_ble(const BlePacketData* pkt);
    void on_tpms(const tpms::Packet& pkt);
    void on_gps(const GPSPosDataMessage& msg);
    void on_tick_second();
    void refresh();
};

}  // namespace ui::external_app::convoy_watch

#endif
