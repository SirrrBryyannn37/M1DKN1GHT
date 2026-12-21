#ifndef __UI_AUTO_STATE_HPP__
#define __UI_AUTO_STATE_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "radio_state.hpp"
#include "receiver_model.hpp"
#include "baseband_api.hpp"
#include "message.hpp"
#include "adsb_frame.hpp"
#include "aprs_packet.hpp"
#include "rtc_time.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::auto_state {

struct UsStateInfo {
    const char* code;
    const char* name;
    int16_t lat10;      // lat * 10
    int16_t lon10;      // lon * 10
    uint8_t coastal;    // 1 = Ocean/Great Lakes marine channels enabled
    uint8_t noaa_idx;   // Default primary NOAA WX channel index (0..6)
};

enum class DetectStage : uint8_t {
    NOAA_SWEEP = 0,
    ADSB_LISTEN = 1,
    APRS_LISTEN = 2,
    DONE = 3,
};

struct PlaneSlot {
    uint32_t icao{0};
    adsb::ADSBFrame even{};
    adsb::ADSBFrame odd{};
};

class AutoStateCanvas : public ui::Widget {
   public:
    explicit AutoStateCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}
    AutoStateCanvas(const AutoStateCanvas&) = delete;
    AutoStateCanvas& operator=(const AutoStateCanvas&) = delete;

    void paint(ui::Painter& painter) override;
    void set_data(uint8_t state_idx,
                  const char* source_str,
                  DetectStage stage,
                  uint8_t stage_sec,
                  float det_lat,
                  float det_lon,
                  bool has_pos,
                  uint8_t best_noaa_idx,
                  uint8_t best_noaa_pct,
                  uint16_t adsb_seen,
                  uint16_t aprs_seen,
                  bool applied);

   private:
    uint8_t state_idx_{30};  // NJ default until detected
    const char* source_str_{"AUTO-DETECTING..."};
    DetectStage stage_{DetectStage::NOAA_SWEEP};
    uint8_t stage_sec_{0};
    float det_lat_{39.9537f};
    float det_lon_{-74.1979f};
    bool has_pos_{false};
    uint8_t best_noaa_idx_{3};
    uint8_t best_noaa_pct_{0};
    uint16_t adsb_seen_{0};
    uint16_t aprs_seen_{0};
    bool applied_{false};
};

class AutoStateView : public ui::View {
   public:
    explicit AutoStateView(ui::NavigationView& nav);
    ~AutoStateView();

    AutoStateView(const AutoStateView&) = delete;
    AutoStateView& operator=(const AutoStateView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "L Auto State"; }

   private:
    void start_auto();
    void stop_rf();
    void enter_stage(DetectStage st);
    void on_tick_second();
    void on_gps(const GPSPosDataMessage* msg);
    void on_adsb(const ADSBFrameMessage* msg);
    void on_aprs(const APRSPacketMessage* msg);
    void on_spectrum(const ChannelSpectrum* sp);
    void lock_position(float lat, float lon, const char* src);
    void apply_state_settings();
    void refresh_ui();

    static uint8_t nearest_state(float lat, float lon);
    static bool parse_aprs_ll(const std::string& info, float& out_lat, float& out_lon);

    ui::NavigationView& nav_;
    RxRadioState radio_state_{162475000LL, 1750000, 3072000};
    ChannelSpectrumFIFO* fifo_{nullptr};

    DetectStage stage_{DetectStage::NOAA_SWEEP};
    bool rf_running_{false};
    bool has_pos_{false};
    bool applied_{false};
    uint8_t stage_sec_{0};
    uint8_t state_idx_{30};  // NJ
    const char* source_str_{"SCANNING NOAA + PLANES"};

    float det_lat_{39.9537f};
    float det_lon_{-74.1979f};

    uint8_t noaa_ch_{0};
    uint8_t noaa_dwell_{0};
    uint8_t best_noaa_idx_{3};
    uint8_t best_noaa_pct_{0};
    uint16_t adsb_seen_{0};
    uint16_t aprs_seen_{0};

    std::array<PlaneSlot, 8> planes_{};

    AutoStateCanvas canvas{{0, 0, 240, 258}};

    ui::Button btn_auto{{2, 262, 76, 38}, "AUTO"};
    ui::Button btn_apply{{82, 262, 76, 38}, "APPLY"};
    ui::Button btn_prev{{162, 262, 36, 38}, "<ST"};
    ui::Button btn_next{{200, 262, 38, 38}, "ST>"};

    SignalToken sig_tick_{};

    MessageHandlerRegistration msg_gps_{
        Message::ID::GPSPosData,
        [this](Message* const p) { this->on_gps(static_cast<const GPSPosDataMessage*>(p)); }};

    MessageHandlerRegistration msg_adsb_{
        Message::ID::ADSBFrame,
        [this](Message* const p) { this->on_adsb(static_cast<const ADSBFrameMessage*>(p)); }};

    MessageHandlerRegistration msg_aprs_{
        Message::ID::APRSPacket,
        [this](Message* const p) { this->on_aprs(static_cast<const APRSPacketMessage*>(p)); }};

    MessageHandlerRegistration msg_fifo_{
        Message::ID::ChannelSpectrumConfig,
        [this](const Message* const p) {
            const auto msg = *reinterpret_cast<const ChannelSpectrumConfigMessage*>(p);
            this->fifo_ = msg.fifo;
        }};

    MessageHandlerRegistration msg_frame_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            if (this->stage_ == DetectStage::NOAA_SWEEP && this->fifo_) {
                ChannelSpectrum sp;
                while (this->fifo_->out(sp)) {
                    this->on_spectrum(&sp);
                }
            }
        }};
};

}  // namespace ui::external_app::auto_state

#endif
