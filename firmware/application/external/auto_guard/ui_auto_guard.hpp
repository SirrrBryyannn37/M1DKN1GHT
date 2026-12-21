/*
 * M1DKN1GHT AutoGuard & Keyfob RTX - RollJam Alarm + Keyfob Copy -> Vault -> Replay/Loop TX Header
 */
#ifndef __UI_AUTO_GUARD_HPP__
#define __UI_AUTO_GUARD_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "receiver_model.hpp"
#include "transmitter_model.hpp"
#include "capture_thread.hpp"
#include "replay_thread.hpp"
#include "replay_schedule.hpp"
#include "io_convert.hpp"
#include "metadata_file.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <cstddef>
#include <memory>
#include <string>

namespace ui::external_app::auto_guard {

static constexpr size_t MAX_FOBS = 12;

enum class FobTab : uint8_t {
    GUARD = 0,  // Dual-Band 315/433 RollJam Shield + 1-Tap Copy Fob + Instant TX Fob
    VAULT = 1,  // Saved Copied /KEYFOBS/*.C16 Library + TX 1x / LOOP + ARM Toggle
};

struct FobEntry {
    bool used{false};
    std::filesystem::path path{};
    char name[20]{};
    int64_t freq_hz{315000000LL};
    uint32_t sample_rate{500000u};
    uint32_t size_kb{0};
};

class AutoGuardCanvas : public ui::Widget {
   public:
    explicit AutoGuardCanvas(ui::Rect r) : ui::Widget{r} {}
    AutoGuardCanvas(const AutoGuardCanvas&) = delete;
    AutoGuardCanvas& operator=(const AutoGuardCanvas&) = delete;

    void set_state(FobTab tab, uint8_t p315, uint8_t pk315, uint8_t p433, uint8_t pk433,
                   bool jam315, bool jam433, uint16_t fob_clicks, uint16_t jam_events,
                   uint8_t copy_band, bool capturing, bool replaying, bool loop_tx,
                   uint16_t tx_cnt, const char* copied_name, bool has_copied,
                   const std::array<FobEntry, MAX_FOBS>* vault, size_t vault_cnt, size_t vault_sel,
                   bool has_gps, bool live_gps, float lat, float lon,
                   const char* status_msg, bool status_err) {
        tab_ = tab;
        p315_ = p315; pk315_ = pk315; p433_ = p433; pk433_ = pk433;
        jam315_ = jam315; jam433_ = jam433;
        fob_clicks_ = fob_clicks; jam_events_ = jam_events;
        copy_band_ = copy_band;
        capturing_ = capturing; replaying_ = replaying; loop_tx_ = loop_tx;
        tx_cnt_ = tx_cnt;
        copied_name_ = copied_name; has_copied_ = has_copied;
        vault_ = vault; vault_cnt_ = vault_cnt; vault_sel_ = vault_sel;
        has_gps_ = has_gps; live_gps_ = live_gps; lat_ = lat; lon_ = lon;
        status_msg_ = status_msg; status_err_ = status_err;
        set_dirty();
    }
    void paint(ui::Painter& painter) override;

   private:
    FobTab tab_{FobTab::GUARD};
    uint8_t p315_{0}, pk315_{0}, p433_{0}, pk433_{0};
    bool jam315_{false}, jam433_{false};
    uint16_t fob_clicks_{0}, jam_events_{0};
    uint8_t copy_band_{0};
    bool capturing_{false}, replaying_{false}, loop_tx_{false};
    uint16_t tx_cnt_{0};
    const char* copied_name_{"NONE"};
    bool has_copied_{false};
    const std::array<FobEntry, MAX_FOBS>* vault_{nullptr};
    size_t vault_cnt_{0}, vault_sel_{0};
    bool has_gps_{false}, live_gps_{false};
    float lat_{0.0f}, lon_{0.0f};
    const char* status_msg_{"PRESS FOB & TAP [COPY] -> [TX FOB]"};
    bool status_err_{false};
};

class AutoGuardView : public ui::View {
   public:
    explicit AutoGuardView(ui::NavigationView& nav);
    ~AutoGuardView();

