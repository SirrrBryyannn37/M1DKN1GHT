/*
 * ARMED-GHOST-v9 PhantomSky - Interactive 2D ADS-B Flight Simulator Header
 */
#ifndef __UI_PHANTOM_SKY_HPP__
#define __UI_PHANTOM_SKY_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "adsb.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <string>

namespace ui::external_app::phantom_sky {

static constexpr size_t TRAIL_LEN = 24;

struct TrailPt {
    int16_t x;
    int16_t y;
    bool valid;
};

class FlightScopeCanvas : public ui::Widget {
   public:
    explicit FlightScopeCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}

    FlightScopeCanvas(const FlightScopeCanvas&) = delete;
    FlightScopeCanvas& operator=(const FlightScopeCanvas&) = delete;

    std::function<void(int16_t dx, int16_t dy)> on_tap_steer{};

    void paint(ui::Painter& painter) override;
    bool on_touch(const ui::TouchEvent event) override;

    void set_state(int16_t rel_x, int16_t rel_y, uint16_t heading,
                   const std::array<TrailPt, TRAIL_LEN>* trail,
                   bool tx_active, const char* callsign, int32_t alt_ft);

   private:
    int16_t rel_x_{0};
    int16_t rel_y_{0};
    uint16_t heading_{45};
    const std::array<TrailPt, TRAIL_LEN>* trail_{nullptr};
    bool tx_active_{false};
    const char* callsign_{"M1DK01  "};
    int32_t alt_ft_{24000};
};

class PhantomSkyView : public ui::View {
   public:
    explicit PhantomSkyView(ui::NavigationView& nav);
    ~PhantomSkyView();

    PhantomSkyView(const PhantomSkyView&) = delete;
    PhantomSkyView& operator=(const PhantomSkyView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;

    std::string title() const override { return "PhantomSky TX"; }

   private:
    void apply_preset(size_t idx);
    void step_flight();
    void encode_current_frames();
    void transmit_next_frame();
    void start_tx();
    void stop_tx();
    void on_frame_sync();
    void on_tick_second();
    void update_telemetry();

    ui::NavigationView& nav_;
    TxRadioState radio_state_{1'090'000'000, 6'000'000, 4'000'000};
    app_settings::SettingsManager settings_{"tx_phantom_sky", app_settings::Mode::TX};

    uint32_t icao_{0xA1B2C3u};
    char callsign_[9]{"M1DK01  "};
    uint16_t squawk_{1200};
    int32_t alt_ft_{24000};
    uint16_t speed_kt_{420};
    uint16_t heading_{45};
    uint8_t pattern_{0};  // 0:ORBIT, 1:STRAIGHT, 2:FIG-8, 3:STATIC
    float base_lat_{40.000f};
    float base_lon_{-74.200f};
    float cur_lat_{40.000f};
    float cur_lon_{-74.200f};
    int16_t rel_x_{0};
    int16_t rel_y_{0};
    uint16_t fig8_tick_{0};

    std::array<TrailPt, TRAIL_LEN> trail_{};
    size_t trail_head_{0};

    std::array<adsb::ADSBFrame, 5> frames_{};
    uint8_t frame_idx_{0};
    uint8_t tx_div_{0};
    bool tx_active_{false};
    uint8_t block_msg_hold_s_{0};
    uint32_t tx_count_{0};

    SignalToken sig_tick_{};

    // Row 0 (y=0..15): Flight Preset, Pattern, TX Gain
    ui::OptionsField field_preset{
        {0, 0},
        11,
        {
            {"M1DK01 LAB ", 0},
            {"TEST7700 EM", 1},
            {"NAVY99 PAT ", 2},
            {"SAR01 HELO ", 3},
        }};
    ui::OptionsField field_pattern{
        {92, 0},
        8,
        {
            {"ORBIT   ", 0},
            {"STRAIGHT", 1},
            {"FIGURE-8", 2},
            {"STATIC  ", 3},
        }};
    ui::Text lbl_g{{164, 0, 16, 16}, "G:"};
    ui::NumberField field_gain{{180, 0}, 2, {0, 47}, 1, ' '};
    ui::Text txt_tx{{202, 0, 38, 16}, "STBY"};

    // Row 1 (y=16..31): Altitude, Speed, Heading
    ui::Text lbl_alt{{0, 16, 32, 16}, "ALT:"};
    ui::NumberField field_alt{{32, 16}, 5, {1000, 45000}, 1000, ' '};
    ui::Text lbl_spd{{78, 16, 32, 16}, "SPD:"};
    ui::NumberField field_spd{{110, 16}, 3, {80, 650}, 20, ' '};
    ui::Text lbl_hdg{{142, 16, 32, 16}, "HDG:"};
    ui::NumberField field_hdg{{174, 16}, 3, {0, 355}, 5, '0'};

    // Interactive 2D Flight Radar Scope (y=34..202 -> 232 x 168)
    FlightScopeCanvas scope{{4, 34, 232, 168}};

    // Kinematics & Position Strip (y=206..242)
    ui::Text txt_pos{{4, 206, 232, 16}, "POS: 40.000N  74.200W | SQ:1200"};
    ui::Text txt_stat{{4, 224, 232, 16}, "FARADAY LAB - TAP TO STEER"};

    // Bottom Control Deck (y=248..298)
    ui::Button btn_reset{{4, 248, 72, 46}, "CENTER"};
    ui::Button btn_tx{{80, 248, 156, 46}, "TX ADS-B LAB"};

    MessageHandlerRegistration msg_frame_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            this->on_frame_sync();
        }};
};

}  // namespace ui::external_app::phantom_sky

#endif
