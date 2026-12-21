/*
 * ARMED-GHOST-v9 SstvView - Live Full-Color SSTV Picture Receiver Header
 */
#ifndef __UI_SSTV_VIEW_HPP__
#define __UI_SSTV_VIEW_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_receiver.hpp"
#include "ui_freq_field.hpp"
#include "ui_navigation.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "sstv.hpp"
#include "bmpfile.hpp"
#include "file_path.hpp"
#include "portapack_shared_memory.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::sstv_view {

class SstvView : public ui::View {
   public:
    explicit SstvView(ui::NavigationView& nav);
    ~SstvView();

    SstvView(const SstvView&) = delete;
    SstvView& operator=(const SstvView&) = delete;

    void on_show() override;
    void focus() override;
    void paint(ui::Painter& painter) override;

    std::string title() const override { return "SstvView RX"; }

   private:
    static constexpr ui::Coord IMG_VIEW_Y = 48;
    static constexpr ui::Coord IMG_W = 240;
    static constexpr ui::Coord IMG_H = 196;
    static constexpr size_t SHARED_BYTES = 512;
    static constexpr size_t CHUNK_FLAG_IDX = SHARED_BYTES - 1;
    static constexpr size_t CHUNK_HDR_BYTES = 2;
    static constexpr uint16_t MAX_CHUNK_PX = (CHUNK_FLAG_IDX - CHUNK_HDR_BYTES) / 3;

    void apply_preset(size_t idx);
    void start_rx();
    void stop_rx();
    void on_rx_progress(uint16_t line, uint16_t total_lines);
    void on_rx_vis(uint8_t vis);
    void reset_rx_state();
    void create_rx_bmp();
    void clear_canvas();

    ui::NavigationView& nav_;
    RxRadioState radio_state_{145800000, 1750000, 3072000};
    app_settings::SettingsManager settings_{"rx_sstv_view", app_settings::Mode::RX};

    bool active_{false};
    bool paused_{false};
    bool has_drawn_lines_{false};
    bool bmp_deferred_{true};
    size_t sstv_idx_{7};  // PD120 ISS default

    uint16_t rx_w_{640};
    uint16_t rx_h_{496};
    int32_t last_draw_y_{-1};
    uint16_t pending_line_{0};
    uint8_t pending_mask_{0};
    bool pending_valid_{false};
    std::array<uint8_t, CHUNK_FLAG_IDX> chunk_{};
    std::array<uint8_t, 800 * 3> pending_rgb_{};
    ui::Color line_buf_[240]{};
    BMPFile bmp_{};
    uint16_t bmp_lines_{0};

    // Row 0 (y=0..15): Freq, AMP, LNA, VGA, RSSI, Vol
    ui::RxFrequencyField field_frequency{{0, 0}, nav_};
    ui::RFAmpField field_amp{{84, 0}};
    ui::LNAGainField field_lna{{102, 0}};
    ui::VGAGainField field_vga{{128, 0}};
    ui::RSSI rssi{{156, 3, 62, 10}};
    ui::AudioVolumeField field_vol{{222, 0}};

    // Row 1 (y=16..31): Preset + SSTV Mode
    ui::OptionsField field_preset{
        {0, 16},
        13,
        {
            {"ISS 145.800M ", 0},
            {"2m 145.500M  ", 1},
            {"20m 14.230M  ", 2},
            {"70cm 433.40M ", 3},
            {"GMRS 462.56M ", 4},
        }};
    ui::OptionsField field_mode{
        {110, 16},
        10,
        {
            {"PD120 ISS ", 7},
            {"Scottie 1 ", 0},
            {"Scottie 2 ", 1},
            {"Martin 1  ", 3},
            {"Martin 2  ", 4},
        }};
    ui::Text txt_mod{{196, 16, 44, 16}, "FM  "};

    // Row 2 (y=32..47): Status banner
    ui::Text txt_status{{0, 32, 240, 16}, "SSTV RX: AUTO-VIS READY"};

    // Live 240 x 196 Full-Color Picture Canvas at y=48..243

    // Progress bar (y=248..257)
    ui::ProgressBar progressbar{{4, 248, 232, 10}};

    // Bottom Control Deck (y=262..298)
    ui::Button btn_run{{2, 262, 92, 36}, "START RX"};
    ui::Button btn_mode{{98, 262, 72, 36}, "MODE +"};
    ui::Button btn_clr{{174, 262, 64, 36}, "CLEAR"};

    MessageHandlerRegistration msg_rx_prog_{
        Message::ID::SSTVRXProgress,
        [this](const Message* const p) {
            if (this->active_ && !this->paused_) {
                const auto msg = *reinterpret_cast<const SSTVRXProgressMessage*>(p);
                this->on_rx_progress(msg.line, msg.total_lines);
            }
        }};
};

}  // namespace ui::external_app::sstv_view

#endif
