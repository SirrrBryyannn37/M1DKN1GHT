/*
 * ARMED-GHOST-v9 PulseForge - Interactive Sub-GHz Waveform Forge Header
 */
#ifndef __UI_PULSE_FORGE_HPP__
#define __UI_PULSE_FORGE_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_freq_field.hpp"
#include "ui_transmitter.hpp"
#include "ui_fileman.hpp"
#include "ui_navigation.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "ook_file.hpp"
#include "flipper_subfile.hpp"
#include "file_path.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <string>

namespace ui::external_app::pulse_forge {

static constexpr size_t NUM_BITS = 64;

class PulseCanvas : public ui::Widget {
   public:
    explicit PulseCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}

    PulseCanvas(const PulseCanvas&) = delete;
    PulseCanvas& operator=(const PulseCanvas&) = delete;

    std::function<void(size_t bit_idx)> on_toggle_bit{};

    void paint(ui::Painter& painter) override;
    bool on_touch(const ui::TouchEvent event) override;

    void set_bits(const std::array<uint8_t, NUM_BITS>* bits, size_t active_len, size_t cursor, bool tx_active);

   private:
    const std::array<uint8_t, NUM_BITS>* bits_{nullptr};
    size_t active_len_{NUM_BITS};
    size_t cursor_{0};
    bool tx_active_{false};
};

class PulseForgeView : public ui::View {
   public:
    explicit PulseForgeView(ui::NavigationView& nav);
    ~PulseForgeView();

    PulseForgeView(const PulseForgeView&) = delete;
    PulseForgeView& operator=(const PulseForgeView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;

    std::string title() const override { return "PulseForge TX"; }

   private:
    void load_template(size_t idx);
    void load_sub_file(const std::filesystem::path& path);
    void save_ook_preset();
    void toggle_bit(size_t idx);
    void invert_bits();
    void shift_bits();
    void start_tx();
    void stop_tx();
    void on_tx_progress(uint32_t progress, bool done);
    void refresh_ui();

    ui::NavigationView& nav_;
    TxRadioState radio_state_{433920000, 1750000, 2280000};
    app_settings::SettingsManager settings_{
        "tx_pulse_forge", app_settings::Mode::TX};

    std::array<uint8_t, NUM_BITS> bits_{};
    size_t bit_len_{NUM_BITS};
    size_t cursor_{0};
    bool is_tx_{false};
    ook_file_data ook_data_{};

    // Row 0 (y=0..15): TX Frequency + Compact TX Gain/Amp
    ui::TxFrequencyField field_frequency{{0, 0}, nav_};
    ui::TransmitterView2 tx_view{{11 * 8, 0}, true};

    // Row 1 (y=16..31): Template, Symbol Rate (sym/s), Repeat
    ui::OptionsField field_template{
        {0, 16},
        10,
        {
            {"EV1527 24b", 0},
            {"PT2262 OOK", 1},
            {"CAL 101010", 2},
            {"SYNC BURST", 3},
            {"CHIRP STEP", 4},
        }};
    ui::Text lbl_rate{{86, 16, 24, 16}, "SR:"};
    ui::NumberField field_rate{{110, 16}, 4, {100, 8000}, 100, ' '};
    ui::Text lbl_rep{{150, 16, 24, 16}, "RP:"};
    ui::NumberField field_repeat{{174, 16}, 2, {1, 30}, 1, ' '};
    ui::Text txt_tx_badge{{200, 16, 40, 16}, "STBY"};

    // Row 2 (y=32..47): Live HEX readout
    ui::Text txt_hex{{0, 32, 240, 16}, "HEX: 0000000000000000"};

    // Interactive 64-bit Square-Wave Editor Canvas (y=48..175 -> 240 x 128)
    PulseCanvas canvas{{0, 48, 240, 128}};

    // Progress bar + Status (y=179..211)
    ui::ProgressBar progressbar{{4, 179, 232, 12}};
    ui::Text txt_status{{4, 194, 232, 16}, "TAP WAVEFORM TO FLIP BITS"};

    // Bottom 2-row Control Deck (y=214..298)
    ui::Button btn_load{{2, 214, 56, 36}, "LOAD"};
    ui::Button btn_inv{{62, 214, 54, 36}, "INV"};
    ui::Button btn_shift{{120, 214, 56, 36}, "SHIFT"};
    ui::Button btn_save{{180, 214, 58, 36}, "SAVE"};

    ui::Button btn_tx{{2, 256, 98, 42}, "TX BURST"};
    ui::Button btn_315{{104, 256, 42, 42}, "315"};
    ui::Button btn_433{{150, 256, 42, 42}, "433"};
    ui::Button btn_915{{196, 256, 42, 42}, "915"};

    MessageHandlerRegistration msg_tx_progress_{
        Message::ID::TXProgress,
        [this](const Message* const p) {
            const auto msg = *reinterpret_cast<const TXProgressMessage*>(p);
            this->on_tx_progress(msg.progress, msg.done);
        }};
};

}  // namespace ui::external_app::pulse_forge

#endif
