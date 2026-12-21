/*
 * M1DKN1GHT SigFinger RTX - Live 256-Bin FFT Signal Fingerprinter + Matched Bench Carrier/Tone RTX
 */
#ifndef __UI_RF_FINGER_HPP__
#define __UI_RF_FINGER_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "receiver_model.hpp"
#include "transmitter_model.hpp"
#include "message.hpp"
#include "file.hpp"

#include <array>
#include <cstdint>
#include <cstddef>
#include <string>

namespace ui::external_app::rf_finger {

static constexpr size_t BINS_DRAW = 112;

class FingerCanvas : public ui::Widget {
   public:
    explicit FingerCanvas(ui::Rect r) : ui::Widget{r} {}
    FingerCanvas(const FingerCanvas&) = delete;
    FingerCanvas& operator=(const FingerCanvas&) = delete;

    void set_state(int64_t freq_hz, bool tx_live, bool armed, uint8_t tx_mode,
                   const std::array<uint8_t, BINS_DRAW>* spec,
                   const std::array<uint8_t, BINS_DRAW>* pk_spec,
                   uint32_t occ_bw_khz, uint8_t snr_db, uint8_t duty_pct,
                   uint16_t bursts_min, uint8_t peak_bin, uint8_t bw_l, uint8_t bw_r,
                   const char* mod_cls, const char* likely_src,
                   bool has_gps, bool live_gps, float lat, float lon,
                   const char* status, bool err) {
        freq_hz_ = freq_hz; tx_live_ = tx_live; armed_ = armed; tx_mode_ = tx_mode;
        spec_ = spec; pk_spec_ = pk_spec;
        occ_bw_khz_ = occ_bw_khz; snr_db_ = snr_db; duty_pct_ = duty_pct;
        bursts_min_ = bursts_min; peak_bin_ = peak_bin; bw_l_ = bw_l; bw_r_ = bw_r;
        mod_cls_ = mod_cls; likely_src_ = likely_src;
        has_gps_ = has_gps; live_gps_ = live_gps; lat_ = lat; lon_ = lon;
        status_ = status; err_ = err;
        set_dirty();
    }
    void paint(ui::Painter& painter) override;

   private:
    int64_t freq_hz_{433920000LL};
    bool tx_live_{false};
    bool armed_{false};
    uint8_t tx_mode_{0};  // 0=CW, 1=FM1k, 2=AM1k
    const std::array<uint8_t, BINS_DRAW>* spec_{nullptr};
    const std::array<uint8_t, BINS_DRAW>* pk_spec_{nullptr};
    uint32_t occ_bw_khz_{0};
    uint8_t snr_db_{0};
    uint8_t duty_pct_{0};
    uint16_t bursts_min_{0};
    uint8_t peak_bin_{56};
    uint8_t bw_l_{56};
    uint8_t bw_r_{56};
    const char* mod_cls_{"IDLE / NOISE FLOOR"};
    const char* likely_src_{"TUNE WHEEL OR TAP BAND"};
    bool has_gps_{false};
    bool live_gps_{false};
    float lat_{0.0f};
    float lon_{0.0f};
    const char* status_{"[SAFE] RX FINGERPRINTING LIVE"};
    bool err_{false};
};

class RfFingerView : public ui::View {
   public:
    explicit RfFingerView(ui::NavigationView& nav);
    ~RfFingerView();

    RfFingerView(const RfFingerView&) = delete;
    RfFingerView& operator=(const RfFingerView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "SigFinger"; }

   private:
    ui::NavigationView& nav_;
    ChannelSpectrumFIFO* fifo_{nullptr};

    uint8_t preset_{1};
    int64_t freq_hz_{433920000LL};
    uint8_t tx_mode_{0};  // 0=CW, 1=FM1k, 2=AM1k
    bool tx_live_{false};
    bool status_err_{false};

    std::array<uint8_t, BINS_DRAW> spec_{};
    std::array<uint8_t, BINS_DRAW> pk_spec_{};
    uint32_t occ_bw_khz_{0};
    uint8_t snr_db_{0};
    uint8_t duty_pct_{0};
    uint16_t active_frames_{0};
    uint16_t total_frames_{0};
    uint16_t burst_edges_{0};
    bool prev_active_{false};
    uint8_t peak_bin_{56};
    uint8_t bw_l_{56};
    uint8_t bw_r_{56};
    const char* mod_cls_{"SCANNING..."};
    const char* likely_src_{"MEASURING FFT ENVELOPE"};

    float my_lat_{0.0f};
    float my_lon_{0.0f};
    bool has_live_gps_{false};
    bool has_home_gps_{false};
    std::string status_str_{"WHEEL=+/-100kHz | TX=MATCHED ISM"};

    FingerCanvas canvas{{0, 0, 240, 256}};
    ui::Button btn_band{{2, 260, 48, 38}, "BAND"};
    ui::Button btn_mode{{52, 260, 48, 38}, "M:CW"};
    ui::Button btn_tx{{102, 260, 48, 38}, "TX"};
    ui::Button btn_arm{{152, 260, 46, 38}, "ARM?"};
    ui::Button btn_log{{200, 260, 38, 38}, "LOG"};

    MessageHandlerRegistration msg_fifo_{
        Message::ID::ChannelSpectrumConfig,
        [this](const Message* const p) {
            fifo_ = reinterpret_cast<const ChannelSpectrumConfigMessage*>(p)->fifo;
        }};

    MessageHandlerRegistration msg_gps_{
        Message::ID::GPSPosData,
        [this](const Message* const p) {
            on_gps(*static_cast<const GPSPosDataMessage*>(p));
        }};

    MessageHandlerRegistration msg_frame_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            if (!tx_live_ && fifo_) {
                ChannelSpectrum sp;
                while (fifo_->out(sp)) on_spectrum(&sp);
            }
        }};

    void load_home_gps();
    void enter_rx();
    void start_tx();
    void stop_tx_to_rx(const char* msg, bool err);
    void toggle_arm();
    void reset_metrics();
    void classify_signal();
    void on_spectrum(const ChannelSpectrum* sp);
    void save_csv();
    void on_gps(const GPSPosDataMessage& msg);
    void update_buttons();
    void refresh();
};

}  // namespace ui::external_app::rf_finger

#endif
