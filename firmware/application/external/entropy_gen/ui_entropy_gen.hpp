/*
 * ARMED-GHOST-v9 EntropyGen - Air-Gapped RF-Noise TRNG OPSEC Key & MAC Generator Header
 */
#ifndef __UI_ENTROPY_GEN_HPP__
#define __UI_ENTROPY_GEN_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "radio_state.hpp"
#include "message.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::entropy_gen {

class EntropyMatrixCanvas : public ui::Widget {
   public:
    using Widget::Widget;
    void set_pool(const std::array<uint8_t, 64>* pool, uint32_t bits_collected, uint8_t mode);
    void paint(ui::Painter& painter) override;

   private:
    const std::array<uint8_t, 64>* pool_{nullptr};
    uint32_t bits_{0};
    uint8_t mode_{0};
};

class EntropyGenView : public ui::View {
   public:
    explicit EntropyGenView(ui::NavigationView& nav);
    ~EntropyGenView();

    EntropyGenView(const EntropyGenView&) = delete;
    EntropyGenView& operator=(const EntropyGenView&) = delete;

    void focus() override;
    std::string title() const override { return "RF Entropy TRNG"; }

   private:
    void mix_entropy(uint32_t sample);
    uint8_t next_byte();
    void regenerate_outputs();

    ui::NavigationView& nav_;
    RxRadioState radio_state_{2400000000u, 15000000, 20000000, ReceiverModel::Mode::Capture};

    std::array<uint8_t, 64> pool_{};
    uint32_t state_[4]{0x9E3779B9u, 0x243F6A88u, 0xB7E15162u, 0x8AED2A6Au};
    uint32_t bits_collected_{0};
    size_t write_pos_{0};
    uint8_t mode_{0};  // 0=PASS+MAC, 1=256-BIT HEX KEY

    // 2D Live RF Thermal Noise Bit-Matrix Visualizer (y=2..123 -> 240 x 122)
    EntropyMatrixCanvas canvas{{0, 2, 240, 122}};

    // Generated Air-Gapped Credentials (NEVER written to SD!)
    ui::Text lbl_mac{{4, 126, 232, 16}, "OPSEC RANDOMIZED MAC (LAA):"};
    ui::Text txt_mac{{4, 142, 232, 16}, "02:00:00:00:00:00"};

    ui::Text lbl_key{{4, 160, 232, 16}, "RF-TRNG 24-CHAR PASSPHRASE:"};
    ui::Text txt_key1{{4, 176, 232, 16}, "HARVESTING RF NOISE..."};
    ui::Text txt_key2{{4, 192, 232, 16}, "AIR-GAPPED (ZERO SD WRITE)"};
    ui::Text txt_key3{{4, 208, 232, 16}, ""};

    ui::Text txt_info{{4, 230, 232, 16}, "SOURCE: MAX2837 ADC THERMAL LSB"};

    // Bottom Control Deck (y=252..294)
    ui::Button btn_gen{{2, 252, 114, 40}, "GENERATE NEW"};
    ui::Button btn_mode{{120, 252, 118, 40}, "PASS / HEX256"};

    MessageHandlerRegistration msg_rssi_{
        Message::ID::RSSIStatistics,
        [this](const Message* const p) {
            const auto msg = static_cast<const RSSIStatisticsMessage*>(p);
            uint32_t s = (static_cast<uint32_t>(msg->statistics.min) << 16) ^
                         (static_cast<uint32_t>(msg->statistics.count) << 8) ^
                         static_cast<uint32_t>(msg->statistics.max) ^
                         static_cast<uint32_t>(msg->statistics.accumulator);
            this->mix_entropy(s);
        }};
};

}  // namespace ui::external_app::entropy_gen

#endif
