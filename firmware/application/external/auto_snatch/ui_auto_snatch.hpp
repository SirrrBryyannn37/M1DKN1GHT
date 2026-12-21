/*
 * M1DKN1GHT AutoSnatch RTX - Close-Call Auto-Snatch & Replay RTX Header
 */
#ifndef __UI_AUTO_SNATCH_HPP__
#define __UI_AUTO_SNATCH_HPP__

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
#include "file.hpp"

#include <array>
#include <cstdint>
#include <cstddef>
#include <memory>
#include <string>

namespace ui::external_app::auto_snatch {

static constexpr size_t NUM_CH = 6;
static constexpr size_t MAX_SNATCH = 12;

enum class SnatchTab : uint8_t {
    LIVE = 0,
    VAULT = 1,
};

struct SnatchItem {
    bool used{false};
    std::filesystem::path path{};
    char name[20]{};
    int64_t freq_hz{433920000LL};
    uint32_t sample_rate{500000u};
    uint32_t size_kb{0};
};

class AutoSnatchCanvas : public ui::Widget {
   public:
    explicit AutoSnatchCanvas(ui::Rect r) : ui::Widget{r} {}
    AutoSnatchCanvas(const AutoSnatchCanvas&) = delete;
    AutoSnatchCanvas& operator=(const AutoSnatchCanvas&) = delete;

    void set_state(SnatchTab tab, uint8_t bank, uint8_t cur_idx,
                   const std::array<uint8_t, NUM_CH>* pcts,
                   const std::array<uint8_t, NUM_CH>* flrs,
                   int64_t custom_freq, int32_t step_off_hz,
                   bool auto_arm, bool capturing, bool replaying, bool loop_tx,
                   uint16_t snatch_cnt, uint16_t tx_cnt,
                   const char* last_name, int64_t last_freq, uint8_t last_rssi, uint16_t last_ms,
                   const std::array<SnatchItem, MAX_SNATCH>* vault, size_t vcnt, size_t vsel,
                   bool has_gps, bool live_gps, float lat, float lon,
                   const char* status_msg, bool status_err) {
        tab_ = tab; bank_ = bank; cur_idx_ = cur_idx;
        pcts_ = pcts; flrs_ = flrs;
        custom_freq_ = custom_freq; step_off_hz_ = step_off_hz;
        auto_arm_ = auto_arm; capturing_ = capturing; replaying_ = replaying; loop_tx_ = loop_tx;
        snatch_cnt_ = snatch_cnt; tx_cnt_ = tx_cnt;
        last_name_ = last_name; last_freq_ = last_freq; last_rssi_ = last_rssi; last_ms_ = last_ms;
        vault_ = vault; vcnt_ = vcnt; vsel_ = vsel;
        has_gps_ = has_gps; live_gps_ = live_gps; lat_ = lat; lon_ = lon;
        status_msg_ = status_msg; status_err_ = status_err;
        set_dirty();
    }
    void paint(ui::Painter& painter) override;

   private:
    SnatchTab tab_{SnatchTab::LIVE};
    uint8_t bank_{0};
    uint8_t cur_idx_{0};
    const std::array<uint8_t, NUM_CH>* pcts_{nullptr};
    const std::array<uint8_t, NUM_CH>* flrs_{nullptr};
    int64_t custom_freq_{433920000LL};
    int32_t step_off_hz_{0};
    bool auto_arm_{true};
    bool capturing_{false};
    bool replaying_{false};
    bool loop_tx_{false};
    uint16_t snatch_cnt_{0};
    uint16_t tx_cnt_{0};
    const char* last_name_{"NONE"};
    int64_t last_freq_{433920000LL};
    uint8_t last_rssi_{0};
    uint16_t last_ms_{0};
    const std::array<SnatchItem, MAX_SNATCH>* vault_{nullptr};
    size_t vcnt_{0};
    size_t vsel_{0};
    bool has_gps_{false};
    bool live_gps_{false};
    float lat_{0.0f};
    float lon_{0.0f};
    const char* status_msg_{"CLOSE-CALL AUTO-SNATCH READY"};
    bool status_err_{false};
};

class AutoSnatchView : public ui::View {
   public:
    explicit AutoSnatchView(ui::NavigationView& nav);
    ~AutoSnatchView();

    AutoSnatchView(const AutoSnatchView&) = delete;
    AutoSnatchView& operator=(const AutoSnatchView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    std::string title() const override { return "AutoSnatch"; }

   private:
    ui::NavigationView& nav_;
    SnatchTab tab_{SnatchTab::LIVE};
    uint8_t bank_{0};  // 0=ISM6, 1=VHF/UHF, 2=CUSTOM
    uint8_t ch_idx_{0};
    uint8_t settle_{0};
    std::array<uint8_t, NUM_CH> pcts_{};
    std::array<uint8_t, NUM_CH> flrs_{20, 20, 20, 20, 20, 20};
    int64_t custom_freq_{433920000LL};
    int32_t step_off_hz_{0};
    bool auto_arm_{true};
    bool capturing_{false};
    bool replaying_{false};
    bool loop_tx_{false};
    bool ready_signal_{false};
    uint16_t cap_ticks_{0};
    uint16_t cooldown_ticks_{0};
    uint16_t snatch_cnt_{0};
    uint16_t tx_cnt_{0};

    float my_lat_{0.0f};
    float my_lon_{0.0f};
    bool has_live_gps_{false};
    bool has_home_gps_{false};

    std::filesystem::path active_path_{};
    capture_metadata active_meta_{433920000LL, 500000u};
    char last_name_[24]{"NONE"};
    uint8_t last_rssi_{0};
    uint16_t last_ms_{0};

    std::array<SnatchItem, MAX_SNATCH> vault_{};
    size_t vcnt_{0};
    size_t vsel_{0};

    std::unique_ptr<CaptureThread> capture_thread_{};
    std::unique_ptr<ReplayThread> replay_thread_{};

    std::string status_str_{"CLOSE-CALL ARMED - WAITING SPIKE"};
    bool status_err_{false};

    AutoSnatchCanvas canvas{{0, 0, 240, 256}};
    ui::Button btn_b1{{2, 260, 48, 38}, "TX 1x"};
    ui::Button btn_b2{{52, 260, 48, 38}, "LOOP"};
    ui::Button btn_b3{{102, 260, 46, 38}, "BANK"};
    ui::Button btn_b4{{150, 260, 46, 38}, "VAULT"};
    ui::Button btn_b5{{198, 260, 40, 38}, "ARM?"};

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

    int64_t freq_for(uint8_t bank, uint8_t idx) const;
    void load_home_gps();
    void scan_vault();
    void stop_all();
    void enter_scan_rx();
    void start_snatch(int64_t freq_hz, uint8_t trigger_rssi);
    void stop_snatch(bool auto_done);
    void start_replay(const std::filesystem::path& path, const capture_metadata& meta, bool loop);
    void stop_replay(bool resume_rx);
    void toggle_arm();
    void update_buttons();
    void log_gps_csv(const char* kind, const char* info, int64_t f, uint8_t rssi);
    void on_rssi(const RSSIStatistics& st);
    void on_gps(const GPSPosDataMessage& msg);
    void on_capture_done(uint32_t err);
    void on_replay_done(uint32_t rc);
    void on_tick();
    void refresh();
};

}  // namespace ui::external_app::auto_snatch

#endif
