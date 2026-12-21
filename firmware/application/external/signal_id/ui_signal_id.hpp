#ifndef __UI_SIGNAL_ID_HPP__
#define __UI_SIGNAL_ID_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "radio_state.hpp"
#include "receiver_model.hpp"
#include "baseband_api.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::signal_id {

static constexpr size_t NUM_BANDS = 14;

struct BandInfo {
    int64_t freq_hz;
    const char* short_name;
    const char* what_it_is;
    const char* antenna_tip;
    const char* best_app;
};

class SignalIdCanvas : public ui::Widget {
   public:
    explicit SignalIdCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}
    SignalIdCanvas(const SignalIdCanvas&) = delete;
    SignalIdCanvas& operator=(const SignalIdCanvas&) = delete;

    void paint(ui::Painter& painter) override;
    void update_state(const std::array<uint8_t, NUM_BANDS>* live,
                      const std::array<uint8_t, NUM_BANDS>* peak,
                      size_t selected,
                      size_t scanning,
                      bool held);

   private:
    const std::array<uint8_t, NUM_BANDS>* live_{nullptr};
    const std::array<uint8_t, NUM_BANDS>* peak_{nullptr};
    size_t selected_{0};
    size_t scanning_{0};
    bool held_{false};
};

class SignalIdView : public ui::View {
   public:
    explicit SignalIdView(ui::NavigationView& nav);
    ~SignalIdView();

    SignalIdView(const SignalIdView&) = delete;
    SignalIdView& operator=(const SignalIdView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "Signal ID"; }

   private:
    void tune_band(size_t idx);
    void on_channel_spectrum(const ChannelSpectrum* spectrum);
    void update_card();
    void save_report();

    ui::NavigationView& nav_;
    RxRadioState radio_state_{315000000LL, 2500000, 3072000};
    ChannelSpectrumFIFO* fifo_{nullptr};

    std::array<uint8_t, NUM_BANDS> live_{};
    std::array<uint8_t, NUM_BANDS> peak_{};
    size_t cur_scan_{0};
    size_t selected_{12};  // Start highlighted on 2.4G Wi-Fi/BLE
    size_t hottest_{12};
    uint8_t dwell_{0};
    bool held_{false};

    ui::Text txt_hdr{{0, 0, 240, 16}, "SCANNING 14 US BANDS [SAFE]"};
    ui::Text txt_what{{0, 16, 240, 16}, "Spin wheel to inspect any band"};
    ui::Text txt_tip{{0, 32, 240, 16}, "ANT: -- | APP: --"};

    SignalIdCanvas canvas{{0, 48, 240, 212}};

    ui::Button btn_hold{{2, 262, 76, 38}, "HOLD"};
    ui::Button btn_hot{{82, 262, 76, 38}, "HOTTEST"};
    ui::Button btn_save{{162, 262, 38, 38}, "LOG"};
    ui::Button btn_clr{{202, 262, 36, 38}, "CLR"};

    MessageHandlerRegistration msg_fifo_{
        Message::ID::ChannelSpectrumConfig,
        [this](const Message* const p) {
            const auto msg = *reinterpret_cast<const ChannelSpectrumConfigMessage*>(p);
            this->fifo_ = msg.fifo;
        }};

    MessageHandlerRegistration msg_frame_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            if (this->fifo_) {
                ChannelSpectrum spectrum;
                while (this->fifo_->out(spectrum)) {
                    this->on_channel_spectrum(&spectrum);
                }
            }
        }};
};

}  // namespace ui::external_app::signal_id

#endif
