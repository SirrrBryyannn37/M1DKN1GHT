/*
 * ARMED-GHOST-v8 SatImage - Live Weather Satellite False-Color Imager Header
 */
#ifndef __UI_SAT_IMAGE_HPP__
#define __UI_SAT_IMAGE_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "ui_receiver.hpp"
#include "ui_freq_field.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "bmpfile.hpp"
#include "file_path.hpp"
#include "message.hpp"

#include <cstdint>
#include <string>

namespace ui::external_app::sat_image {

static constexpr uint16_t APT_LINE_WIDTH = 2080;
static constexpr ui::Coord CANVAS_VIEW_Y = 48;
static constexpr ui::Coord CANVAS_HEIGHT = 216;

enum class SatPalette : uint8_t {
    RAW_GRAY = 0,
    IR_THERM = 1,
    MSA_EARTH = 2,
};

class SatImageView : public ui::View {
   public:
    explicit SatImageView(ui::NavigationView& nav);
    ~SatImageView();

    void on_show() override;
    void focus() override;
    void paint(ui::Painter& painter) override;

    std::string title() const override { return "SatImage RX"; }

   private:
    ui::Color colorize_apt(uint8_t px) const;
    void apply_satellite(size_t idx);
    void clear_canvas();
    void toggle_bmp_record();
    void on_status(const NoaaAptRxStatusDataMessage& msg);
    void on_image(const NoaaAptRxImageDataMessage& msg);

    bool stopping_{false};
    bool paused_{false};
    bool has_drawn_lines_{false};
    SatPalette palette_{SatPalette::IR_THERM};
    uint16_t line_num_{0};
    uint16_t total_lines_{0};
    uint16_t line_in_part_{0};
    ui::Color line_buffer_[240]{};
    ui::Color cursor_line_[240]{};

    BMPFile bmp_{};
    ui::NavigationView& nav_;
    RxRadioState radio_state_{};
    app_settings::SettingsManager settings_{
        "rx_sat_image", app_settings::Mode::RX};

    // Row 0 (y=0..15): Freq, AMP, LNA, VGA, RSSI, Volume
    ui::RxFrequencyField field_frequency{
        {0, 0},
        nav_};
    ui::RFAmpField field_rf_amp{
        {84, 0}};
    ui::LNAGainField field_lna{
        {102, 0}};
    ui::VGAGainField field_vga{
        {128, 0}};
    ui::RSSI rssi{
        {156, 3, 62, 10}};
    ui::AudioVolumeField field_volume{
        {222, 0}};

    // Row 1 (y=16..31): Satellite preset & Color palette
    ui::OptionsField field_sat{
        {0, 16},
        16,
        {
            {"NOAA-19 137.100 ", 137100000},
            {"NOAA-15 137.620 ", 137620000},
            {"NOAA-18 137.912 ", 137912500},
            {"METEOR  137.900 ", 137900000},
            {"WX-TEST 162.550 ", 162550000},
        }};
    ui::OptionsField field_palette{
        {134, 16},
        12,
        {
            {"PAL:IR-HEAT ", 1},
            {"PAL:MSA-BLUE", 2},
            {"PAL:RAW-GRAY", 0},
        }};

    // Row 2 (y=32..47): Live sync & line counter banner
    ui::Text txt_status{
        {0, 32, 152, 16},
        "WAIT APT SYNC..."};
    ui::Text txt_lines{
        {154, 32, 86, 16},
        "LINES: 0000"};

    // Live Scanline Canvas sits at view y = 48..263 (240 x 216 px)

    // Bottom Control Deck (y=268..300)
    ui::Button btn_rec{
        {4, 268, 114, 32},
        "REC BMP"};
    ui::Button btn_clear{
        {122, 268, 114, 32},
        "CLEAR IMG"};

    MessageHandlerRegistration message_handler_stats_{
        Message::ID::NoaaAptRxStatusData,
        [this](const Message* const p) {
            if (stopping_ || paused_) return;
            const auto message = *reinterpret_cast<const NoaaAptRxStatusDataMessage*>(p);
            on_status(message);
        }};

    MessageHandlerRegistration message_handler_image_{
        Message::ID::NoaaAptRxImageData,
        [this](const Message* const p) {
            if (stopping_ || paused_) return;
            const auto message = *reinterpret_cast<const NoaaAptRxImageDataMessage*>(p);
            on_image(message);
        }};
};

}  // namespace ui::external_app::sat_image

#endif
