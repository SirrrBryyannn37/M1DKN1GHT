/*
 * M1DKN1GHT Spec Watch - 24/7 Baseline RF Anomaly & Covert Burst Sentinel Header
 */
#ifndef __UI_SPEC_WATCH_HPP__
#define __UI_SPEC_WATCH_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "receiver_model.hpp"
#include "message.hpp"
#include "rtc_time.hpp"
#include "file.hpp"

#include <array>
#include <cstdint>
#include <cstddef>
#include <string>

namespace ui::external_app::spec_watch {

static constexpr size_t NUM_BANDS = 6;
static constexpr size_t MAX_ALERTS = 6;
static constexpr size_t HIST_LEN = 46;

struct WatchBand {
    int64_t freq_hz;
    const char* name;
    const char* role;
};

struct AnomalyEvt {
    bool used{false};
    uint8_t band_idx{0};
    uint8_t live_pct{0};
    uint8_t delta_pct{0};
    uint16_t uptime_s{0};
};

class SpecWatchCanvas : public ui::Widget {
   public:
    explicit SpecWatchCanvas(ui::Rect r) : ui::Widget{r} {}
    SpecWatchCanvas(const SpecWatchCanvas&) = delete;
    SpecWatchCanvas& operator=(const SpecWatchCanvas&) = delete;

    void set_state(bool learning, uint8_t learn_left, bool armed, uint8_t thresh,
                   size_t scan_idx, size_t sel_idx,
                   const std::array<uint8_t, NUM_BANDS>* live,
                   const std::array<uint8_t, NUM_BANDS>* base,
                   const std::array<uint8_t, NUM_BANDS>* peak,
                   const std::array<uint16_t, NUM_BANDS>* hits,
                   const std::array<AnomalyEvt, MAX_ALERTS>* alerts, size_t alert_cnt,
                   uint32_t total_alerts, bool alert_flash,
                   const std::array<uint8_t, HIST_LEN>* timeline,
                   bool has_gps, bool live_gps, float lat, float lon,
                   const char* status) {
        learning_ = learning; learn_left_ = learn_left; armed_ = armed; thresh_ = thresh;
        scan_idx_ = scan_idx; sel_idx_ = sel_idx;
        live_ = live; base_ = base; peak_ = peak; hits_ = hits;
        alerts_ = alerts; alert_cnt_ = alert_cnt;
        total_alerts_ = total_alerts; alert_flash_ = alert_flash;
        timeline_ = timeline;
        has_gps_ = has_gps; live_gps_ = live_gps; lat_ = lat; lon_ = lon;
        status_ = status;
        set_dirty();
    }
    void paint(ui::Painter& painter) override;

   private:
    bool learning_{true};
    uint8_t learn_left_{6};
    bool armed_{false};
    uint8_t thresh_{14};
    size_t scan_idx_{0};
    size_t sel_idx_{0};
    const std::array<uint8_t, NUM_BANDS>* live_{nullptr};
    const std::array<uint8_t, NUM_BANDS>* base_{nullptr};
    const std::array<uint8_t, NUM_BANDS>* peak_{nullptr};
    const std::array<uint16_t, NUM_BANDS>* hits_{nullptr};
    const std::array<AnomalyEvt, MAX_ALERTS>* alerts_{nullptr};
    size_t alert_cnt_{0};
    uint32_t total_alerts_{0};
    bool alert_flash_{false};
    const std::array<uint8_t, HIST_LEN>* timeline_{nullptr};
    bool has_gps_{false};
    bool live_gps_{false};
    float lat_{0.0f};
    float lon_{0.0f};
    const char* status_{"LEARNING ROOM BASELINE..."};
};

class SpecWatchView : public ui::View {
   public:
    explicit SpecWatchView(ui::NavigationView& nav);
    ~SpecWatchView();

    SpecWatchView(const SpecWatchView&) = delete;
    SpecWatchView& operator=(const SpecWatchView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "Room Guard"; }

   private:
    ui::NavigationView& nav_;
    ChannelSpectrumFIFO* fifo_{nullptr};

    std::array<uint8_t, NUM_BANDS> live_{};
    std::array<uint8_t, NUM_BANDS> base_{};
    std::array<uint8_t, NUM_BANDS> peak_{};
    std::array<uint16_t, NUM_BANDS> hits_{};
    std::array<AnomalyEvt, MAX_ALERTS> alerts_{};
    std::array<uint8_t, HIST_LEN> timeline_{};

    size_t scan_idx_{0};
    size_t sel_idx_{0};
    size_t alert_cnt_{0};
    uint32_t total_alerts_{0};
    uint16_t uptime_s_{0};
    uint8_t dwell_{0};
    uint8_t learn_sec_{6};
    uint8_t thresh_idx_{1};  // 0=+10%, 1=+14%, 2=+22%
    uint8_t flash_ticks_{0};
    bool learning_{true};
    bool paused_{false};
    bool auto_log_{true};

    float my_lat_{0.0f};
    float my_lon_{0.0f};
    bool has_live_gps_{false};
    bool has_home_gps_{false};
    std::string status_str_{"LEARNING 6-BAND ROOM FLOOR..."};
    SignalToken sig_tick_{};

    SpecWatchCanvas canvas{{0, 0, 240, 256}};
    ui::Button btn_learn{{2, 260, 52, 38}, "LEARN"};
    ui::Button btn_sens{{56, 260, 46, 38}, "+14%"};
    ui::Button btn_hunt{{104, 260, 48, 38}, "HUNT"};
    ui::Button btn_pause{{154, 260, 46, 38}, "HOLD"};
    ui::Button btn_log{{202, 260, 36, 38}, "LOG"};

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
            if (fifo_) {
                ChannelSpectrum sp;
                while (fifo_->out(sp)) on_spectrum(&sp);
            }
        }};

    void load_home_gps();
    void start_learn();
    void handoff_geiger();
    uint8_t cur_thresh() const;
    void tune_band(size_t idx);
    void on_spectrum(const ChannelSpectrum* sp);
    void record_anomaly(size_t idx, uint8_t pct, uint8_t delta);
    void log_anomaly_csv(size_t idx, uint8_t pct, uint8_t base_v, uint8_t delta);
    void on_gps(const GPSPosDataMessage& msg);
    void on_tick_second();
    void refresh();
};

}  // namespace ui::external_app::spec_watch

#endif
