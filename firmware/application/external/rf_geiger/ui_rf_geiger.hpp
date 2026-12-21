/*
 * M1DKN1GHT RF Geiger v1.8 - Zero-Crash Hot/Cold AirTag, Bug, Stingray & Tracker Locator Header
 */
#ifndef __UI_RF_GEIGER_HPP__
#define __UI_RF_GEIGER_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "receiver_model.hpp"
#include "message.hpp"
#include "rtc_time.hpp"
#include "file.hpp"

#include <array>
#include <cstdint>
#include <cstddef>
#include <string>

namespace ui::external_app::rf_geiger {

static constexpr size_t HIST_LEN = 48;
static constexpr size_t MAX_BLE_TARGETS = 12;

enum class HuntMode : uint8_t {
    RF_CARRIER = 0,  // Any RF freq 10M-5.9G (Bug, Stingray, GPS Spoofer, Wi-Fi Cam, Tracker)
    BLE_LOCK = 1,    // Lock onto ONE specific AirTag/Tile/SmartTag/Phone BLE MAC!
};

struct BleTarget {
    bool used{false};
    uint8_t mac[6]{};
    char tag[8]{};
    uint8_t pct{0};
    int16_t db{-95};
    uint16_t hits{0};
    uint16_t age_s{0};
};

class GeigerCanvas : public ui::Widget {
   public:
    explicit GeigerCanvas(ui::Rect r) : ui::Widget{r} {}
    GeigerCanvas(const GeigerCanvas&) = delete;
    GeigerCanvas& operator=(const GeigerCanvas&) = delete;

    void set_state(HuntMode mode, int64_t freq_hz, const char* target_lbl,
                   uint8_t pct, uint8_t peak, int8_t trend, uint8_t pulse_phase,
                   bool beep_on, uint8_t gain_lvl, uint8_t ble_cnt, uint8_t ble_idx,
                   const std::array<uint8_t, HIST_LEN>* hist,
                   bool has_gps, bool live_gps, float lat, float lon,
                   const char* status_msg) {
        mode_ = mode; freq_hz_ = freq_hz; target_lbl_ = target_lbl;
        pct_ = pct; peak_ = peak; trend_ = trend; pulse_phase_ = pulse_phase;
        beep_on_ = beep_on; gain_lvl_ = gain_lvl; ble_cnt_ = ble_cnt; ble_idx_ = ble_idx;
        hist_ = hist;
        has_gps_ = has_gps; live_gps_ = live_gps; lat_ = lat; lon_ = lon;
        status_msg_ = status_msg;
        set_dirty();
    }
    void paint(ui::Painter& painter) override;

   private:
    HuntMode mode_{HuntMode::RF_CARRIER};
    int64_t freq_hz_{433920000LL};
    const char* target_lbl_{"433.92M BUG / GATE"};
    uint8_t pct_{0};
    uint8_t peak_{0};
    int8_t trend_{0};
    uint8_t pulse_phase_{0};
    bool beep_on_{false};
    uint8_t gain_lvl_{0};  // 0=FAR (high gain), 1=MED, 2=PINPT (low gain)
    uint8_t ble_cnt_{0};
    uint8_t ble_idx_{0};
    const std::array<uint8_t, HIST_LEN>* hist_{nullptr};
    bool has_gps_{false};
    bool live_gps_{false};
    float lat_{0.0f};
    float lon_{0.0f};
    const char* status_msg_{"WALK SLOWLY - FOLLOW HOTTER"};
};

class RfGeigerView : public ui::View {
   public:
    explicit RfGeigerView(ui::NavigationView& nav);
    ~RfGeigerView();

    RfGeigerView(const RfGeigerView&) = delete;
    RfGeigerView& operator=(const RfGeigerView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "Bug/Tag Hunt"; }

   private:
    ui::NavigationView& nav_;
    HuntMode mode_{HuntMode::RF_CARRIER};
    uint8_t preset_{1};  // Default 433.92M Bug
    int64_t freq_hz_{433920000LL};
    uint8_t gain_lvl_{0};  // 0=FAR (LNA32/VGA32), 1=MED (16/20), 2=PINPT (0/8)
    uint8_t ble_ch_{37};
    uint8_t ble_hop_sec_{0};
    bool custom_rf_lbl_{false};
    char custom_lbl_[20]{};

    uint8_t cur_pct_{0};
    uint8_t peak_pct_{0};
    uint16_t fast_avg_{0};
    uint16_t slow_avg_{0};
    int8_t trend_{0};
    uint8_t pulse_phase_{0};
    uint8_t frame_div_{0};
    uint8_t beep_div_{0};
    bool beep_on_{false};
    bool ui_dirty_{true};

    std::array<uint8_t, HIST_LEN> hist_{};
    std::array<BleTarget, MAX_BLE_TARGETS> ble_{};
    size_t ble_cnt_{0};
    size_t ble_sel_{0};

    float my_lat_{0.0f};
    float my_lon_{0.0f};
    bool has_live_gps_{false};
    bool has_home_gps_{false};

    char target_lbl_[32]{"433.92M BUG / GATE"};
    std::string status_str_{"WALK SLOWLY | [FAR]->[CLS] PINPOINT"};
    SignalToken sig_tick_{};

    GeigerCanvas canvas{{0, 0, 240, 256}};
    ui::Button btn_mode{{2, 260, 44, 38}, "BLE"};
    ui::Button btn_band{{48, 260, 50, 38}, "BAND"};
    ui::Button btn_gain{{100, 260, 48, 38}, "FAR"};
    ui::Button btn_beep{{150, 260, 48, 38}, "MUTE"};
    ui::Button btn_pin{{200, 260, 38, 38}, "PIN"};

    MessageHandlerRegistration msg_rssi_{
        Message::ID::RSSIStatistics,
        [this](const Message* const p) {
            on_rssi(static_cast<const RSSIStatisticsMessage*>(p)->statistics);
        }};

    MessageHandlerRegistration msg_ble_{
        Message::ID::BlePacket,
        [this](Message* const p) {
            const auto* m = static_cast<const BLEPacketMessage*>(p);
            if (m && m->packet) on_ble(m->packet);
        }};

    MessageHandlerRegistration msg_gps_{
        Message::ID::GPSPosData,
        [this](const Message* const p) {
            on_gps(*static_cast<const GPSPosDataMessage*>(p));
        }};

    MessageHandlerRegistration msg_frame_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) { on_frame(); }};

    void load_home_gps();
    bool consume_handoff_target();
    void apply_gain();
    void enter_mode(HuntMode m, bool keep_freq = false);
    void apply_preset(uint8_t p);
    void update_target_label();
    void push_sample(uint8_t pct);
    void log_find();
    void on_rssi(const RSSIStatistics& st);
    void on_ble(const BlePacketData* pkt);
    void on_gps(const GPSPosDataMessage& msg);
    void on_frame();
    void on_tick_second();
    void refresh();
};

}  // namespace ui::external_app::rf_geiger

#endif
