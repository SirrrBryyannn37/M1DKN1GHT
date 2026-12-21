/*
 * ARMED-GHOST-v9 SstvCast - Full-Color SSTV Image & Test-Card Transmitter Header
 */
#ifndef __UI_SSTV_CAST_HPP__
#define __UI_SSTV_CAST_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_receiver.hpp"
#include "ui_freq_field.hpp"
#include "ui_fileman.hpp"
#include "ui_navigation.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "sstv.hpp"
#include "bmpfile.hpp"
#include "file_path.hpp"
#include "message.hpp"

#include <cstdint>
#include <string>

namespace ui::external_app::sstv_cast {

class SstvCastView : public ui::View {
   public:
    explicit SstvCastView(ui::NavigationView& nav);
    ~SstvCastView();

    SstvCastView(const SstvCastView&) = delete;
    SstvCastView& operator=(const SstvCastView&) = delete;

    void focus() override;
    void paint(ui::Painter& painter) override;

    std::string title() const override { return "SstvCast TX"; }

   private:
    static constexpr ui::Coord IMG_VIEW_Y = 48;
    static constexpr ui::Coord IMG_W = 240;
    static constexpr ui::Coord IMG_H = 196;

    void apply_preset(size_t idx);
    void load_bmp_file(const std::filesystem::path& path);
    void start_tx();
    void stop_tx();
    void render_preview();
    void update_source_status();
    void fetch_source_row(uint16_t y, uint8_t* rgb320);
    void generate_card_row(uint8_t card_idx, uint16_t y, uint8_t* rgb320) const;
    void prepare_tx_scanline();

    ui::NavigationView& nav_;
    TxRadioState radio_state_{145500000, 1750000, SSTV_SAMPLERATE};
    app_settings::SettingsManager settings_{"tx_sstv_cast", app_settings::Mode::TX};

    bool active_{false};
    bool editing_freq_{false};
    bool use_bmp_{false};
    uint8_t card_idx_{0};   // 0:SMPTE, 1:GHOST, 2:GRID, 3:RAINBOW
    size_t sstv_idx_{1};    // Scottie 2 default

    BMPFile bmp_{};
    uint32_t bmp_w_{0};
    uint32_t bmp_h_{0};
    std::string bmp_name_{};
    ui::Color bmp_row_buf_[320]{};
    ui::Color line_buf_[240]{};

    sstv::sstv_scanline tx_scanline_{};
    uint8_t tx_row_rgb_[320 * 3]{};
    uint32_t tx_step_{0};
    uint8_t tx_comp_map_[3]{1, 2, 0};

    // Row 0 (y=0..15): TX Freq, TX Gain, Amp, Mod badge
    ui::TxFrequencyField field_frequency{{0, 0}, nav_};
    ui::Text lbl_g{{90, 0, 24, 16}, "TX:"};
    ui::NumberField field_gain{{114, 0}, 2, {0, 47}, 1, ' '};
    ui::Text lbl_a{{138, 0, 16, 16}, "A:"};
    ui::NumberField field_amp{{154, 0}, 1, {0, 1}, 1, ' '};
    ui::Text txt_mod{{180, 0, 58, 16}, "FM TX"};

    // Row 1 (y=16..31): Preset + SSTV RGB Mode
    ui::OptionsField field_preset{
        {0, 16},
        13,
        {
            {"2m 145.500M  ", 0},
            {"70cm 433.40M ", 1},
            {"20m 14.230M  ", 2},
            {"GMRS 462.56M ", 3},
            {"433.9M LAB   ", 4},
        }};
    ui::OptionsField field_mode{
        {110, 16},
        10,
        {
            {"Scottie 1 ", 0},
            {"Scottie 2 ", 1},
            {"Scottie DX", 2},
            {"Martin 1  ", 3},
            {"Martin 2  ", 4},
        }};
    ui::Text txt_src{{196, 16, 44, 16}, "CARD"};

    // Row 2 (y=32..47): Status banner
    ui::Text txt_status{{0, 32, 240, 16}, "CARD: SMPTE BARS"};

    // Live 240 x 196 Full-Color Preview + TX Scan Beam at y=48..243

    // Progress bar (y=248..257)
    ui::ProgressBar progressbar{{4, 248, 232, 10}};

    // Bottom Control Deck (y=262..298)
    ui::Button btn_card{{2, 262, 68, 36}, "CARD"};
    ui::Button btn_bmp{{74, 262, 68, 36}, "BMP"};
    ui::Button btn_tx{{146, 262, 92, 36}, "TX PIC"};

    MessageHandlerRegistration msg_tx_sig_{
        Message::ID::RequestSignal,
        [this](const Message* const p) {
            if (this->active_) {
                const auto msg = static_cast<const RequestSignalMessage*>(p);
                if (msg->signal == RequestSignalMessage::Signal::FillRequest) {
                    this->prepare_tx_scanline();
                }
            }
        }};
};

}  // namespace ui::external_app::sstv_cast

#endif
