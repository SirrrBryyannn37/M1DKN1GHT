/*
 * ARMED-GHOST-v9 PageFeed - Live Color-Coded POCSAG Dispatch Terminal Header
 */
#ifndef __UI_PAGE_FEED_HPP__
#define __UI_PAGE_FEED_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_receiver.hpp"
#include "ui_freq_field.hpp"
#include "ui_navigation.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "pocsag.hpp"
#include "pocsag_packet.hpp"
#include "log_file.hpp"
#include "message.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace ui::external_app::page_feed {

class PagerTelemetryBar : public ui::Widget {
   public:
    explicit PagerTelemetryBar(ui::Rect parent_rect) : ui::Widget{parent_rect} {}

    void paint(ui::Painter& painter) override;

    void set_stats(uint32_t baud, uint32_t bits, uint8_t frames, bool sync, uint16_t rx_cnt);

   private:
    uint32_t baud_{0};
    uint32_t bits_{0};
    uint8_t frames_{0};
    bool sync_{false};
    uint16_t rx_cnt_{0};
};

class PageFeedView : public ui::View {
   public:
    explicit PageFeedView(ui::NavigationView& nav);
    ~PageFeedView();

    void focus() override;

    std::string title() const override { return "PageFeed RX"; }

   private:
    void apply_preset(size_t idx);
    void on_packet(const POCSAGPacketMessage* message);
    void on_stats(const POCSAGStatsMessage* stats);
    void handle_decoded(Timestamp ts, const std::string& prefix);
    void log_entry(Timestamp ts, const std::string& text);
    void toggle_scan();
    void on_tick_second();

    ui::NavigationView& nav_;
    RxRadioState radio_state_{152240000, max283x::filter::bandwidth_minimum, 3072000};
    app_settings::SettingsManager settings_{"rx_page_feed", app_settings::Mode::RX};

    pocsag::EccContainer ecc_{};
    pocsag::POCSAGState pocsag_state_{&ecc_};
    std::unique_ptr<LogFile> logger_{};
    size_t preset_idx_{0};
    bool scanning_{false};
    bool freq_editing_{false};
    uint8_t scan_sec_{0};
    uint16_t packet_cnt_{0};
    uint32_t last_baud_{0};
    uint32_t last_bits_{0};
    uint8_t last_frames_{0};
    bool last_sync_{false};
    SignalToken sig_tick_{};

    // Row 0 (y=0..15): Freq, AMP, LNA, VGA, RSSI, Volume
    ui::RxFrequencyField field_frequency{{0, 0}, nav_};
    ui::RFAmpField field_amp{{84, 0}};
    ui::LNAGainField field_lna{{102, 0}};
    ui::VGAGainField field_vga{{128, 0}};
    ui::RSSI rssi{{156, 3, 62, 10}};
    ui::AudioVolumeField field_vol{{222, 0}};

    // Row 1 (y=16..31): Regional Pager Band Presets + Baud selector
    ui::OptionsField field_preset{
        {0, 16},
        15,
        {
            {"152.240M US Pag", 0},
            {"152.840M VHF Pg", 1},
            {"157.450M Hosp  ", 2},
            {"158.700M EMS   ", 3},
            {"454.025M UHF Pg", 4},
            {"466.175M EU/US ", 5},
            {"929.612M 900Pg ", 6},
            {"931.937M NatPg ", 7},
        }};
    ui::OptionsField field_baud{
        {126, 16},
        5,
        {
            {"AUTO ", -1},
            {" 512 ", 0},
            {"1200 ", 1},
            {"2400 ", 2},
        }};
    ui::Text lbl_sq{{170, 16, 24, 16}, "SQ:"};
    ui::NumberField field_sq{{196, 16}, 2, {0, 99}, 2, ' '};

    // Live Bitstream & Sync Telemetry Bar (y=34..66 -> 232 x 32)
    PagerTelemetryBar telemetry{{4, 34, 232, 32}};

    // Color-Coded Live Pager Dispatch Feed (y=70..254 -> 240 x 184 exact 23*8px lines for clean HW scroll)
    ui::Console console{{0, 70, 240, 184}};

    // Bottom Control Deck (y=264..300)
    ui::Button btn_prev{{2, 264, 52, 36}, "< CH"};
    ui::Button btn_next{{58, 264, 52, 36}, "CH >"};
    ui::Button btn_scan{{114, 264, 68, 36}, "SCAN"};
    ui::Button btn_clr{{186, 264, 52, 36}, "CLR"};

    MessageHandlerRegistration msg_pocsag_{
        Message::ID::POCSAGPacket,
        [this](Message* const p) {
            this->on_packet(static_cast<const POCSAGPacketMessage*>(p));
        }};

    MessageHandlerRegistration msg_stats_{
        Message::ID::POCSAGStats,
        [this](Message* const p) {
            this->on_stats(static_cast<const POCSAGStatsMessage*>(p));
        }};
};

}  // namespace ui::external_app::page_feed

#endif
