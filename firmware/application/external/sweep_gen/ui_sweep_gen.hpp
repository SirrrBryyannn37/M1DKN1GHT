/*
 * ARMED-GHOST-v9 SweepGen - Visual Signal Generator & RF Sweeper Header
 */
#ifndef __UI_SWEEP_GEN_HPP__
#define __UI_SWEEP_GEN_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_freq_field.hpp"
#include "ui_transmitter.hpp"
#include "ui_navigation.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "message.hpp"

#include <cstdint>
#include <string>

namespace ui::external_app::sweep_gen {

class WavePreviewCanvas : public ui::Widget {
   public:
    explicit WavePreviewCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}

    void paint(ui::Painter& painter) override;

    void set_params(uint8_t mod, uint8_t shape, uint16_t phase, bool tx_on, int32_t sweep_pos_pct, bool sweep_on);

   private:
    uint8_t mod_{1};
    uint8_t shape_{0};
    uint16_t phase_{0};
    bool tx_on_{false};
    int32_t sweep_pos_pct_{50};
    bool sweep_on_{false};
};

class SweepGenView : public ui::View {
   public:
    explicit SweepGenView(ui::NavigationView& nav);
    ~SweepGenView();

    void focus() override;

    std::string title() const override { return "SweepGen TX"; }

   private:
    void apply_preset(size_t idx);
    void apply_dsp_config();
    void start_tx();
    void stop_tx();
    void on_frame_sync();

    ui::NavigationView& nav_;
    TxRadioState radio_state_{433920000, 1750000, 1536000};
    app_settings::SettingsManager settings_{"tx_sweep_gen", app_settings::Mode::TX};

    bool tx_active_{false};
    bool freq_editing_{false};
    uint16_t anim_phase_{0};
    uint8_t anim_div_{0};
    int32_t sweep_step_{0};  // 0..40 across span
    int64_t center_freq_{433920000LL};

    // Row 0 (y=0..15): TX Frequency + Compact TX Gain/Amp
    ui::TxFrequencyField field_frequency{{0, 0}, nav_};
    ui::TransmitterView2 tx_view{{11 * 8, 0}, true};

    // Row 1 (y=16..31): Band Preset + Modulation
    ui::OptionsField field_preset{
        {0, 16},
        13,
        {
            {"315.0M SubGHz", 0},
            {"433.92M ISM  ", 1},
            {"146.52M 2mFM ", 2},
            {"446.00M UHF  ", 3},
            {"915.00M USISM", 4},
            {"2437.0M 2.4G ", 5},
        }};
    ui::OptionsField field_mod{
        {110, 16},
        10,
        {
            {"CW Carrier", 0},
            {"FM Mod    ", 1},
            {"BPSK Mod  ", 2},
            {"QPSK Mod  ", 3},
            {"DSB Mod   ", 4},
            {"AM 100%   ", 5},
            {"AM 50%    ", 6},
            {"Pulse 25% ", 7},
        }};

    // Row 2 (y=32..47): Shape + Tone Hz + Sweep Span
    ui::OptionsField field_shape{
        {0, 32},
        9,
        {
            {"Sine     ", 0},
            {"Triangle ", 1},
            {"Saw Up   ", 2},
            {"Saw Down ", 3},
            {"Square   ", 4},
            {"Noise    ", 5},
        }};
    ui::NumberField field_tone{{76, 32}, 5, {100, 15000}, 100, ' '};
    ui::Text lbl_hz{{118, 32, 16, 16}, "Hz"};
    ui::OptionsField field_sweep{
        {142, 32},
        8,
        {
            {"SWP: OFF", 0},
            {"SWP:100k", 100000},
            {"SWP:500k", 500000},
            {"SWP:  1M", 1000000},
            {"SWP:  5M", 5000000},
        }};

    // Live Animated Oscilloscope + Sweep Bar Canvas (y=52..166 -> 232 x 114)
    WavePreviewCanvas preview{{4, 52, 232, 114}};

    // Telemetry Readouts (y=172..210)
    ui::Text txt_freq_live{{4, 172, 232, 16}, "RF: 433.9200 MHz | STANDBY"};
    ui::Text txt_mode_info{{4, 190, 232, 16}, "MOD: FM | SHAPE: Sine | 1000 Hz"};

    // Bottom Control Deck (y=214..298)
    ui::Button btn_mod_step{{4, 214, 74, 34}, "MOD >"};
    ui::Button btn_shp_step{{82, 214, 74, 34}, "SHP >"};
    ui::Button btn_swp_step{{160, 214, 76, 34}, "SWP >"};

    ui::Button btn_tx{{4, 256, 232, 42}, "START SIGNAL GEN"};

    MessageHandlerRegistration msg_frame_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            this->on_frame_sync();
        }};
};

}  // namespace ui::external_app::sweep_gen

#endif
