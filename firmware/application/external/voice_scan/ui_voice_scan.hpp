#ifndef __UI_VOICE_SCAN_HPP__
#define __UI_VOICE_SCAN_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "radio_state.hpp"
#include "receiver_model.hpp"
#include "baseband_api.hpp"
#include "message.hpp"
#include "rtc_time.hpp"

#include <cstdint>
#include <string>

namespace ui::external_app::voice_scan {

struct VoiceCh {
    int64_t freq_hz;
    uint8_t group;   // 0=RETAIL/SEC, 1=WALKIES, 2=WEATHER, 3=MARINE, 4=AIRPORT, 5=HAM
    bool is_am;
    const char* name;
    const char* desc;
};

class VoiceHudCanvas : public ui::Widget {
   public:
    explicit VoiceHudCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}
    VoiceHudCanvas(const VoiceHudCanvas&) = delete;
    VoiceHudCanvas& operator=(const VoiceHudCanvas&) = delete;

    void paint(ui::Painter& painter) override;
    void set_state(const VoiceCh* ch, uint8_t grp, uint8_t sig_pct, uint8_t sq,
                   bool scanning, bool voice_open, size_t pos, size_t total, uint8_t anim = 0);

   private:
    const VoiceCh* ch_{nullptr};
    uint8_t grp_{0};
    uint8_t sig_pct_{0};
    uint8_t sq_{25};
    bool scanning_{true};
    bool voice_open_{false};
    size_t pos_{0};
    size_t total_{1};
    uint8_t anim_{0};
};

class VoiceScanView : public ui::View {
   public:
    explicit VoiceScanView(ui::NavigationView& nav);
    ~VoiceScanView();

    VoiceScanView(const VoiceScanView&) = delete;
    VoiceScanView& operator=(const VoiceScanView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "Voice Scan"; }

   private:
    void select_group(uint8_t g);
    void ensure_bb(bool want_am);
    void tune_current();
    void step_next(int dir);
    void on_stats(const ChannelStatistics& st);
    void on_tick();

    ui::NavigationView& nav_;
    RxRadioState radio_state_{154570000LL, 1750000, 3072000};

    uint8_t group_{0};
    size_t grp_indices_[16]{};
    size_t grp_count_{0};
    size_t pos_{0};

    bool bb_loaded_{false};
    bool cur_am_{false};
    bool scanning_{true};
    bool voice_open_{false};
    uint8_t squelch_{28};
    uint8_t sig_pct_{0};
    uint8_t hold_ticks_{0};
    uint8_t frame_div_{0};
    uint8_t anim_step_{0};

    VoiceHudCanvas hud{{0, 0, 240, 258}};

    ui::Button btn_band{{2, 262, 54, 38}, "GROUP"};
    ui::Button btn_scan{{58, 262, 54, 38}, "HOLD"};
    ui::Button btn_skip{{114, 262, 44, 38}, "SKIP"};
    ui::Button btn_sqd{{160, 262, 38, 38}, "SQ-"};
    ui::Button btn_squ{{200, 262, 38, 38}, "SQ+"};

    MessageHandlerRegistration msg_stats_{
        Message::ID::ChannelStatistics,
        [this](const Message* const p) {
            const auto msg = *reinterpret_cast<const ChannelStatisticsMessage*>(p);
            this->on_stats(msg.statistics);
        }};

    MessageHandlerRegistration msg_frame_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            if (++this->frame_div_ >= 12) {  // ~5 Hz snappy channel hop
                this->frame_div_ = 0;
                this->on_tick();
            }
        }};
};

}  // namespace ui::external_app::voice_scan

#endif
