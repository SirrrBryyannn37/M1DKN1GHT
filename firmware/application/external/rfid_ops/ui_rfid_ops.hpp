/*
 * HORNET-1 RFID Ops - Oscilloscope Field Analyzer, Wiegand/EM4100/NFC Calculator & Lab TX Header
 */
#ifndef __UI_RFID_OPS_HPP__
#define __UI_RFID_OPS_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "ui_receiver.hpp"
#include "ui_freq_field.hpp"
#include "ui_rssi.hpp"
#include "receiver_model.hpp"
#include "ook_file.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <cstddef>
#include <string>

namespace ui::external_app::rfid_ops {

static constexpr size_t SCOPE_LEN = 54;

enum class RfidTab : uint8_t {
    SCOPE = 0,  // Live RF Oscilloscope Trace + Reader/Tag Pulse Classifier + Audio Envelope
    CARD = 1,   // On-Device HID 26b Wiegand / EM4100 / NFC UID BCC Calculator & .RFID/.NFC Exporter
    LABTX = 2,  // Interlock-gated ISM 13.56M / 915.25M Lab Test Interrogation
    COUNT = 3
};

enum class CardType : uint8_t {
    HID26 = 0,
    EM4100 = 1,
    NFC_UID = 2,
    COUNT = 3
};

struct RfidBand {
    const char* label;
    const char* proto;
    int64_t freq_hz;
    bool tx_ism_ok;
};

class RfidCanvasWidget : public ui::Widget {
   public:
    explicit RfidCanvasWidget(ui::Rect parent_rect) : ui::Widget{parent_rect} {}
    RfidCanvasWidget(const RfidCanvasWidget&) = delete;
    RfidCanvasWidget& operator=(const RfidCanvasWidget&) = delete;

    void paint(ui::Painter& painter) override;

    void set_scope_state(RfidTab tab, size_t band_idx, int32_t live_db, int32_t peak_db,
                         int32_t floor_db, uint32_t bursts, bool field_hot,
                         const std::array<int8_t, SCOPE_LEN>* trace, size_t trace_head,
                         bool sweeping, bool audio_on, bool logging, bool tx_busy,
                         uint16_t tx_cnt, CardType ctype, uint8_t fc, uint16_t cn,
                         uint8_t edit_field, const char* status_msg, bool status_err) {
        tab_ = tab;
        band_idx_ = band_idx;
        live_db_ = live_db;
        peak_db_ = peak_db;
        floor_db_ = floor_db;
        bursts_ = bursts;
        field_hot_ = field_hot;
        trace_ = trace;
        trace_head_ = trace_head;
        sweeping_ = sweeping;
        audio_on_ = audio_on;
        logging_ = logging;
        tx_busy_ = tx_busy;
        tx_cnt_ = tx_cnt;
        ctype_ = ctype;
        fc_ = fc;
        cn_ = cn;
        edit_field_ = edit_field;
        status_msg_ = status_msg;
        status_err_ = status_err;
        set_dirty();
    }

   private:
    RfidTab tab_{RfidTab::SCOPE};
    size_t band_idx_{0};
    int32_t live_db_{-90};
    int32_t peak_db_{-90};
    int32_t floor_db_{-85};
    uint32_t bursts_{0};
    bool field_hot_{false};
    const std::array<int8_t, SCOPE_LEN>* trace_{nullptr};
    size_t trace_head_{0};
    bool sweeping_{false};
    bool audio_on_{false};
    bool logging_{false};
    bool tx_busy_{false};
    uint16_t tx_cnt_{0};
    CardType ctype_{CardType::HID26};
    uint8_t fc_{42};
    uint16_t cn_{1337};
    uint8_t edit_field_{0};  // 0=CardType, 1=FC/Byte0, 2=CardID
    const char* status_msg_{"SCOPE LIVE // TAP [TAB] FOR CARD CALC"};
    bool status_err_{false};
};

class RfidOpsView : public ui::View {
   public:
    explicit RfidOpsView(ui::NavigationView& nav);
    ~RfidOpsView();

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "RFID Ops"; }

   private:
    static constexpr size_t kNumBands = 12;

    ui::NavigationView& nav_;
    RfidTab tab_{RfidTab::SCOPE};
    size_t band_idx_{0};
    int32_t live_db_{-90};
    int32_t peak_db_{-90};
    int32_t floor_db_{-85};
    uint32_t bursts_{0};
    uint16_t tx_cnt_{0};
    bool field_hot_{false};
    bool sweeping_{false};
    bool audio_on_{false};
    bool logging_{false};
    bool tx_busy_{false};
    uint16_t sweep_ticks_{0};
    std::array<int8_t, SCOPE_LEN> trace_{};
    size_t trace_head_{0};

    // Interactive Card Calculator State (Tab 2)
    CardType ctype_{CardType::HID26};
    uint8_t fc_{42};
    uint16_t cn_{1337};
    uint8_t edit_field_{1};  // 0=TYPE, 1=FC, 2=ID

    std::string status_str_{"SCOPE LIVE // [TAB]: CARD CALC & EXPORT"};
    bool status_err_{false};
    ook_file_data ook_data_{};

    // Row 0 (y=0..16): Band + Gains + RSSI
    ui::OptionsField field_band{{0, 0}, 15, {}};
    ui::LNAGainField field_lna{{124, 0}};
    ui::VGAGainField field_vga{{158, 0}};
    ui::RSSI rssi{{192, 0, 48, 16}};

    // Row 1 (y=18..36): Freq + TAB + SWP + AUD
    ui::RxFrequencyField field_freq{{0, 18}, nav_};
    ui::Button btn_tab{{104, 18, 46, 18}, "SCOPE"};
    ui::Button btn_sweep{{152, 18, 42, 18}, "SWP"};
    ui::Button btn_audio{{196, 18, 44, 18}, "MUTE"};

    // Row 2 (y=40..64): Context Action Deck
    ui::Button btn_act1{{0, 40, 58, 24}, "13.56M"};
    ui::Button btn_act2{{60, 40, 58, 24}, "UHF915"};
    ui::Button btn_act3{{120, 40, 62, 24}, "SAVE"};
    ui::Button btn_act4{{184, 40, 56, 24}, "CLR"};

    // Main Multi-Tool Canvas (y=68..302)
    RfidCanvasWidget canvas{{0, 68, 240, 234}};

    MessageHandlerRegistration msg_stats_{
        Message::ID::ChannelStatistics,
        [this](const Message* const p) {
            const auto msg = *reinterpret_cast<const ChannelStatisticsMessage*>(p);
            on_stats(msg.statistics);
        }};

    MessageHandlerRegistration msg_txprog_{
        Message::ID::TXProgress,
        [this](const Message* const p) {
            const auto msg = *reinterpret_cast<const TXProgressMessage*>(p);
            if (msg.done) finish_tx_return_rx();
        }};

    MessageHandlerRegistration msg_tick_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            on_frame_tick();
        }};

    void start_rx_mode();
    void select_band(size_t idx);
    void update_tab_buttons();
    void save_card_or_log();
    void fire_lab_tx();
    void finish_tx_return_rx();
    void on_stats(const ChannelStatistics& stats);
    void on_frame_tick();
    void refresh_hud();
};

}  // namespace ui::external_app::rfid_ops

#endif /* __UI_RFID_OPS_HPP__ */
