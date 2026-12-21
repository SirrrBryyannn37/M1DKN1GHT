/*
 * M1DKN1GHT Lab TRX - All-in-One ISM Bench RX/TX Loopback & Antenna/Link Tester Header
 */
#ifndef __UI_LAB_TRX_HPP__
#define __UI_LAB_TRX_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "receiver_model.hpp"
#include "transmitter_model.hpp"
#include "ook_file.hpp"
#include "message.hpp"

#include <cstdint>
#include <cstddef>
#include <string>

namespace ui::external_app::lab_trx {

struct LabPreset {
    int64_t freq_hz;
    const char* short_name;
    const char* desc;
};

enum class TxMode : uint8_t {
    CW = 0,       // Pure CW carrier (antenna / TinySA / attenuator bench)
    FM_1K = 1,    // 1 kHz FM sine tone (walkie-talkie / SDR RX test)
    AM_1K = 2,    // 1 kHz AM tone (AM receiver / scope test)
    OOK_PING = 3, // 24-bit 0xA55A3C OOK burst (LilyGO CC1101 / Sub-GHz test)
};

class LabTrxHudCanvas : public ui::Widget {
   public:
    explicit LabTrxHudCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}
    LabTrxHudCanvas(const LabTrxHudCanvas&) = delete;
    LabTrxHudCanvas& operator=(const LabTrxHudCanvas&) = delete;

    void paint(ui::Painter& painter) override;

    void set_state(int64_t freq_hz, const char* band_name, const char* band_desc,
                   TxMode tx_mode, bool tx_live, bool armed, bool audio_on,
                   int16_t cur_db, int16_t peak_db, uint8_t sig_pct, uint8_t peak_pct,
                   uint8_t gain_db, uint32_t tx_bursts, uint8_t anim,
                   const char* status_msg, bool status_err) {
        freq_hz_ = freq_hz;
        band_name_ = band_name;
        band_desc_ = band_desc;
        tx_mode_ = tx_mode;
        tx_live_ = tx_live;
        armed_ = armed;
        audio_on_ = audio_on;
        cur_db_ = cur_db;
        peak_db_ = peak_db;
        sig_pct_ = sig_pct;
        peak_pct_ = peak_pct;
        gain_db_ = gain_db;
        tx_bursts_ = tx_bursts;
        anim_ = anim;
        status_msg_ = status_msg;
        status_err_ = status_err;
        set_dirty();
    }

   private:
    int64_t freq_hz_{433920000LL};
    const char* band_name_{"433.92M ISM"};
    const char* band_desc_{"Smart Plugs / LilyGO CC1101"};
    TxMode tx_mode_{TxMode::OOK_PING};
    bool tx_live_{false};
    bool armed_{false};
    bool audio_on_{false};
    int16_t cur_db_{-95};
    int16_t peak_db_{-95};
    uint8_t sig_pct_{0};
    uint8_t peak_pct_{0};
    uint8_t gain_db_{10};
    uint32_t tx_bursts_{0};
    uint8_t anim_{0};
    const char* status_msg_{"RX MONITOR LIVE (WHEEL=TUNE)"};
    bool status_err_{false};
};

class LabTrxView : public ui::View {
   public:
    explicit LabTrxView(ui::NavigationView& nav);
    ~LabTrxView();
    LabTrxView(const LabTrxView&) = delete;
    LabTrxView& operator=(const LabTrxView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "NL Bench TRX"; }

   private:
    static constexpr size_t kNumPresets = 6;

    void stop_all_radio();
    void enter_rx_mode();
    void start_tx();
    void stop_tx_return_rx(const char* msg, bool err);
    void select_preset(size_t idx);
    void cycle_tx_mode();
    void toggle_audio();
    void on_stats(const ChannelStatistics& st);
    void on_frame_sync();
    void refresh_hud();

    ui::NavigationView& nav_;
    size_t preset_idx_{1};  // Default 433.920 MHz ISM
    int64_t freq_hz_{433920000LL};
    TxMode tx_mode_{TxMode::OOK_PING};
    bool tx_live_{false};
    bool tx_is_ook_{false};
    bool audio_on_{false};
    uint8_t gain_db_{10};
    int16_t cur_db_{-95};
    int16_t peak_db_{-95};
    uint8_t sig_pct_{0};
    uint8_t peak_pct_{0};
    uint32_t tx_bursts_{0};
    uint8_t frame_div_{0};
    uint8_t anim_{0};
    const char* status_msg_{"RX MONITOR LIVE (WHEEL=TUNE)"};
    bool status_err_{false};
    ook_file_data ook_data_{};

    LabTrxHudCanvas hud{{0, 0, 240, 256}};

    // Bottom 5-button tactile deck (y=260..298)
    ui::Button btn_band{{2, 260, 48, 38}, "BAND"};
    ui::Button btn_mode{{52, 260, 54, 38}, "M:OOK"};
    ui::Button btn_tx{{108, 260, 56, 38}, "TX!"};
    ui::Button btn_aud{{166, 260, 36, 38}, "MUTE"};
    ui::Button btn_clr{{204, 260, 34, 38}, "CLR"};

    MessageHandlerRegistration msg_stats_{
        Message::ID::ChannelStatistics,
        [this](const Message* const p) {
            if (!this->tx_live_) {
                const auto msg = *reinterpret_cast<const ChannelStatisticsMessage*>(p);
                this->on_stats(msg.statistics);
            }
        }};

    MessageHandlerRegistration msg_tx_done_{
        Message::ID::TXProgress,
        [this](const Message* const p) {
            const auto msg = *reinterpret_cast<const TXProgressMessage*>(p);
            if (msg.done && this->tx_live_ && this->tx_is_ook_) {
                this->stop_tx_return_rx("OOK PING SENT -> RX LIVE", false);
            }
        }};

    MessageHandlerRegistration msg_frame_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            this->on_frame_sync();
        }};
};

}  // namespace ui::external_app::lab_trx

#endif
