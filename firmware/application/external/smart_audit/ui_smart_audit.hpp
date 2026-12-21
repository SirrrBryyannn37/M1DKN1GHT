/*
 * M1DKN1GHT IoT Matrix RTX - Zigbee 16-Ch + Z-Wave + LoRa/Meshtastic + Smart-Home OOK 2-Way RTX
 */
#ifndef __UI_SMART_AUDIT_HPP__
#define __UI_SMART_AUDIT_HPP__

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

namespace ui::external_app::smart_audit {

static constexpr size_t ZIGBEE_CH = 16;  // 802.15.4 Ch 11..26 (2405..2480 MHz)
static constexpr size_t SUB_CH = 6;      // 315 OOK, 433.92 OOK, 906.875 LoRa, 908.42 Z-Wave, 915 Mesh, 916 Z-Wave

enum class MatrixTab : uint8_t {
    ZIGBEE = 0,  // 16-Ch 2.4 GHz Zigbee / Thread / Matter Equalizer
    SUB_IOT = 1, // Sub-GHz Smart-Home + LoRa/Meshtastic + Z-Wave + Smart Meter
    OOK_RTX = 2, // 2-Way Smart-Plug / Gate 24-bit EV1527/PT2262 Lab RTX
};

class SmartAuditCanvas : public ui::Widget {
   public:
    explicit SmartAuditCanvas(ui::Rect r) : ui::Widget{r} {}
    SmartAuditCanvas(const SmartAuditCanvas&) = delete;
    SmartAuditCanvas& operator=(const SmartAuditCanvas&) = delete;

    void set_state(MatrixTab tab, size_t scan_idx, size_t sel_idx,
                   const std::array<uint8_t, ZIGBEE_CH>* zb_live,
                   const std::array<uint8_t, ZIGBEE_CH>* zb_peak,
                   const std::array<uint8_t, SUB_CH>* sub_live,
                   const std::array<uint8_t, SUB_CH>* sub_peak,
                   uint32_t ook_code, bool ook_433, bool tx_live, bool armed, uint32_t tx_cnt,
                   bool has_gps, bool live_gps, float lat, float lon,
                   const char* status, bool err) {
        tab_ = tab; scan_idx_ = scan_idx; sel_idx_ = sel_idx;
        zb_live_ = zb_live; zb_peak_ = zb_peak;
        sub_live_ = sub_live; sub_peak_ = sub_peak;
        ook_code_ = ook_code; ook_433_ = ook_433;
        tx_live_ = tx_live; armed_ = armed; tx_cnt_ = tx_cnt;
        has_gps_ = has_gps; live_gps_ = live_gps; lat_ = lat; lon_ = lon;
        status_ = status; err_ = err;
        set_dirty();
    }
    void paint(ui::Painter& painter) override;

   private:
    MatrixTab tab_{MatrixTab::ZIGBEE};
    size_t scan_idx_{0};
    size_t sel_idx_{0};
    const std::array<uint8_t, ZIGBEE_CH>* zb_live_{nullptr};
    const std::array<uint8_t, ZIGBEE_CH>* zb_peak_{nullptr};
    const std::array<uint8_t, SUB_CH>* sub_live_{nullptr};
    const std::array<uint8_t, SUB_CH>* sub_peak_{nullptr};
    uint32_t ook_code_{0x55AA01u};
    bool ook_433_{true};
    bool tx_live_{false};
    bool armed_{false};
    uint32_t tx_cnt_{0};
    bool has_gps_{false};
    bool live_gps_{false};
    float lat_{0.0f};
    float lon_{0.0f};
    const char* status_{"16-CH ZIGBEE/THREAD SCAN LIVE"};
    bool err_{false};
};

class SmartAuditView : public ui::View {
   public:
    explicit SmartAuditView(ui::NavigationView& nav);
    ~SmartAuditView();

    SmartAuditView(const SmartAuditView&) = delete;
    SmartAuditView& operator=(const SmartAuditView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "IoT Matrix"; }

   private:
    ui::NavigationView& nav_;
    ChannelSpectrumFIFO* fifo_{nullptr};
    MatrixTab tab_{MatrixTab::ZIGBEE};

    std::array<uint8_t, ZIGBEE_CH> zb_live_{};
    std::array<uint8_t, ZIGBEE_CH> zb_peak_{};
    std::array<uint8_t, SUB_CH> sub_live_{};
    std::array<uint8_t, SUB_CH> sub_peak_{};

    size_t scan_idx_{0};
    size_t sel_idx_{0};
    uint8_t dwell_{0};

    uint32_t ook_code_{0x55AA01u};
    bool ook_433_{true};
    bool tx_live_{false};
    uint32_t tx_cnt_{0};
    bool status_err_{false};
    ook_file_data ook_data_{};

    float my_lat_{0.0f};
    float my_lon_{0.0f};
    bool has_live_gps_{false};
    bool has_home_gps_{false};
    std::string status_str_{"ZIGBEE CH11-26 | TAB=SUB/RTX"};

    SmartAuditCanvas canvas{{0, 0, 240, 256}};
    ui::Button btn_tab{{2, 260, 52, 38}, "SUBIOT"};
    ui::Button btn_act1{{56, 260, 50, 38}, "LOG"};
    ui::Button btn_act2{{108, 260, 48, 38}, "CLR"};
    ui::Button btn_arm{{158, 260, 44, 38}, "ARM?"};
    ui::Button btn_tx{{204, 260, 34, 38}, "TX"};

    MessageHandlerRegistration msg_fifo_{
        Message::ID::ChannelSpectrumConfig,
        [this](const Message* const p) {
            fifo_ = reinterpret_cast<const ChannelSpectrumConfigMessage*>(p)->fifo;
        }};

    MessageHandlerRegistration msg_tx_done_{
        Message::ID::TXProgress,
        [this](const Message* const p) {
            const auto* m = static_cast<const TXProgressMessage*>(p);
            if (m && m->done && tx_live_) {
                enter_rx();
                status_err_ = false;
                status_str_ = "OOK TX DONE -> RX READY";
                refresh();
            }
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
    void tune_current();
    void fire_ook_tx(int32_t delta);
    void toggle_arm();
    void on_spectrum(const ChannelSpectrum* sp);
    void save_csv();
    void on_gps(const GPSPosDataMessage& msg);
    void update_buttons();
    void refresh();
};

}  // namespace ui::external_app::smart_audit

#endif
