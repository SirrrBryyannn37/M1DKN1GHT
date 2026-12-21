/*
 * GH0STD34D CCTV Vision - Live Wireless Analog CCTV & FPV Video Receiver Header
 */
#ifndef __UI_CAM_VISION_HPP__
#define __UI_CAM_VISION_HPP__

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
#include "file.hpp"
#include "bmp.hpp"

#include <cstdint>
#include <cstddef>
#include <memory>
#include <string>

namespace ui::external_app::cam_vision {

enum class CamPalette : uint8_t {
    BW = 0,
    NVG = 1,
    FLIR = 2,
    INV = 3,
};

enum class CctvBand : uint8_t {
    ALL = 0,
    B24G = 1,
    B12G = 2,
    B900M = 3,
    TV_COAX = 4,
    B58G = 5,
    COUNT = 6,
};

struct CamChannelPreset {
    const char* name;
    int64_t freq_hz;
    CctvBand band;
};

class CamRasterWidget : public ui::Widget {
   public:
    explicit CamRasterWidget(ui::Rect parent_rect);

    void on_show() override;
    void on_hide() override;
    void paint(ui::Painter& painter) override;

    void set_palette(CamPalette p);
    void set_hsync(uint8_t hs) { x_corr_ = (hs > 127) ? 127 : hs; }
    void set_paused(bool paused) { paused_ = paused; }
    void clear_screen();

    void arm_snapshot();
    bool consume_snap_result(std::string& out_msg);

    void on_channel_spectrum(const ChannelSpectrum& spectrum);
    uint8_t last_contrast() const { return last_contrast_; }

   private:
    ui::Color compute_palette_color(uint8_t luma) const;
    void rebuild_palette_lut();
    void render_scaled_line(const uint8_t* src128, ui::Coord y_abs, bool record_row);
    bool begin_bmp_file();
    void finish_bmp_file(bool ok);

    uint8_t window_buffer_[384]{};
    ui::Color line_buffer_[240]{};
    ui::Color palette_lut_[256]{};

    uint32_t batch_idx_{0};
    uint8_t x_corr_{10};
    uint8_t last_contrast_{0};
    CamPalette palette_{CamPalette::BW};
    bool paused_{false};

    bool snap_armed_{false};
    bool snap_recording_{false};
    bool snap_done_flag_{false};
    std::string snap_status_{};
    std::unique_ptr<File> snap_file_{};
    std::unique_ptr<uint8_t[]> bmp_row_{};
};

class CamVisionView : public ui::View {
   public:
    explicit CamVisionView(ui::NavigationView& nav);
    ~CamVisionView();

    CamVisionView(const CamVisionView&) = delete;
    CamVisionView& operator=(const CamVisionView&) = delete;

    void on_show() override;
    void on_hide() override;
    void focus() override;

    std::string title() const override { return "CCTV Vision"; }

   private:
    static constexpr size_t NUM_PRESETS = 48;

    void select_preset(size_t idx);
    void step_preset(int32_t delta);
    void cycle_band();
    void toggle_scan();
    void update_status_line(const std::string& extra = "");
    void on_frame_sync();
    bool preset_matches_band(size_t idx) const;
    const char* band_label() const;

    ui::NavigationView& nav_;
    RxRadioState radio_state_{};
    app_settings::SettingsManager settings_{
        "rx_cam_vision", app_settings::Mode::RX};

    size_t preset_idx_{0};
    CctvBand active_band_{CctvBand::ALL};
    bool scanning_{false};
    uint16_t scan_ticks_{0};
    uint8_t lock_hits_{0};
    uint32_t frame_counter_{0};
    bool freq_editing_{false};
    ChannelSpectrumFIFO* channel_fifo_{nullptr};

    // Row 0 (y=0..15): Freq, AMP, LNA, VGA, RSSI
    ui::RxFrequencyField field_frequency{
        {0, 0},
        nav_};
    ui::RFAmpField field_amp{
        {84, 0}};
    ui::LNAGainField field_lna{
        {102, 0}};
    ui::VGAGainField field_vga{
        {128, 0}};
    ui::RSSI rssi{
        {158, 3, 80, 10}};

    // Row 1 (y=16..31): Camera channel preset, Palette, H-Sync, State
    ui::OptionsField field_preset{
        {0, 16},
        13,
        {}};
    ui::OptionsField field_palette{
        {108, 16},
        4,
        {{"BW  ", 0},
         {"NVG ", 1},
         {"FLIR", 2},
         {"INV ", 3}}};
    ui::Text lbl_hsync{
        {146, 16, 24, 16},
        "HS:"};
    ui::NumberField field_hsync{
        {172, 16},
        3,
        {0, 127},
        1,
        ' '};
    ui::Text txt_fps{
        {202, 16, 38, 16},
        "LIVE"};

    // Row 2 (y=32..47): Channel info, band & lock/snapshot status bar
    ui::Text txt_status{
        {0, 32, 240, 16},
        "CCTV Vision: Wireless Analog RX"};

    // Video Raster Canvas (y=48..255 -> 240x208 full width)
    CamRasterWidget raster{
        {0, 48, 240, 208}};

    // Bottom Tactical Control Deck (y=260..300 -> 5 crisp buttons)
    ui::Button btn_band{
        {2, 260, 46, 40},
        "ALL"};
    ui::Button btn_prev{
        {50, 260, 44, 40},
        "<CH"};
    ui::Button btn_next{
        {96, 260, 44, 40},
        "CH>"};
    ui::Button btn_scan{
        {142, 260, 48, 40},
        "SCAN"};
    ui::Button btn_snap{
        {192, 260, 46, 40},
        "SNAP"};

    MessageHandlerRegistration msg_spec_cfg_{
        Message::ID::ChannelSpectrumConfig,
        [this](const Message* const p) {
            const auto message = *reinterpret_cast<const ChannelSpectrumConfigMessage*>(p);
            this->channel_fifo_ = message.fifo;
        }};

    MessageHandlerRegistration msg_frame_sync_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            this->on_frame_sync();
        }};

    MessageHandlerRegistration msg_freqchg_{
        Message::ID::FreqChangeCommand,
        [this](const Message* const p) {
            const auto message = static_cast<const FreqChangeCommandMessage*>(p);
            field_frequency.set_value(message->freq);
        }};
};

}  // namespace ui::external_app::cam_vision

#endif