    AutoGuardView(const AutoGuardView&) = delete;
    AutoGuardView& operator=(const AutoGuardView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "Keyfob Copy/RTX"; }

   private:
    ui::NavigationView& nav_;
    FobTab tab_{FobTab::GUARD};
    uint8_t idx_{0};
    uint8_t settle_{0};
    uint8_t p_[2]{0, 0};
    uint8_t pk_[2]{0, 0};
    uint8_t flr_[2]{20, 20};
    uint8_t streak_[2]{0, 0};
    bool jam_[2]{false, false};
    uint16_t fob_clicks_{0};
    uint16_t jam_events_{0};
    uint16_t tx_cnt_{0};
    uint8_t copy_band_{0};  // 0=315M, 1=433.92M, 2=390M, 3=868.35M, 4=915M
    bool capturing_{false};
    bool replaying_{false};
    bool loop_tx_{false};
    bool ready_signal_{false};
    uint16_t cap_ticks_{0};

    float my_lat_{0.0f};
    float my_lon_{0.0f};
    bool has_live_gps_{false};
    bool has_home_gps_{false};

    std::filesystem::path active_path_{};
    capture_metadata active_meta_{315000000LL, 500000u};
    char copied_name_[24]{"NONE"};
    std::array<FobEntry, MAX_FOBS> vault_{};
    size_t vault_cnt_{0};
    size_t vault_sel_{0};

    std::unique_ptr<CaptureThread> capture_thread_{};
    std::unique_ptr<ReplayThread> replay_thread_{};

    std::string status_str_{"HOLD FOB NEAR ANT -> [COPY] -> [TX]"};
    bool status_err_{false};

    AutoGuardCanvas canvas{{0, 0, 240, 256}};
    ui::Button btn_b1{{2, 260, 48, 38}, "COPY"};
    ui::Button btn_b2{{52, 260, 48, 38}, "TX!"};
    ui::Button btn_b3{{102, 260, 46, 38}, "315M"};
    ui::Button btn_b4{{150, 260, 46, 38}, "VAULT"};
    ui::Button btn_b5{{198, 260, 40, 38}, "CLR"};

    MessageHandlerRegistration msg_rssi_{
        Message::ID::RSSIStatistics,
        [this](const Message* const p) {
            on_rssi(static_cast<const RSSIStatisticsMessage*>(p)->statistics);
        }};

    MessageHandlerRegistration msg_cap_done_{
        Message::ID::CaptureThreadDone,
        [this](const Message* const p) {
            on_capture_done(static_cast<const CaptureThreadDoneMessage*>(p)->error);
        }};

    MessageHandlerRegistration msg_rep_done_{
        Message::ID::ReplayThreadDone,
        [this](const Message* const p) {
            on_replay_done(static_cast<const ReplayThreadDoneMessage*>(p)->return_code);
        }};

    MessageHandlerRegistration msg_gps_{
        Message::ID::GPSPosData,
        [this](const Message* const p) {
            on_gps(*static_cast<const GPSPosDataMessage*>(p));
        }};

    MessageHandlerRegistration msg_tick_{
        Message::ID::DisplayFrameSync,
        [this](const Message* const) {
            on_tick();
        }};

    void load_home_gps();
    void scan_vault();
    void stop_all();
    void enter_guard_rx();
    void start_copy();
    void stop_copy(bool auto_done);
    void start_replay(const std::filesystem::path& path, const capture_metadata& meta, bool loop);
    void stop_replay(bool resume_rx);
    void toggle_arm();
    void update_buttons();
    void log_gps_csv(const char* kind, const char* info, int64_t f);
    void on_rssi(const RSSIStatistics& st);
    void on_gps(const GPSPosDataMessage& msg);
    void on_capture_done(uint32_t err);
    void on_replay_done(uint32_t rc);
    void on_tick();
    void refresh();
};

}  // namespace ui::external_app::auto_guard

#endif
