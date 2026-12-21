/*
 * ARMED-GHOST-v7 BugSweep TSCM Counter-Surveillance View Header
 */
#ifndef __UI_BUG_SWEEP_HPP__
#define __UI_BUG_SWEEP_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_receiver.hpp"
#include "ui_navigation.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "receiver_model.hpp"
#include "baseband_api.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::bug_sweep {

static constexpr size_t MAX_SWEEP_CH = 32;

struct SweepChan {
    int64_t freq_hz;
    const char* tag;
};

class BugMeterCanvas : public ui::Widget {
   public:
    explicit BugMeterCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}

    void paint(ui::Painter& painter) override;
    void set_data(size_t count, size_t cur_idx, int16_t thresh_db,
                  const std::array<int16_t, MAX_SWEEP_CH>& live,
                  const std::array<int16_t, MAX_SWEEP_CH>& base,
                  bool has_base);

   private:
    size_t count_{0};
    size_t cur_idx_{0};
    int16_t thresh_db_{10};
    bool has_base_{false};
    std::array<int16_t, MAX_SWEEP_CH> live_{};
    std::array<int16_t, MAX_SWEEP_CH> base_{};
};

class BugSweepView : public ui::View {
   public:
    explicit BugSweepView(ui::NavigationView& nav);
    ~BugSweepView();

    BugSweepView(const BugSweepView&) = delete;
    BugSweepView& operator=(const BugSweepView&) = delete;

    void focus() override;
    std::string title() const override { return "BugSweep TSCM"; }

   private:
    ui::NavigationView& nav_;
    RxRadioState radio_state_{433920000, 1750000, 4000000, ReceiverModel::Mode::Capture};
    app_settings::SettingsManager settings_{"rx_bug_sweep", app_settings::Mode::RX};

    uint8_t profile_id_{0};
    size_t chan_count_{0};
    size_t chan_idx_{0};
    int16_t alert_delta_{14};   // +RSSI above room baseline triggers BUG ALERT
    bool running_{true};
    bool calibrating_{true};
    uint8_t cal_passes_{0};
    bool base_ready_{false};
    bool beep_on_{false};
    uint8_t settle_ticks_{0};
    uint32_t hit_count_{0};

    int64_t hot_freq_{0};
    const char* hot_tag_{"NONE"};
    int16_t hot_delta_{0};
    int16_t hot_db_{0};
    float hot_lat_{0.0f};
    float hot_lon_{0.0f};
    bool hot_has_gps_{false};
    float my_lat_{0.0f};
    float my_lon_{0.0f};
    bool has_live_gps_{false};
    bool has_home_gps_{false};

    std::array<SweepChan, MAX_SWEEP_CH> chans_{};
    std::array<int16_t, MAX_SWEEP_CH> base_db_{};
    std::array<int16_t, MAX_SWEEP_CH> live_db_{};

    void load_profile(uint8_t pid);
    void load_home_gps();
    void start_rx_engine();
    void start_calibration();
    void tune_current();
    void on_rssi_stats(const RSSIStatistics& stats);
    void on_gps(const GPSPosDataMessage& msg);
    void log_hot_hit();
    void handoff_geiger();
    void refresh_ui();

    ui::OptionsField field_profile{
        {2, 4},
        13,
        {
            {"ALL BUGS",      0},
            {"HIDDEN CAMS",   1},
            {"GPS TRACKER",   2},
            {"AUDIO BUGS",    3},
            {"AIRTAG/BLE",    4},
            {"SUB-GHZ",       5},
            {"STINGRAY/CELL", 6},
        }};

    ui::OptionsField field_delta{
        {114, 4},
        7,
        {
            {"+8  R",  8},
            {"+14 R", 14},
            {"+20 R", 20},
            {"+30 R", 30},
        }};

    ui::RFAmpField field_amp{
        {174, 4}};
    ui::LNAGainField field_lna{
        {2, 24}};
    ui::VGAGainField field_vga{
        {56, 24}};

    ui::Text text_mode_banner{
        {108, 24, 130, 16},
        "CAL: PASS 1/2"};

    BugMeterCanvas canvas_bars{
        {6, 46, 228, 84}};

    ui::Text text_alert{
        {4, 136, 232, 16},
        "[ CALIBRATING ROOM... ]"};

    ui::Text text_scan{
        {4, 156, 232, 16},
        "Scan: --"};

    ui::Text text_hot{
        {4, 174, 232, 16},
        "Hot : NONE"};

    ui::Text text_hot_tag{
        {4, 192, 232, 16},
        "Type: --"};

    ui::Text text_hits{
        {4, 210, 232, 16},
        "Hits: 0  (/LOGS/BUGSWEEP)"};

    ui::Button btn_cal{
        {4, 236, 114, 30},
        "CAL BASELINE"};
    ui::Button btn_run{
        {122, 236, 114, 30},
        "PAUSE SWEEP"};
    ui::Button btn_log{
        {4, 270, 72, 28},
        "LOG HIT"};
    ui::Button btn_hunt{
        {80, 270, 76, 28},
        "HUNT"};
    ui::Button btn_beep{
        {160, 270, 76, 28},
        "BEEP:0"};

    MessageHandlerRegistration msg_rssi_{
        Message::ID::RSSIStatistics,
        [this](const Message* const p) {
            const auto msg = static_cast<const RSSIStatisticsMessage*>(p);
            this->on_rssi_stats(msg->statistics);
        }};

    MessageHandlerRegistration msg_gps_{
        Message::ID::GPSPosData,
        [this](const Message* const p) {
            const auto msg = static_cast<const GPSPosDataMessage*>(p);
            this->on_gps(*msg);
        }};
};

}  // namespace ui::external_app::bug_sweep

#endif
