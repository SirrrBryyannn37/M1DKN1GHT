/*
 * M1DKN1GHT TX Forge - Multi-Waveform Programmable Lab Transmitter & Live RX Monitor RTX Header
 */
#ifndef __UI_TX_FORGE_HPP__
#define __UI_TX_FORGE_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "receiver_model.hpp"
#include "transmitter_model.hpp"
#include "ook_file.hpp"
#include "message.hpp"
#include "file.hpp"

#include <array>
#include <cstdint>
#include <cstddef>
#include <string>

namespace ui::external_app::tx_forge {

static constexpr size_t NUM_PROFILES = 6;
static constexpr size_t BAR_CNT = 28;

enum class ForgeWave : uint8_t {
    CW_CARRIER = 0,
    FM_TONE = 1,
    AM_TONE = 2,
    NOISE_BENCH = 3,
    OOK_24BIT = 4,
    COUNT = 5,
};

class TxForgeCanvas : public ui::Widget {
   public:
    explicit TxForgeCanvas(ui::Rect r) : ui::Widget{r} {}
    TxForgeCanvas(const TxForgeCanvas&) = delete;
    TxForgeCanvas& operator=(const TxForgeCanvas&) = delete;

    void set_state(int64_t freq_hz, const char* prof_name, ForgeWave wave,
                   uint32_t tone_hz, uint32_t ook_code, uint8_t gain_db,
                   bool tx_live, bool armed, bool band_ok,
                   uint8_t rx_pct, uint8_t rx_peak, uint8_t anim,
                   uint32_t tx_bursts, const std::array<uint8_t, BAR_CNT>* spec_bars,
                   const char* status, bool err) {
        freq_hz_ = freq_hz; prof_name_ = prof_name; wave_ = wave;
        tone_hz_ = tone_hz; ook_code_ = ook_code; gain_db_ = gain_db;
        tx_live_ = tx_live; armed_ = armed; band_ok_ = band_ok;
        rx_pct_ = rx_pct; rx_peak_ = rx_peak; anim_ = anim;
        tx_bursts_ = tx_bursts; spec_bars_ = spec_bars;
        status_ = status; err_ = err;
        set_dirty();
    }
    void paint(ui::Painter& painter) override;

   private:
    int64_t freq_hz_{433920000LL};
    const char* prof_name_{"433.92M ISM LAB"};
    ForgeWave wave_{ForgeWave::CW_CARRIER};
    uint32_t tone_hz_{1000};
    uint32_t ook_code_{0xA55A01u};
    uint8_t gain_db_{14};
    bool tx_live_{false};
    bool armed_{false};
    bool band_ok_{true};
    uint8_t rx_pct_{0};
    uint8_t rx_peak_{0};
    uint8_t anim_{0};
    uint32_t tx_bursts_{0};
    const std::array<uint8_t, BAR_CNT>* spec_bars_{nullptr};
    const char* status_{"[SAFE] RX MONITOR | TAP [ARM?] TO TX"};
    bool err_{false};
};

class TxForgeView : public ui::View {
   public:
    explicit TxForgeView(ui::NavigationView& nav);
    ~TxForgeView();

    TxForgeView(const TxForgeView&) = delete;
    TxForgeView& operator=(const TxForgeView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "TX Forge"; }

   private:
    ui::NavigationView& nav_;
    ChannelSpectrumFIFO* fifo_{nullptr};

    size_t prof_idx_{1};  // Default 433.92M ISM
    int64_t freq_hz_{433920000LL};
    ForgeWave wave_{ForgeWave::CW_CARRIER};
    uint32_t tone_hz_{1000};
    uint32_t ook_code_{0xA55A01u};
    uint8_t gain_db_{14};
    bool tx_live_{false};
    bool status_err_{false};
    uint8_t rx_pct_{0};
    uint8_t rx_peak_{0};
    uint8_t anim_{0};
    uint32_t tx_bursts_{0};
    std::array<uint8_t, BAR_CNT> spec_bars_{};
    ook_file_data ook_data_{};
    std::string status_str_{"WHEEL=TUNE/CODE | [ARM?]+[TX]"};

    TxForgeCanvas canvas{{0, 0, 240, 256}};
    ui::Button btn_band{{2, 260, 48, 38}, "BAND"};
    ui::Button btn_wave{{52, 260, 50, 38}, "CW"};
    ui::Button btn_gain{{104, 260, 44, 38}, "14dB"};
    ui::Button btn_arm{{150, 260, 44, 38}, "ARM?"};
    ui::Button btn_tx{{196, 260, 42, 38}, "TX!"};

    MessageHandlerRegistration msg_fifo_{
        Message::ID::ChannelSpectrumConfig,
        [this](const Message* const p) {
            fifo_ = reinterpret_cast<const ChannelSpectrumConfigMessage*>(p)->fifo;
        }};

    MessageHandlerRegistration msg_tx_done_{
        Message::ID::TXProgress,
        [this](const Message* const p) {
            const auto* m = static_cast<const TXProgressMessage*>(p);
            if (m && m->done && tx_live_ && wave_ == ForgeWave::OOK_24BIT) {
                enter_rx("OOK BURST COMPLETE -> RX MONITOR", false);
            }
        }};

    MessageHandlerRegistration msg_frame_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            anim_ = static_cast<uint8_t>((anim_ + 1u) & 31u);
            if (!tx_live_ && fifo_) {
                ChannelSpectrum sp;
                while (fifo_->out(sp)) on_spectrum(&sp);
            } else if (tx_live_ && (anim_ & 3u) == 0u) {
                refresh();
            }
        }};

    void enter_rx(const char* msg, bool err);
    void start_tx();
    void toggle_arm();
    void log_tx_event();
    void on_spectrum(const ChannelSpectrum* sp);
    void update_buttons();
    void refresh();
};

}  // namespace ui::external_app::tx_forge

#endif
