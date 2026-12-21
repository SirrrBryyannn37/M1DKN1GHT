/*
 * M1DKN1GHT Emergency Hub - All-50-States Emergency RF Receiver Header
 */
#ifndef __UI_EMG_HUB_HPP__
#define __UI_EMG_HUB_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "ui_receiver.hpp"
#include "ui_freq_field.hpp"
#include "ui_rssi.hpp"
#include "ui_channel.hpp"
#include "receiver_model.hpp"
#include "message.hpp"

#include <cstdint>
#include <cstddef>
#include <string>

namespace ui::external_app::emg_hub {

enum EmgCategory : uint8_t {
    CAT_ALL = 0,
    CAT_NOAA = 1,
    CAT_GUARD = 2,
    CAT_INTEROP = 3,
    CAT_OFFGRID = 4,
};

struct EmgPreset {
    const char* name;      // <= 15 chars
    const char* role;      // <= 28 chars field note
    int64_t freq_hz;
    uint8_t cat;           // EmgCategory (1..4)
    bool is_am;            // true = AM, false = NFM
};

class EmgHudCanvas : public ui::Widget {
   public:
    EmgHudCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}
    EmgHudCanvas(const EmgHudCanvas&) = delete;
    EmgHudCanvas& operator=(const EmgHudCanvas&) = delete;

    void paint(ui::Painter& painter) override;

    void set_channel(const EmgPreset& preset, size_t idx, size_t total,
                     bool scanning, bool locked, int32_t db) {
        preset_ = &preset;
        idx_ = idx;
        total_ = total;
        scanning_ = scanning;
        locked_ = locked;
        last_db_ = db;
        set_dirty();
    }

    void push_db(int32_t db) {
        last_db_ = db;
        hist_[hist_head_] = db;
        hist_head_ = (hist_head_ + 1) % kHistLen;
        set_dirty();
    }

    void set_sos(bool active, bool lit) {
        sos_active_ = active;
        sos_lit_ = lit;
        set_dirty();
    }

   private:
    static constexpr size_t kHistLen = 44;
    const EmgPreset* preset_{nullptr};
    size_t idx_{0};
    size_t total_{0};
    bool scanning_{false};
    bool locked_{false};
    bool sos_active_{false};
    bool sos_lit_{false};
    int32_t last_db_{-90};
    int32_t hist_[kHistLen]{};
    size_t hist_head_{0};
};

class EmgHubView : public ui::View {
   public:
    explicit EmgHubView(ui::NavigationView& nav);
    ~EmgHubView();

    void focus() override;
    std::string title() const override { return "Emergency"; }

   private:
    static constexpr size_t kNumPresets = 32;

    ui::NavigationView& nav_;
    uint8_t active_cat_{CAT_ALL};
    size_t filtered_idx_[kNumPresets]{};
    size_t filtered_cnt_{0};
    size_t cur_pos_{0};
    bool cur_is_am_{false};
    bool bb_loaded_{false};

    bool scanning_{false};
    bool sig_locked_{false};
    uint16_t scan_ticks_{0};
    uint16_t hold_ticks_{0};
    int32_t last_max_db_{-90};

    bool sos_mode_{false};
    uint16_t sos_ticks_{0};
    uint8_t sos_step_{0};

    // Row 0 (y=0..16): Category + Frequency + RX-ONLY badge
    ui::OptionsField field_cat{
        {0, 0},
        7,
        {
            {"ALL 50", CAT_ALL},
            {"NOAA WX", CAT_NOAA},
            {"GUARD", CAT_GUARD},
            {"INTEROP", CAT_INTEROP},
            {"OFFGRID", CAT_OFFGRID},
        }};

    ui::RxFrequencyField field_freq{
        {60, 0},
        nav_};

    ui::Text txt_rxonly{
        {172, 0, 68, 16},
        "RX-ONLY"};

    // Row 1 (y=18..34): LNA, VGA, SQ, VOL, RSSI
    ui::LNAGainField field_lna{{0, 18}};
    ui::VGAGainField field_vga{{34, 18}};

    ui::Text lbl_sq{{68, 18, 24, 16}, "SQ"};
    ui::NumberField field_sq{
        {92, 18},
        2,
        {0, 99},
        2,
        ' '};

    ui::AudioVolumeField field_vol{{112, 18}};
    ui::RSSI rssi{{162, 18, 78, 16}};

    // Row 2 (y=38..58): Prev / Preset dropdown / Next
    ui::Button btn_prev{{0, 38, 28, 20}, "<"};
    ui::OptionsField field_preset{{32, 40}, 22, {}};
    ui::Button btn_next{{212, 38, 28, 20}, ">"};

    // Row 3 (y=62..86): SCAN | NOAA AUTO | VISUAL SOS
    ui::Button btn_scan{{0, 62, 76, 24}, "SCAN"};
    ui::Button btn_noaa{{80, 62, 80, 24}, "NOAA WX"};
    ui::Button btn_sos{{164, 62, 76, 24}, "SOS LED"};

    // Main Tactical HUD & Signal Graph (y=90..302)
    EmgHudCanvas hud{{0, 90, 240, 212}};

    MessageHandlerRegistration msg_handler_stats{
        Message::ID::ChannelStatistics,
        [this](const Message* const p) {
            const auto msg = *reinterpret_cast<const ChannelStatisticsMessage*>(p);
            on_stats(msg.statistics);
        }};

    MessageHandlerRegistration msg_handler_tick{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            on_frame_tick();
        }};

    void rebuild_category(uint8_t cat, bool auto_apply);
    void apply_pos(size_t pos);
    void ensure_baseband(bool want_am);
    void step_pos(int32_t delta);
    void toggle_scan(bool enable);
    void toggle_sos();
    void on_stats(const ChannelStatistics& stats);
    void on_frame_tick();
};

}  // namespace ui::external_app::emg_hub

#endif /* __UI_EMG_HUB_HPP__ */
