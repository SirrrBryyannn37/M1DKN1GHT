/*
 * ARMED-GHOST-v8 GhostSpec - Live 2D Color Waterfall & Multi-Mode Audio Header
 */
#ifndef __UI_GHOST_SPEC_HPP__
#define __UI_GHOST_SPEC_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_receiver.hpp"
#include "ui_freq_field.hpp"
#include "ui_spectrum.hpp"
#include "ui_navigation.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "receiver_model.hpp"
#include "message.hpp"

#include <cstdint>
#include <string>

namespace ui::external_app::ghost_spec {

struct GhostBandPreset {
    const char* name;
    int64_t freq_hz;
    ReceiverModel::Mode mode;
    uint32_t spec_bw;
};

class GhostSpecView : public ui::View {
   public:
    explicit GhostSpecView(ui::NavigationView& nav);
    ~GhostSpecView();

    void on_show() override;
    void on_hide() override;
    void set_parent_rect(ui::Rect new_parent_rect) override;
    void focus() override;

    std::string title() const override { return "HornetSpec"; }

   private:
    static constexpr ui::Dim header_height = 3 * 16;
    static constexpr size_t NUM_PRESETS = 12;

    void apply_preset(size_t idx);
    void step_preset(int32_t delta);
    void apply_modulation(ReceiverModel::Mode modulation);
    void apply_spec_span(uint32_t bw_hz);

    ui::NavigationView& nav_;
    RxRadioState radio_state_{};
    app_settings::SettingsManager settings_{
        "rx_ghost_spec", app_settings::Mode::RX};

    size_t preset_idx_{3};  // Default NOAA WX 162.550 MHz NFM (instant live audio + waterfall)
    uint32_t spec_bw_{10000000};
    uint16_t spec_trigger_{32};
    bool shown_{false};

    // Row 0 (y=0..15): Mode, Freq, AMP, LNA, VGA, RSSI/Ch/Audio, Volume
    ui::OptionsField field_mod{
        {0, 0},
        4,
        {
            {"AM  ", toUType(ReceiverModel::Mode::AMAudio)},
            {"NFM ", toUType(ReceiverModel::Mode::NarrowbandFMAudio)},
            {"WFM ", toUType(ReceiverModel::Mode::WidebandFMAudio)},
            {"SPEC", toUType(ReceiverModel::Mode::SpectrumAnalysis)},
        }};
    ui::RxFrequencyField field_frequency{
        {36, 0},
        nav_};
    ui::RFAmpField field_amp{{120, 0}};
    ui::LNAGainField field_lna{{138, 0}};
    ui::VGAGainField field_vga{{164, 0}};
    ui::RSSI rssi{{192, 0, 26, 4}};
    ui::Channel channel{{192, 5, 26, 4}};
    ui::Audio audio_bar{{192, 10, 26, 4}};
    ui::AudioVolumeField field_volume{{222, 0}};

    // Row 1 (y=16..31): Band preset dropdown + Squelch / Spec Span
    ui::OptionsField field_preset{
        {0, 16},
        15,
        {}};
    ui::Text lbl_sq{{124, 16, 24, 16}, "SQ:"};
    ui::NumberField field_squelch{
        {148, 16},
        2,
        {0, 99},
        2,
        ' '};
    ui::OptionsField field_span{
        {170, 16},
        4,
        {
            {" 2M ", 2000000},
            {" 5M ", 5000000},
            {"10M ", 10000000},
            {"20M ", 20000000},
        }};
    ui::Button btn_prev{{204, 16, 18, 16}, "<"};
    ui::Button btn_next{{222, 16, 18, 16}, ">"};

    // Row 2 (y=32..47): Active band & live audio/waterfall hint
    ui::Text txt_banner{
        {0, 32, 240, 16},
        "HORNET-1: Waterfall + Audio"};

    // Full 2D Scrolling Color Waterfall + Frequency Scale (y=48..303 -> 240 x 256!)
    ui::spectrum::WaterfallView waterfall{true};

    MessageHandlerRegistration msg_freqchg_{
        Message::ID::FreqChangeCommand,
        [this](Message* const p) {
            const auto message = static_cast<const FreqChangeCommandMessage*>(p);
            field_frequency.set_value(message->freq);
        }};
};

}  // namespace ui::external_app::ghost_spec

#endif
