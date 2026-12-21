/*
 * HORNET-1 Auto Guard - Parking-Lot RollJam / Keyfob-Jammer Alarm Header
 */
#ifndef __UI_AUTO_GUARD_HPP__
#define __UI_AUTO_GUARD_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "receiver_model.hpp"
#include "message.hpp"

#include <cstdint>
#include <string>

namespace ui::external_app::auto_guard {

class AutoGuardCanvas : public ui::Widget {
   public:
    explicit AutoGuardCanvas(ui::Rect r) : ui::Widget{r} {}
    AutoGuardCanvas(const AutoGuardCanvas&) = delete;
    AutoGuardCanvas& operator=(const AutoGuardCanvas&) = delete;

    void set_state(uint8_t p315, uint8_t pk315, uint8_t p433, uint8_t pk433,
                   bool jam315, bool jam433, uint16_t fob_clicks, uint16_t jam_events,
                   bool audio_on, bool logging) {
        p315_ = p315; pk315_ = pk315; p433_ = p433; pk433_ = pk433;
        jam315_ = jam315; jam433_ = jam433;
        fob_clicks_ = fob_clicks; jam_events_ = jam_events;
        audio_on_ = audio_on; logging_ = logging;
        set_dirty();
    }
    void paint(ui::Painter& painter) override;

   private:
    uint8_t p315_{0}, pk315_{0}, p433_{0}, pk433_{0};
    bool jam315_{false}, jam433_{false};
    uint16_t fob_clicks_{0}, jam_events_{0};
    bool audio_on_{true}, logging_{false};
};

class AutoGuardView : public ui::View {
   public:
    explicit AutoGuardView(ui::NavigationView& nav);
    ~AutoGuardView();

    AutoGuardView(const AutoGuardView&) = delete;
    AutoGuardView& operator=(const AutoGuardView&) = delete;

    void focus() override;
    std::string title() const override { return "Auto Guard"; }

   private:
    ui::NavigationView& nav_;
    uint8_t idx_{0};
    uint8_t settle_{0};
    uint8_t p_[2]{0, 0};
    uint8_t pk_[2]{0, 0};
    uint8_t flr_[2]{20, 20};
    uint8_t streak_[2]{0, 0};
    bool jam_[2]{false, false};
    uint16_t fob_clicks_{0};
    uint16_t jam_events_{0};
    bool audio_on_{true};
    bool logging_{false};

    AutoGuardCanvas canvas{{0, 0, 240, 256}};
    ui::Button btn_aud{{4, 260, 76, 38}, "ALARM ON"};
    ui::Button btn_log{{84, 260, 76, 38}, "SAVE"};
    ui::Button btn_clr{{164, 260, 72, 38}, "CLR"};

    MessageHandlerRegistration msg_rssi_{
        Message::ID::RSSIStatistics,
        [this](const Message* const p) {
            const auto msg = static_cast<const RSSIStatisticsMessage*>(p);
            on_rssi(msg->statistics);
        }};

    void on_rssi(const RSSIStatistics& st);
    void refresh();
};

}  // namespace ui::external_app::auto_guard

#endif
