/*
 * M1DKN1GHT Stingray & GPS Defense v1.8 - Passive Cellular IMSI-Catcher & GNSS Spoof Watch Header
 */
#ifndef __UI_CELL_WATCH_HPP__
#define __UI_CELL_WATCH_HPP__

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

namespace ui::external_app::cell_watch {

static constexpr size_t NUM_CH = 8;

struct CellBand {
    int64_t freq_hz;
    const char* tag;
    const char* desc;
    bool is_gnss;
    bool watch_2g;
};

class CellWatchCanvas : public ui::Widget {
   public:
    explicit CellWatchCanvas(ui::Rect r) : ui::Widget{r} {}
    CellWatchCanvas(const CellWatchCanvas&) = delete;
    CellWatchCanvas& operator=(const CellWatchCanvas&) = delete;

    void set_state(const std::array<uint8_t, NUM_CH>* live,
                   const std::array<uint8_t, NUM_CH>* base,
                   const std::array<uint8_t, NUM_CH>* peak,
                   const std::array<uint8_t, NUM_CH>* par,
                   const std::array<bool, NUM_CH>* nb_flag,
                   size_t scan_idx, size_t sel_idx,
                   uint8_t cell_risk, uint8_t gnss_risk,
                   bool learning, bool held, bool saved_base,
                   bool has_gps, bool live_gps, float lat, float lon,
                   const char* status) {
        live_ = live; base_ = base; peak_ = peak; par_ = par; nb_flag_ = nb_flag;
        scan_idx_ = scan_idx; sel_idx_ = sel_idx;
        cell_risk_ = cell_risk; gnss_risk_ = gnss_risk;
        learning_ = learning; held_ = held; saved_base_ = saved_base;
        has_gps_ = has_gps; live_gps_ = live_gps; lat_ = lat; lon_ = lon;
        status_ = status;
        set_dirty();
    }
    void paint(ui::Painter& painter) override;

   private:
    const std::array<uint8_t, NUM_CH>* live_{nullptr};
    const std::array<uint8_t, NUM_CH>* base_{nullptr};
    const std::array<uint8_t, NUM_CH>* peak_{nullptr};
    const std::array<uint8_t, NUM_CH>* par_{nullptr};
    const std::array<bool, NUM_CH>* nb_flag_{nullptr};
    size_t scan_idx_{0};
    size_t sel_idx_{2};  // Highlight 880 2G Stingray Trap by default
    uint8_t cell_risk_{0};
    uint8_t gnss_risk_{0};
    bool learning_{true};
    bool held_{false};
    bool saved_base_{false};
    bool has_gps_{false};
    bool live_gps_{false};
    float lat_{0.0f};
    float lon_{0.0f};
    const char* status_{"PASSIVE STINGRAY + GPS WATCH"};
};

class CellWatchView : public ui::View {
   public:
    explicit CellWatchView(ui::NavigationView& nav);
    ~CellWatchView();

    CellWatchView(const CellWatchView&) = delete;
    CellWatchView& operator=(const CellWatchView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "Stingray/GPS"; }

   private:
    ui::NavigationView& nav_;
    ChannelSpectrumFIFO* fifo_{nullptr};

    std::array<uint8_t, NUM_CH> live_{};
    std::array<uint8_t, NUM_CH> base_{};
    std::array<uint8_t, NUM_CH> peak_{};
    std::array<uint8_t, NUM_CH> par_{};
    std::array<bool, NUM_CH> nb_flag_{};
    size_t scan_idx_{0};
    size_t sel_idx_{2};  // Default focus on 880M 2G Stingray Band
    uint8_t dwell_{0};
    uint8_t learn_sec_{6};
    uint8_t cell_risk_{0};
    uint8_t gnss_risk_{0};
    bool learning_{true};
    bool held_{false};
    bool saved_base_{false};
    bool auto_logged_alert_{false};

    float my_lat_{0.0f};
    float my_lon_{0.0f};
    bool has_live_gps_{false};
    bool has_home_gps_{false};
    std::string status_str_{"LEARNING NEIGHBORHOOD TOWERS..."};
    SignalToken sig_tick_{};

    CellWatchCanvas canvas{{0, 0, 240, 256}};
    ui::Button btn_hold{{2, 260, 48, 38}, "HOLD"};
    ui::Button btn_gnss{{52, 260, 50, 38}, "GPSL1"};
    ui::Button btn_base{{104, 260, 46, 38}, "BASE"};
    ui::Button btn_hunt{{152, 260, 48, 38}, "HUNT"};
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
    bool load_saved_baseline();
    void save_baseline();
    void tune_ch(size_t idx);
    void on_spectrum(const ChannelSpectrum* sp);
    void recompute_risks();
    void handoff_geiger();
    void save_csv(const char* reason);
    void on_gps(const GPSPosDataMessage& msg);
    void on_tick_second();
    void refresh();
};

}  // namespace ui::external_app::cell_watch

#endif
