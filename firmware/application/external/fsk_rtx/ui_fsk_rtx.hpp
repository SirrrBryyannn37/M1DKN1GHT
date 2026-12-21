/*
 * M1DKN1GHT FSK/TPMS RTX - TPMS Clone/Spoof + RTTY 2-Way + Raw CC1101/RFM69 2-FSK Header
 */
#ifndef __UI_FSK_RTX_HPP__
#define __UI_FSK_RTX_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "receiver_model.hpp"
#include "transmitter_model.hpp"
#include "ook_file.hpp"
#include "tpms_packet.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <cstddef>
#include <string>

namespace ui::external_app::fsk_rtx {

enum class FskMode : uint8_t {
    TPMS = 0,  // Sniff 315/433.92M TPMS IDs + GPS -> 1-Tap Clone / PSI Spoof TX
    RTTY = 1,  // 2-Way RTTY 45.45/170Hz Baudot RX & TX
    FSK = 2,   // 2-Way Raw 2-FSK (CC1101 0xD391 / RFM69 0x2DD4) Packet RX & TX
};

static constexpr size_t MAX_TPMS = 6;

struct TpmsTarget {
    bool used{false};
    uint32_t id{0x1A2B3Cu};
    uint16_t kpa{235};   // ~34 PSI
    int16_t temp_c{24};
    uint16_t hits{0};
    float lat{0.0f};
    float lon{0.0f};
    bool has_gps{false};
};

class FskRtxCanvas : public ui::Widget {
   public:
    explicit FskRtxCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}
    FskRtxCanvas(const FskRtxCanvas&) = delete;
    FskRtxCanvas& operator=(const FskRtxCanvas&) = delete;

    void paint(ui::Painter& painter) override;

    void set_state(FskMode mode, int64_t freq_hz, bool tx_live, bool armed,
                   uint32_t rx_cnt, uint32_t tx_cnt,
                   const std::array<TpmsTarget, MAX_TPMS>* tpms, size_t tpms_cnt, size_t sel,
                   uint16_t tx_psi, const char* last_rx,
                   bool has_gps, bool live_gps, float lat, float lon,
                   const char* msg, bool err) {
        mode_ = mode;
        freq_hz_ = freq_hz;
        tx_live_ = tx_live;
        armed_ = armed;
        rx_cnt_ = rx_cnt;
        tx_cnt_ = tx_cnt;
        tpms_ = tpms;
        tpms_cnt_ = tpms_cnt;
        sel_ = sel;
        tx_psi_ = tx_psi;
        last_rx_ = last_rx;
        has_gps_ = has_gps;
        live_gps_ = live_gps;
        lat_ = lat;
        lon_ = lon;
        msg_ = msg;
        err_ = err;
        set_dirty();
    }

   private:
    FskMode mode_{FskMode::TPMS};
    int64_t freq_hz_{315000000LL};
    bool tx_live_{false};
    bool armed_{false};
    uint32_t rx_cnt_{0};
    uint32_t tx_cnt_{0};
    const std::array<TpmsTarget, MAX_TPMS>* tpms_{nullptr};
    size_t tpms_cnt_{0};
    size_t sel_{0};
    uint16_t tx_psi_{34};
    const char* last_rx_{"WAITING FOR PACKET..."};
    bool has_gps_{false};
    bool live_gps_{false};
    float lat_{0.0f};
    float lon_{0.0f};
    const char* msg_{"TPMS 315M RX -> CLONE / PSI TX"};
    bool err_{false};
};

class FskRtxView : public ui::View {
   public:
    explicit FskRtxView(ui::NavigationView& nav);
    ~FskRtxView();
    FskRtxView(const FskRtxView&) = delete;
    FskRtxView& operator=(const FskRtxView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "NL FSK/TPMS"; }

   private:
    void load_home_gps();
    void stop_radio();
    void enter_rx();
    void start_tx();
    void log_csv(const char* kind, const char* info);
    void on_tpms(const TPMSPacketMessage* msg);
    void on_rtty(const RTTYDataMessage* msg);
    void on_gps(const GPSPosDataMessage* msg);
    void on_tx_progress(bool done);
    void refresh();

    ui::NavigationView& nav_;
    FskMode mode_{FskMode::TPMS};
    size_t band_idx_{0};
    int64_t freq_hz_{315000000LL};
    bool tx_live_{false};
    bool tx_is_ook_{false};
    uint32_t rx_cnt_{0};
    uint32_t tx_cnt_{0};
    uint16_t tx_psi_{34};
    std::array<TpmsTarget, MAX_TPMS> tpms_{};
    size_t tpms_cnt_{0};
    size_t sel_{0};
    char last_rx_[40]{"WAITING FOR SIGNAL..."};
    float my_lat_{0.0f};
    float my_lon_{0.0f};
    bool has_live_gps_{false};
    bool has_home_gps_{false};
    const char* msg_{"TPMS RX LIVE -> SPIN PSI & TX!"};
    bool err_{false};
    ook_file_data ook_{};

    FskRtxCanvas canvas{{0, 0, 240, 260}};

    ui::Button btn_mode{{2, 262, 50, 40}, "TPMS"};
    ui::Button btn_band{{54, 262, 46, 40}, "315M"};
    ui::Button btn_tx{{102, 262, 48, 40}, "TX!"};
    ui::Button btn_psi{{152, 262, 46, 40}, "PSI-"};
    ui::Button btn_clr{{200, 262, 38, 40}, "CLR"};

    MessageHandlerRegistration msg_tpms_{
        Message::ID::TPMSPacket,
        [this](const Message* const p) {
            this->on_tpms(static_cast<const TPMSPacketMessage*>(p));
        }};

    MessageHandlerRegistration msg_rtty_{
        Message::ID::RTTYData,
        [this](const Message* const p) {
            this->on_rtty(static_cast<const RTTYDataMessage*>(p));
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

}  // namespace ui::external_app::fsk_rtx

#endif
