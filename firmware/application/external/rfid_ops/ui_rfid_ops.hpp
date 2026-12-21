/*
 * M1DKN1GHT RFID Ops - Full Copy -> Vault -> TX/Emulate/Loop/Fuzz RFID & NFC Transceiver Header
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
#include "transmitter_model.hpp"
#include "capture_thread.hpp"
#include "replay_thread.hpp"
#include "replay_schedule.hpp"
#include "io_convert.hpp"
#include "metadata_file.hpp"
#include "ook_file.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <cstddef>
#include <memory>
#include <string>

namespace ui::external_app::rfid_ops {

static constexpr size_t SCOPE_LEN = 54;
static constexpr size_t MAX_VAULT = 12;

enum class RfidTab : uint8_t {
    SCAN = 0,
    BADGE = 1,
    VAULT = 2,
    HELP = 3,
    COUNT = 4
};

enum class CardType : uint8_t {
    HID26 = 0,
    EM4100 = 1,
    NFC_UID = 2,
    UHF_EPC = 3,
    COUNT = 4
};

struct RfidBand {
    const char* label;
    const char* proto;
    int64_t freq_hz;
};

struct VaultItem {
    bool used{false};
    std::filesystem::path path{};
    char name[20]{};
    int64_t freq_hz{13560000LL};
    uint32_t sample_rate{500000u};
    uint32_t size_kb{0};
};

class RfidCanvasWidget : public ui::Widget {
   public:
    explicit RfidCanvasWidget(ui::Rect parent_rect) : ui::Widget{parent_rect} {}
    RfidCanvasWidget(const RfidCanvasWidget&) = delete;
    RfidCanvasWidget& operator=(const RfidCanvasWidget&) = delete;

    void paint(ui::Painter& painter) override;

    void set_scope_state(RfidTab tab, size_t band_idx, uint8_t live_pct, uint8_t peak_pct,
                         uint32_t bursts, bool field_hot,
                         const std::array<uint8_t, SCOPE_LEN>* trace, size_t trace_head,
                         bool sweeping, bool capturing, bool replaying,
                         bool loop_tx, bool tx_ook, uint16_t tx_cnt,
                         CardType ctype, uint8_t fc, uint16_t cn, uint8_t edit_field,
                         const char* copied_name, bool has_copied,
                         const std::array<VaultItem, MAX_VAULT>* vault, size_t vault_cnt, size_t vault_sel,
                         bool has_gps, bool live_gps, float lat, float lon,
                         const char* status_msg, bool status_err) {
        tab_ = tab;
        band_idx_ = band_idx;
        live_pct_ = live_pct;
        peak_pct_ = peak_pct;
        bursts_ = bursts;
        field_hot_ = field_hot;
        trace_ = trace;
        trace_head_ = trace_head;
        sweeping_ = sweeping;
        capturing_ = capturing;
        replaying_ = replaying;
        loop_tx_ = loop_tx;
        tx_ook_ = tx_ook;
        tx_cnt_ = tx_cnt;
        ctype_ = ctype;
        fc_ = fc;
        cn_ = cn;
        edit_field_ = edit_field;
        copied_name_ = copied_name;
        has_copied_ = has_copied;
        vault_ = vault;
        vault_cnt_ = vault_cnt;
        vault_sel_ = vault_sel;
        has_gps_ = has_gps;
        live_gps_ = live_gps;
        lat_ = lat;
        lon_ = lon;
        status_msg_ = status_msg;
        status_err_ = status_err;
        set_dirty();
    }

   private:
    RfidTab tab_{RfidTab::SCAN};
    size_t band_idx_{0};
    uint8_t live_pct_{0};
    uint8_t peak_pct_{0};
    uint32_t bursts_{0};
    bool field_hot_{false};
    const std::array<uint8_t, SCOPE_LEN>* trace_{nullptr};
    size_t trace_head_{0};
    bool sweeping_{false};
    bool capturing_{false};
    bool replaying_{false};
    bool loop_tx_{false};
    bool tx_ook_{false};
    uint16_t tx_cnt_{0};
    CardType ctype_{CardType::HID26};
    uint8_t fc_{42};
    uint16_t cn_{1337};
    uint8_t edit_field_{1};
    const char* copied_name_{"NONE"};
    bool has_copied_{false};
    const std::array<VaultItem, MAX_VAULT>* vault_{nullptr};
    size_t vault_cnt_{0};
    size_t vault_sel_{0};
    bool has_gps_{false};
    bool live_gps_{false};
    float lat_{0.0f};
    float lon_{0.0f};
    const char* status_msg_{"HOLD NEAR BADGE -> TAP [COPY]"};
    bool status_err_{false};
};

class RfidOpsView : public ui::View {
   public:
    explicit RfidOpsView(ui::NavigationView& nav);
    ~RfidOpsView();

    RfidOpsView(const RfidOpsView&) = delete;
    RfidOpsView& operator=(const RfidOpsView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "RFID / NFC RTX"; }

   private:
    static constexpr size_t kNumBands = 12;

    ui::NavigationView& nav_;
    RfidTab tab_{RfidTab::SCAN};
    size_t band_idx_{0};
    uint8_t live_pct_{0};
    uint8_t peak_pct_{0};
    uint8_t floor_pct_{18};
    uint32_t bursts_{0};
    uint16_t tx_cnt_{0};
    bool field_hot_{false};
    bool sweeping_{false};
    bool audio_on_{false};
    bool capturing_{false};
    bool replaying_{false};
    bool loop_tx_{false};
    bool tx_ook_{false};
    bool ready_signal_{false};
    uint16_t sweep_ticks_{0};
    uint16_t cap_ticks_{0};
    std::array<uint8_t, SCOPE_LEN> trace_{};
    size_t trace_head_{0};

    CardType ctype_{CardType::HID26};
    uint8_t fc_{42};
    uint16_t cn_{1337};
    uint8_t edit_field_{1};

    float my_lat_{0.0f};
    float my_lon_{0.0f};
    bool has_live_gps_{false};
    bool has_home_gps_{false};

    std::filesystem::path active_cap_path_{};
    capture_metadata active_cap_meta_{13560000LL, 500000u};
    char copied_name_[24]{"NONE"};
    std::array<VaultItem, MAX_VAULT> vault_{};
    size_t vault_cnt_{0};
    size_t vault_sel_{0};

    std::unique_ptr<CaptureThread> capture_thread_{};
    std::unique_ptr<ReplayThread> replay_thread_{};

    char status_buf_[48]{"HOLD NEAR BADGE -> [COPY] -> [TX]"};
    bool status_err_{false};
    ook_file_data ook_data_{};

    ui::OptionsField field_band{{0, 0}, 15, {}};
    ui::LNAGainField field_lna{{124, 0}};
    ui::VGAGainField field_vga{{158, 0}};
    ui::RSSI rssi{{192, 0, 48, 16}};

    ui::RxFrequencyField field_freq{{0, 18}, nav_};
    ui::Button btn_tab{{104, 18, 46, 18}, "SCAN"};
    ui::Button btn_sweep{{152, 18, 42, 18}, "AUTO"};
    ui::Button btn_audio{{196, 18, 44, 18}, "BEEP"};

    ui::Button btn_act1{{0, 40, 58, 24}, "COPY"};
    ui::Button btn_act2{{60, 40, 58, 24}, "TX CPY"};
    ui::Button btn_act3{{120, 40, 62, 24}, "UHF/HF"};
    ui::Button btn_act4{{184, 40, 56, 24}, "CLR"};

    RfidCanvasWidget canvas{{0, 68, 240, 234}};

    MessageHandlerRegistration msg_rssi_{
        Message::ID::RSSIStatistics,
        [this](const Message* const p) {
            on_rssi(static_cast<const RSSIStatisticsMessage*>(p)->statistics);
        }};

    MessageHandlerRegistration msg_txprog_{
        Message::ID::TXProgress,
        [this](const Message* const p) {
            if (static_cast<const TXProgressMessage*>(p)->done) finish_ook_tx_return_rx();
        }};

    MessageHandlerRegistration msg_replay_done_{
        Message::ID::ReplayThreadDone,
        [this](const Message* const p) {
            on_replay_done(static_cast<const ReplayThreadDoneMessage*>(p)->return_code);
        }};

    MessageHandlerRegistration msg_cap_done_{
        Message::ID::CaptureThreadDone,
        [this](const Message* const p) {
            on_capture_done(static_cast<const CaptureThreadDoneMessage*>(p)->error);
        }};

    MessageHandlerRegistration msg_gps_{
        Message::ID::GPSPosData,
        [this](const Message* const p) {
            on_gps(*static_cast<const GPSPosDataMessage*>(p));
        }};

    MessageHandlerRegistration msg_tick_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            on_frame_tick();
        }};

    void set_status(const char* s, bool err = false);
    void load_home_gps();
    void scan_vault();
    void stop_all_radio();
    void start_rx_mode();
    void start_copy_capture();
    void stop_copy_capture(bool auto_finished);
    void start_replay_tx(const std::filesystem::path& path, const capture_metadata& meta, bool loop);
    void stop_replay_tx(bool resume_rx);
    void fire_badge_ook_tx(bool inc_cn);
    void finish_ook_tx_return_rx();
    void toggle_arm();
    void select_band(size_t idx);
    void update_tab_buttons();
    void save_badge_file();
    void log_badge_gps(const char* action, const char* detail);
    void on_rssi(const RSSIStatistics& stats);
    void on_gps(const GPSPosDataMessage& msg);
    void on_capture_done(uint32_t err);
    void on_replay_done(uint32_t rc);
    void on_frame_tick();
    void refresh_hud();
};

}  // namespace ui::external_app::rfid_ops

#endif
