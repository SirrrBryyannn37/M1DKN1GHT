/*
 * M1DKN1GHT Packet RTX - Multi-Protocol POCSAG / 2-Tone / CW / AFSK 2-Way Lab Transceiver Header
 */
#ifndef __UI_PKT_RTX_HPP__
#define __UI_PKT_RTX_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "receiver_model.hpp"
#include "transmitter_model.hpp"
#include "pocsag.hpp"
#include "bch_code.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <cstddef>
#include <string>

namespace ui::external_app::pkt_rtx {

enum class PktMode : uint8_t {
    POCSAG = 0,
    TONE = 1,
    CW = 2,
    AFSK = 3,
};

static constexpr size_t MAX_LOG = 6;

struct PktLogRow {
    char line[38]{};
};

class PktRtxCanvas : public ui::Widget {
   public:
    explicit PktRtxCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}
    PktRtxCanvas(const PktRtxCanvas&) = delete;
    PktRtxCanvas& operator=(const PktRtxCanvas&) = delete;

    void paint(ui::Painter& painter) override;

    void set_state(PktMode mode, int64_t freq_hz, bool tx_live, bool armed,
                   uint32_t rx_cnt, uint32_t tx_cnt, uint32_t target_ric,
                   uint32_t tone_a_hz, uint32_t tone_b_hz, int16_t rssi_db,
                   bool has_gps, bool live_gps, float lat, float lon,
                   const std::array<PktLogRow, MAX_LOG>* log, size_t log_cnt,
                   const char* msg, bool err) {
        mode_ = mode;
        freq_hz_ = freq_hz;
        tx_live_ = tx_live;
        armed_ = armed;
        rx_cnt_ = rx_cnt;
        tx_cnt_ = tx_cnt;
        target_ric_ = target_ric;
        tone_a_hz_ = tone_a_hz;
        tone_b_hz_ = tone_b_hz;
        rssi_db_ = rssi_db;
        has_gps_ = has_gps;
        live_gps_ = live_gps;
        lat_ = lat;
        lon_ = lon;
        log_ = log;
        log_cnt_ = log_cnt;
        msg_ = msg;
        err_ = err;
        set_dirty();
    }

   private:
    PktMode mode_{PktMode::POCSAG};
    int64_t freq_hz_{433920000LL};
    bool tx_live_{false};
    bool armed_{false};
    uint32_t rx_cnt_{0};
    uint32_t tx_cnt_{0};
    uint32_t target_ric_{123456};
    uint32_t tone_a_hz_{1000};
    uint32_t tone_b_hz_{1500};
    int16_t rssi_db_{-95};
    bool has_gps_{false};
    bool live_gps_{false};
    float lat_{0.0f};
    float lon_{0.0f};
    const std::array<PktLogRow, MAX_LOG>* log_{nullptr};
    size_t log_cnt_{0};
    const char* msg_{"RX LIVE -> TAP TX! FOR LAB REPLY"};
    bool err_{false};
};

class PktRtxView : public ui::View {
   public:
    explicit PktRtxView(ui::NavigationView& nav);
    ~PktRtxView();
    PktRtxView(const PktRtxView&) = delete;
    PktRtxView& operator=(const PktRtxView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "NL Pkt RTX"; }

   private:
    void load_home_gps();
    void stop_radio();
    void enter_rx();
    void start_tx();
    void push_log(const char* text);
    void log_csv(const char* kind, const char* info);
    void on_pocsag(const POCSAGPacketMessage* msg);
    void on_tone(const ToneDetectDataMessage* msg);
    void on_afsk(const AFSKDataMessage* msg);
    void on_stats(const ChannelStatistics& st);
    void on_gps(const GPSPosDataMessage* msg);
    void on_tx_progress(bool done);
    void refresh();

    ui::NavigationView& nav_;
    PktMode mode_{PktMode::POCSAG};
    size_t band_idx_{0};
    int64_t freq_hz_{433920000LL};
    bool tx_live_{false};
    uint32_t rx_cnt_{0};
    uint32_t tx_cnt_{0};
    uint32_t target_ric_{123456};
    uint32_t last_rx_ric_{123456};
    uint32_t tone_a_hz_{1000};
    uint32_t tone_b_hz_{1500};
    uint32_t last_rx_tone_{0};
    int16_t rssi_db_{-95};
    float my_lat_{0.0f};
    float my_lon_{0.0f};
    bool has_live_gps_{false};
    bool has_home_gps_{false};
    std::array<PktLogRow, MAX_LOG> log_{};
    size_t log_cnt_{0};
    const char* msg_{"POCSAG 1200 RX -> TAP TX! REPLY"};
    bool err_{false};

    BCHCode bch_code_{{1, 0, 1, 0, 0, 1}, 5, 31, 21, 2};

    PktRtxCanvas canvas{{0, 0, 240, 260}};

    ui::Button btn_mode{{2, 262, 50, 40}, "POCSG"};
    ui::Button btn_band{{54, 262, 46, 40}, "433M"};
    ui::Button btn_tx{{102, 262, 48, 40}, "TX!"};
    ui::Button btn_echo{{152, 262, 46, 40}, "ECHO"};
    ui::Button btn_clr{{200, 262, 38, 40}, "CLR"};

    MessageHandlerRegistration msg_pocsag_{
        Message::ID::POCSAGPacket,
        [this](const Message* const p) {
            this->on_pocsag(static_cast<const POCSAGPacketMessage*>(p));
        }};

    MessageHandlerRegistration msg_tone_{
        Message::ID::ToneDetectData,
        [this](const Message* const p) {
            this->on_tone(static_cast<const ToneDetectDataMessage*>(p));
        }};

    MessageHandlerRegistration msg_afsk_{
        Message::ID::AFSKData,
        [this](const Message* const p) {
            this->on_afsk(static_cast<const AFSKDataMessage*>(p));
        }};

    MessageHandlerRegistration msg_stats_{
        Message::ID::ChannelStatistics,
        [this](const Message* const p) {
            this->on_stats(static_cast<const ChannelStatisticsMessage*>(p)->statistics);
        }};

    MessageHandlerRegistration msg_gps_{
        Message::ID::GPSPosData,
        [this](const Message* const p) {
            this->on_gps(static_cast<const GPSPosDataMessage*>(p));
        }};

    MessageHandlerRegistration msg_txp_{
        Message::ID::TXProgress,
        [this](const Message* const p) {
            this->on_tx_progress(static_cast<const TXProgressMessage*>(p)->done);
        }};
};

}  // namespace ui::external_app::pkt_rtx

#endif
