/*
 * ARMED-GHOST-v7 RF Radar View Header
 */
#ifndef __UI_RF_RADAR_HPP__
#define __UI_RF_RADAR_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_receiver.hpp"
#include "ui_freq_field.hpp"
#include "ui_navigation.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "receiver_model.hpp"
#include "baseband_api.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::rf_radar {

class RadarScopeCanvas : public ui::Widget {
   public:
    explicit RadarScopeCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}

    void paint(ui::Painter& painter) override;

    void set_sector_db(size_t sector, int16_t db_val);
    void set_cursor_sector(size_t sector);
    void set_peak(size_t sector, int16_t db_val);
    void clear_plot();

   private:
    std::array<int16_t, 36> sector_db_{};
    size_t cursor_sector_{0};
    size_t peak_sector_{0};
    int16_t peak_db_{-1};
    bool has_peak_{false};
};

class RfRadarView : public ui::View {
   public:
    explicit RfRadarView(ui::NavigationView& nav);
    ~RfRadarView();

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "RF Radar DF"; }

   private:
    ui::NavigationView& nav_;
    RxRadioState radio_state_{433920000, 1750000, 4000000, ReceiverModel::Mode::Capture};
    app_settings::SettingsManager settings_{"rx_rf_radar", app_settings::Mode::RX};

    int64_t freq_hz_{433920000LL};
    size_t cur_sector_{0};       // 0..35 (0..350 deg in 10-deg steps)
    size_t best_sector_{0};
    int16_t live_db_{0};
    int16_t best_db_{0};
    bool auto_sweep_{false};
    bool audio_ping_{false};
    uint8_t tick_div_{0};
    uint8_t ping_div_{0};

    void start_rx_engine();
    void apply_freq(int64_t hz);
    void step_bearing(int32_t delta_steps);
    void reset_radar();
    void on_rssi_stats(const RSSIStatistics& stats);
    void update_readouts();

    ui::FrequencyField field_freq{
        {2, 2}};
    ui::Text lbl_amp{
        {96, 2, 8, 16},
        "A"};
    ui::RFAmpField field_amp{
        {105, 2}};
    ui::Text lbl_lna{
        {120, 2, 24, 16},
        "LNA"};
    ui::LNAGainField field_lna{
        {146, 2}};
    ui::Text lbl_vga{
        {170, 2, 24, 16},
        "VGA"};
    ui::VGAGainField field_vga{
        {196, 2}};

    ui::OptionsField field_preset{
        {2, 22},
        13,
        {
            {"315M Fob/TPMS", 0},
            {"433.9M ISM",    1},
            {"915M LoRa/ISM", 2},
            {"1090M ADS-B",   3},
            {"162.55M NOAA",  4},
            {"462.67M GMRS",  5},
            {"155.47M VLAW",  6},
            {"2437M WiFi/Cam",7},
            {"5800M FPV/Cam", 8},
        }};

    ui::OptionsField field_mode{
        {118, 22},
        14,
        {
            {"Mode: MANUAL", 0},
            {"Mode: AUTO360", 1},
        }};

    RadarScopeCanvas canvas_radar{
        {42, 42, 156, 156}};

    ui::Text text_telemetry{
        {4, 202, 232, 16},
        "RSSI: -- | Peak: --"};

    ui::Text text_bearing{
        {4, 220, 232, 16},
        "Dir: 000 deg | Lock: ---"};

    ui::Text text_prox{
        {4, 238, 232, 16},
        "Prox: STANDBY (turn ant)"};

    ui::Button btn_ccw{
        {4, 260, 44, 34},
        "-10"};
    ui::Button btn_cw{
        {52, 260, 44, 34},
        "+10"};
    ui::Button btn_clear{
        {100, 260, 68, 34},
        "RESET"};
    ui::Button btn_ping{
        {172, 260, 64, 34},
        "BEEP:0"};

    MessageHandlerRegistration msg_rssi_{
        Message::ID::RSSIStatistics,
        [this](const Message* const p) {
            const auto msg = static_cast<const RSSIStatisticsMessage*>(p);
            this->on_rssi_stats(msg->statistics);
        }};
};

}  // namespace ui::external_app::rf_radar

#endif
