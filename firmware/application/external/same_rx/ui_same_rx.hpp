/*
 * M1DKN1GHT SAME Alert - All-50-States NOAA Weather Radio SAME / EAS Monitor Header
 */
#ifndef __UI_SAME_RX_HPP__
#define __UI_SAME_RX_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "ui_receiver.hpp"
#include "ui_rssi.hpp"
#include "receiver_model.hpp"
#include "message.hpp"

#include <cstdint>
#include <cstddef>
#include <string>

namespace ui::external_app::same_rx {

struct SameEventRef {
    const char* code;
    const char* desc;
};

class SameHudWidget : public ui::Widget {
   public:
    explicit SameHudWidget(ui::Rect parent_rect) : ui::Widget{parent_rect} {}
    SameHudWidget(const SameHudWidget&) = delete;
    SameHudWidget& operator=(const SameHudWidget&) = delete;

    void paint(ui::Painter& painter) override;

    void set_state(size_t wx_idx, int32_t rf_db, bool auto_lock, bool alert_active,
                   const char* alert_kind, uint16_t alert_cnt, size_t ref_idx) {
        wx_idx_ = wx_idx;
        rf_db_ = rf_db;
        auto_lock_ = auto_lock;
        alert_active_ = alert_active;
        alert_kind_ = alert_kind;
        alert_cnt_ = alert_cnt;
        ref_idx_ = ref_idx;
        set_dirty();
    }

    void set_audio_bins(const uint8_t* bins, size_t n) {
        const size_t cnt = (n < kBins) ? n : kBins;
        for (size_t i = 0; i < cnt; ++i) bins_[i] = bins[i];
        set_dirty();
    }

   private:
    static constexpr size_t kBins = 44;
    size_t wx_idx_{6};
    int32_t rf_db_{-90};
    bool auto_lock_{false};
    bool alert_active_{false};
    const char* alert_kind_{"STANDBY - MONITORING NWS"};
    uint16_t alert_cnt_{0};
    size_t ref_idx_{0};
    uint8_t bins_[kBins]{};
};

class SameRxView : public ui::View {
   public:
    explicit SameRxView(ui::NavigationView& nav);
    ~SameRxView();
    SameRxView(const SameRxView&) = delete;
    SameRxView& operator=(const SameRxView&) = delete;

    void focus() override;
    std::string title() const override { return "SAME Alert"; }

   private:
    static constexpr size_t kNumWx = 7;

    ui::NavigationView& nav_;
    size_t wx_idx_{6};  // WX7 162.550 default
    int32_t last_rf_db_{-90};
    bool auto_scanning_{false};
    uint16_t scan_ticks_{0};
    size_t best_wx_{6};
    int32_t best_db_{-120};
    uint8_t scan_steps_{0};

    uint8_t wat_streak_{0};
    uint8_t fsk_streak_{0};
    bool alert_active_{false};
    uint16_t alert_cnt_{0};
    const char* alert_kind_{"STANDBY - MONITORING NWS"};
    size_t ref_idx_{0};

    // Row 0 (y=0..16): WX channel + LNA/VGA + VOL + RSSI
    ui::OptionsField field_wx{
        {0, 0},
        11,
        {
            {"WX1 162.400", 0},
            {"WX2 162.425", 1},
            {"WX3 162.450", 2},
            {"WX4 162.475", 3},
            {"WX5 162.500", 4},
            {"WX6 162.525", 5},
            {"WX7 162.550", 6},
        }};
    ui::LNAGainField field_lna{{92, 0}};
    ui::VGAGainField field_vga{{126, 0}};
    ui::AudioVolumeField field_vol{{160, 0}};
    ui::RSSI rssi{{204, 0, 36, 16}};

    // Row 1 (y=20..44): AUTO-LOCK NWS | CODE REF | ACK/CLR
    ui::Button btn_auto{{0, 20, 84, 24}, "AUTO NWS"};
    ui::Button btn_code{{88, 20, 76, 24}, "CODE >"};
    ui::Button btn_ack{{168, 20, 72, 24}, "ACK CLR"};

    // Main SAME / EAS HUD & Audio FFT Visualizer (y=48..302)
    SameHudWidget hud{{0, 48, 240, 254}};

    MessageHandlerRegistration msg_stats{
        Message::ID::ChannelStatistics,
        [this](const Message* const p) {
            const auto msg = *reinterpret_cast<const ChannelStatisticsMessage*>(p);
            on_rf_stats(msg.statistics);
        }};

    MessageHandlerRegistration msg_aspec{
        Message::ID::AudioSpectrum,
        [this](const Message* const p) {
            const auto msg = *reinterpret_cast<const AudioSpectrumMessage*>(p);
            if (msg.data != nullptr) on_audio_spectrum(*msg.data);
        }};

    MessageHandlerRegistration msg_tick{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            on_frame_tick();
        }};

    void tune_wx(size_t idx);
    void start_auto_lock();
    void trigger_alert(const char* kind);
    void on_rf_stats(const ChannelStatistics& stats);
    void on_audio_spectrum(const AudioSpectrum& spec);
    void on_frame_tick();
    void refresh_hud();
};

}  // namespace ui::external_app::same_rx

#endif /* __UI_SAME_RX_HPP__ */
