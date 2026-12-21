/*
 * ARMED-GHOST-v9 JamScope - Visual Multi-Band RF Sweeper Header
 */
#ifndef __UI_JAM_SCOPE_HPP__
#define __UI_JAM_SCOPE_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_freq_field.hpp"
#include "ui_navigation.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "jammer.hpp"
#include "portapack_shared_memory.hpp"
#include "message.hpp"

#include <cstdint>
#include <string>

namespace ui::external_app::jam_scope {

class JamBandCanvas : public ui::Widget {
   public:
    explicit JamBandCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}

    void paint(ui::Painter& painter) override;

    void set_state(uint8_t total_ch, uint8_t active_ch, bool jamming, uint8_t mod_type, uint16_t tick,
                   int64_t f_min, int64_t f_max, int64_t f_live);

   private:
    uint8_t total_ch_{1};
    uint8_t active_ch_{0};
    bool jamming_{false};
    uint8_t mod_type_{3};
    uint16_t tick_{0};
    int64_t f_min_{433000000LL};
    int64_t f_max_{435000000LL};
    int64_t f_live_{433920000LL};
};

class JamScopeView : public ui::View {
   public:
    explicit JamScopeView(ui::NavigationView& nav);
    ~JamScopeView();

    JamScopeView(const JamScopeView&) = delete;
    JamScopeView& operator=(const JamScopeView&) = delete;

    void focus() override;

    std::string title() const override { return "JamScope Lab"; }

   private:
    void apply_profile(size_t idx);
    void configure_channels();
    void start_tx();
    void stop_tx();
    void on_retune(rf::Frequency freq, uint32_t range_idx);
    void on_frame_sync();

    ui::NavigationView& nav_;
    TxRadioState radio_state_{433920000, 28000000, 3072000};
    app_settings::SettingsManager settings_{"tx_jam_scope", app_settings::Mode::TX};

    JammerChannel* jammer_channels_{reinterpret_cast<JammerChannel*>(shared_memory.bb_data.data)};
    size_t profile_idx_{1};
    uint8_t total_ch_{1};
    uint8_t active_ch_{0};
    bool jamming_{false};
    uint16_t anim_tick_{0};
    uint8_t anim_div_{0};
    int64_t f_min_{433000000LL};
    int64_t f_max_{435000000LL};
    int64_t f_live_{433920000LL};

    // Row 0 (y=0..15): Custom Center Freq, Gain, Amp
    ui::TxFrequencyField field_frequency{{0, 0}, nav_};
    ui::Text lbl_g{{90, 0, 24, 16}, "TX:"};
    ui::NumberField field_gain{{114, 0}, 2, {0, 47}, 1, ' '};
    ui::Text lbl_a{{138, 0, 16, 16}, "A:"};
    ui::NumberField field_amp{{154, 0}, 1, {0, 1}, 1, ' '};
    ui::Text txt_state{{174, 0, 64, 16}, "STANDBY"};

    // Row 1 (y=16..31): Lab Band Profile + Modulation Type
    ui::OptionsField field_profile{
        {0, 16},
        15,
        {
            {"315M SubGHz Lab", 0},
            {"433.9M ISM Lab ", 1},
            {"915M US ISM 10c", 2},
            {"2.4G WiFi 1/6/B", 3},
            {"2.4G BLE 37-39 ", 4},
            {"5.8G FPV R1-R8 ", 5},
            {"1.575G GPS Lab ", 6},
            {"CUSTOM +-5MHz  ", 7},
        }};
    ui::OptionsField field_type{
        {126, 16},
        8,
        {
            {"Rand FSK", 0},
            {"FM Tone ", 1},
            {"CW Sweep", 2},
            {"Noise   ", 3},
            {"Sine    ", 4},
            {"Square  ", 5},
            {"Chirp   ", 8},
            {"Gauss   ", 9},
        }};

    // Visual 2D Band Coverage & Sweep Energy Visualizer (y=36..170 -> 232 x 134)
    JamBandCanvas canvas{{4, 36, 232, 134}};

    // Row 2 Controls: Sweep Speed & Hop Dwell (y=176..191)
    ui::Text lbl_spd{{4, 176, 32, 16}, "SPD:"};
    ui::OptionsField field_speed{
        {38, 176},
        6,
        {
            {"100Hz ", 100},
            {"1kHz  ", 1000},
            {"10kHz ", 10000},
            {"100kHz", 100000},
        }};
    ui::Text lbl_hop{{106, 176, 32, 16}, "HOP:"};
    ui::OptionsField field_hop{
        {140, 176},
        5,
        {
            {"10ms ", 1},
            {"50ms ", 5},
            {"100ms", 10},
            {"500ms", 50},
        }};

    // Live Frequency & Channel Readout (y=198..236)
    ui::Text txt_band{{4, 198, 232, 16}, "BAND: 433.0M - 435.0M (01 CH)"};
    ui::Text txt_live{{4, 216, 232, 16}, "LAB/FARADAY ONLY - READY"};

    // Bottom Control Deck (y=244..298)
    ui::Button btn_prof{{4, 244, 112, 32}, "NEXT BAND"};
    ui::Button btn_mod{{124, 244, 112, 32}, "NEXT MOD"};
    ui::Button btn_tx{{4, 280, 232, 22}, "START LAB SWEEP"};

    MessageHandlerRegistration msg_retune_{
        Message::ID::Retune,
        [this](const Message* const p) {
            const auto msg = static_cast<const RetuneMessage*>(p);
            this->on_retune(msg->freq, msg->range);
        }};

    MessageHandlerRegistration msg_frame_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            this->on_frame_sync();
        }};
};

}  // namespace ui::external_app::jam_scope

#endif
