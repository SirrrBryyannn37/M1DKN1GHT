/*
 * M1DKN1GHT SubGHz RTX - Live Sub-GHz Sniff + GPS Tag + Clone / Fuzz Lab Transceiver Header
 */
#ifndef __UI_SUBGHZ_RTX_HPP__
#define __UI_SUBGHZ_RTX_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "receiver_model.hpp"
#include "transmitter_model.hpp"
#include "ook_file.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <cstddef>
#include <string>

namespace ui::external_app::subghz_rtx {

static constexpr size_t MAX_CAP = 10;

struct SubCap {
    bool used{false};
    uint8_t proto{0};
    uint16_t bits{24};
    uint64_t data{0};
    int64_t freq_hz{433920000LL};
    uint16_t hits{0};
    float lat{0.0f};
    float lon{0.0f};
    bool has_gps{false};
};

class SubGhzRtxCanvas : public ui::Widget {
   public:
    explicit SubGhzRtxCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}
    SubGhzRtxCanvas(const SubGhzRtxCanvas&) = delete;
    SubGhzRtxCanvas& operator=(const SubGhzRtxCanvas&) = delete;

    void paint(ui::Painter& painter) override;

    void set_state(const std::array<SubCap, MAX_CAP>* caps, size_t cnt, size_t sel,
                   int64_t freq_hz, bool fm_mod, bool tx_live, bool armed,
                   uint32_t rx_cnt, uint32_t tx_cnt, const char* msg, bool err) {
        caps_ = caps;
        cnt_ = cnt;
        sel_ = sel;
        freq_hz_ = freq_hz;
        fm_mod_ = fm_mod;
        tx_live_ = tx_live;
        armed_ = armed;
        rx_cnt_ = rx_cnt;
        tx_cnt_ = tx_cnt;
        msg_ = msg;
        err_ = err;
        set_dirty();
    }

   private:
    const std::array<SubCap, MAX_CAP>* caps_{nullptr};
    size_t cnt_{0};
    size_t sel_{0};
    int64_t freq_hz_{433920000LL};
    bool fm_mod_{false};
    bool tx_live_{false};
    bool armed_{false};
    uint32_t rx_cnt_{0};
    uint32_t tx_cnt_{0};
    const char* msg_{"SNIFFING SUB-GHZ -> TAP CLONE/FUZ"};
    bool err_{false};
};

class SubGhzRtxView : public ui::View {
   public:
    explicit SubGhzRtxView(ui::NavigationView& nav);
    ~SubGhzRtxView();
    SubGhzRtxView(const SubGhzRtxView&) = delete;
    SubGhzRtxView& operator=(const SubGhzRtxView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "NL SubG RTX"; }

   private:
    void seed_lab_presets();
    void load_home_gps();
    void stop_radio();
    void enter_rx();
    void tx_selected(uint64_t delta_add);
    void on_subghz(const SubGhzDDataMessage* msg);
    void on_gps(const GPSPosDataMessage* msg);
    void on_tx_progress(bool done);
    void log_cap_csv(const SubCap& c);
    void refresh();

    ui::NavigationView& nav_;
    std::array<SubCap, MAX_CAP> caps_{};
    size_t cnt_{0};
    size_t sel_{0};
    size_t preset_idx_{3};  // 433.92 MHz
    int64_t freq_hz_{433920000LL};
    bool fm_mod_{false};
    bool tx_live_{false};
    uint32_t rx_cnt_{0};
    uint32_t tx_cnt_{0};
    float my_lat_{0.0f};
    float my_lon_{0.0f};
    bool has_live_gps_{false};
    bool has_home_gps_{false};
    const char* msg_{"RX LIVE | SPIN=SELECT | CLONE=TX"};
    bool err_{false};

    SubGhzRtxCanvas canvas{{0, 0, 240, 260}};

    ui::Button btn_band{{2, 262, 46, 40}, "433M"};
    ui::Button btn_mod{{50, 262, 42, 40}, "AM"};
    ui::Button btn_clone{{94, 262, 52, 40}, "CLONE"};
    ui::Button btn_fuzz{{148, 262, 48, 40}, "FUZ+1"};
    ui::Button btn_clr{{198, 262, 40, 40}, "CLR"};

    MessageHandlerRegistration msg_subghz_{
        Message::ID::SubGhzDData,
        [this](const Message* const p) {
            this->on_subghz(static_cast<const SubGhzDDataMessage*>(p));
        }};

    MessageHandlerRegistration msg_gps_{
        Message::ID::GPSPosData,
        [this](const Message* const p) {
            this->on_gps(static_cast<const GPSPosDataMessage*>(p));
        }};

    MessageHandlerRegistration msg_txp_{
        Message::ID::TXProgress,
        [this](const Message* const p) {
            const auto* m = static_cast<const TXProgressMessage*>(p);
            this->on_tx_progress(m->done);
        }};
};

}  // namespace ui::external_app::subghz_rtx

#endif
