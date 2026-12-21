/*
 * ARMED-GHOST-v8 WaveLab - Live Sub-GHz Digital Oscilloscope Header
 */
#ifndef __UI_WAVE_LAB_HPP__
#define __UI_WAVE_LAB_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_receiver.hpp"
#include "ui_freq_field.hpp"
#include "ui_navigation.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "receiver_model.hpp"
#include "message.hpp"
#include "file.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::wave_lab {

static constexpr size_t MAX_PULSES = 320;

class ScopeCanvas : public ui::Widget {
   public:
    explicit ScopeCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}

    ScopeCanvas(const ScopeCanvas&) = delete;
    ScopeCanvas& operator=(const ScopeCanvas&) = delete;

    void paint(ui::Painter& painter) override;

    void set_trace(const int32_t* pulses, size_t count, uint16_t us_per_px, bool held);

   private:
    const int32_t* pulses_{nullptr};
    size_t count_{0};
    uint16_t us_per_px_{50};
    bool held_{false};
};

class WaveLabView : public ui::View {
   public:
    explicit WaveLabView(ui::NavigationView& nav);
    ~WaveLabView();

    WaveLabView(const WaveLabView&) = delete;
    WaveLabView& operator=(const WaveLabView&) = delete;

    void focus() override;

    std::string title() const override { return "WaveLab Scope"; }

   private:
    void on_data(const ProtoViewDataMessage* message);
    void on_frame_sync();
    void analyze_pulses();
    void apply_preset(size_t idx);
    void cycle_zoom();
    void toggle_hold();
    void clear_trace();
    void save_flipper_sub();

    ui::NavigationView& nav_;
    RxRadioState radio_state_{433920000, max283x::filter::bandwidth_minimum, 3'072'000, ReceiverModel::Mode::Capture};
    app_settings::SettingsManager settings_{
        "rx_wave_lab", app_settings::Mode::RX};

    std::array<int32_t, MAX_PULSES> pulses_{};
    size_t pulse_count_{0};
    uint8_t zoom_idx_{2};  // 10, 25, 50, 100, 250, 500 us/px
    bool held_{false};
    bool burst_armed_{true};
    uint16_t idle_ticks_{0};
    uint16_t burst_count_{0};

    int32_t short_us_{0};
    int32_t long_us_{0};
    std::string decoded_hex_{};
    uint8_t decoded_bits_{0};
    const char* proto_guess_{"STANDBY"};

    // Row 0 (y=0..15): Freq, AMP, LNA, VGA, RSSI, Volume
    ui::RxFrequencyField field_frequency{
        {0, 0},
        nav_};
    ui::RFAmpField field_rf_amp{{84, 0}};
    ui::LNAGainField field_lna{{102, 0}};
    ui::VGAGainField field_vga{{128, 0}};
    ui::RSSI rssi{{156, 3, 62, 10}};
    ui::AudioVolumeField field_volume{{222, 0}};

    // Row 1 (y=16..31): Sub-GHz Band Presets + Timebase
    ui::OptionsField field_preset{
        {0, 16},
        14,
        {
            {"300.0M Garage ", 300000000},
            {"315.0M US Fob ", 315000000},
            {"318.0M Linear ", 318000000},
            {"345.0M Alarm  ", 345000000},
            {"390.0M Chmbrln", 390000000},
            {"418.0M Remote ", 418000000},
            {"433.92M ISM   ", 433920000},
            {"868.35M EU ISM", 868350000},
            {"915.0M US ISM ", 915000000},
        }};
    ui::OptionsField field_zoom{
        {118, 16},
        11,
        {
            {"TB: 10us/px", 0},
            {"TB: 25us/px", 1},
            {"TB: 50us/px", 2},
            {"TB:100us/px", 3},
            {"TB:250us/px", 4},
            {"TB:500us/px", 5},
        }};

    // Row 2 (y=32..47): Trigger / capture status bar
    ui::Text txt_status{
        {0, 32, 240, 16},
        "ARMED - TRIGGER ON KEYFOB"};

    // Digital Oscilloscope Canvas (y=48..215 -> 240 x 168, 4 stacked trace lanes)
    ScopeCanvas scope{{0, 48, 240, 168}};

    // Protocol & Hex Telemetry Strip (y=218..256)
    ui::Text txt_metrics{
        {4, 218, 232, 16},
        "PLS: 000 | S: ---us L: ---us"};
    ui::Text txt_decode{
        {4, 236, 232, 16},
        "HEX: (awaiting pulse burst)"};

    // Bottom Tactical Control Deck (y=264..300)
    ui::Button btn_hold{{2, 264, 54, 36}, "HOLD"};
    ui::Button btn_zoom{{60, 264, 54, 36}, "ZOOM"};
    ui::Button btn_clear{{118, 264, 48, 36}, "CLR"};
    ui::Button btn_save{{170, 264, 68, 36}, "SAVE.SUB"};

    MessageHandlerRegistration msg_proto_{
        Message::ID::ProtoViewData,
        [this](Message* const p) {
            this->on_data(static_cast<const ProtoViewDataMessage*>(p));
        }};

    MessageHandlerRegistration msg_frame_sync_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            this->on_frame_sync();
        }};

    MessageHandlerRegistration msg_freqchg_{
        Message::ID::FreqChangeCommand,
        [this](Message* const p) {
            const auto message = static_cast<const FreqChangeCommandMessage*>(p);
            field_frequency.set_value(message->freq);
        }};
};

}  // namespace ui::external_app::wave_lab

#endif
