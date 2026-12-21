/*
 * ARMED-GHOST-v9 MouseScope - Live 2.4 GHz NRF24 Channel Heatmap & Sniffer Header
 */
#ifndef __UI_MOUSE_SCOPE_HPP__
#define __UI_MOUSE_SCOPE_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_receiver.hpp"
#include "ui_freq_field.hpp"
#include "ui_navigation.hpp"
#include "app_settings.hpp"
#include "radio_state.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::mouse_scope {

static constexpr size_t NRF_CH_MAX = 84;  // 2400..2483 MHz ISM

class NrfHeatmapCanvas : public ui::Widget {
   public:
    explicit NrfHeatmapCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}

    NrfHeatmapCanvas(const NrfHeatmapCanvas&) = delete;
    NrfHeatmapCanvas& operator=(const NrfHeatmapCanvas&) = delete;

    void paint(ui::Painter& painter) override;

    void set_state(const std::array<uint16_t, NRF_CH_MAX>* hits, uint8_t cur_ch, bool scanning);

   private:
    const std::array<uint16_t, NRF_CH_MAX>* hits_{nullptr};
    uint8_t cur_ch_{0};
    bool scanning_{true};
};

class MouseScopeView : public ui::View {
   public:
    explicit MouseScopeView(ui::NavigationView& nav);
    ~MouseScopeView();

    MouseScopeView(const MouseScopeView&) = delete;
    MouseScopeView& operator=(const MouseScopeView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;

    std::string title() const override { return "MouseScope NRF"; }

   private:
    void set_channel(uint8_t ch);
    void on_data(uint32_t value, bool is_data);
    void on_frame_sync();
    void toggle_scan();
    void clear_all();

    ui::NavigationView& nav_;
    RxRadioState radio_state_{2402000000, 4000000, 4000000, ReceiverModel::Mode::WidebandFMAudio};
    app_settings::SettingsManager settings_{"rx_mouse_scope", app_settings::Mode::RX};

    std::array<uint16_t, NRF_CH_MAX> ch_hits_{};
    uint8_t cur_ch_{2};
    bool scanning_{true};
    bool freq_editing_{false};
    uint8_t scan_div_{0};
    uint32_t total_pkts_{0};
    bool in_addr_{false};
    std::string cur_addr_{};
    std::string cur_data_{};

    // Row 0 (y=0..15): Freq, AMP, LNA, VGA, RSSI
    ui::RxFrequencyField field_frequency{{0, 0}, nav_};
    ui::RFAmpField field_amp{{84, 0}};
    ui::LNAGainField field_lna{{102, 0}};
    ui::VGAGainField field_vga{{128, 0}};
    ui::RSSI rssi{{158, 2, 80, 5}};
    ui::Channel channel{{158, 9, 80, 5}};

    // Row 1 (y=16..31): Live channel & hit status
    ui::Text txt_hdr{{0, 16, 240, 16}, "NRF CH:02 (2402M) PKT:0000"};

    // 2.4 GHz 84-Channel Live Activity Heatmap (y=34..138 -> 232 x 104)
    NrfHeatmapCanvas heatmap{{4, 34, 232, 104}};

    // Decoded Address / Payload Live Console (y=142..258 -> 232 x 116)
    ui::Console console{{4, 142, 232, 116}};

    // Bottom Control Deck (y=262..298)
    ui::Button btn_prev{{2, 262, 52, 36}, "< CH"};
    ui::Button btn_next{{58, 262, 52, 36}, "CH >"};
    ui::Button btn_scan{{114, 262, 68, 36}, "HOLD"};
    ui::Button btn_clr{{186, 262, 52, 36}, "CLR"};

    MessageHandlerRegistration msg_afsk_{
        Message::ID::AFSKData,
        [this](Message* const p) {
            const auto msg = static_cast<const AFSKDataMessage*>(p);
            this->on_data(msg->value, msg->is_data);
        }};

    MessageHandlerRegistration msg_frame_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            this->on_frame_sync();
        }};
};

}  // namespace ui::external_app::mouse_scope

#endif
