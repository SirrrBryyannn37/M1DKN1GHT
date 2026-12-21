/*
 * M1DKN1GHT All-RF Arsenal Hub - 1-Tap Master Launcher for ALL 135 RX, TX & RTX Tools Header
 */
#ifndef __UI_TX_VAULT_HPP__
#define __UI_TX_VAULT_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"

#include <cstdint>
#include <cstddef>
#include <string>

namespace ui::external_app::tx_vault {

struct VaultTool {
    const char* name;
    const char* id;
    const char* desc;
    uint8_t cat;   // 0..11 across RTX, TX, and RX
    uint8_t kind;  // 0=RX, 1=TX, 2=RTX
};

class TxVaultCanvas : public ui::Widget {
   public:
    explicit TxVaultCanvas(ui::Rect parent_rect) : ui::Widget{parent_rect} {}
    TxVaultCanvas(const TxVaultCanvas&) = delete;
    TxVaultCanvas& operator=(const TxVaultCanvas&) = delete;

    void paint(ui::Painter& painter) override;

    void set_state(uint8_t cat, size_t sel, bool armed, bool has_flag, const char* msg) {
        cat_ = cat;
        sel_ = sel;
        armed_ = armed;
        has_flag_ = has_flag;
        msg_ = msg;
        set_dirty();
    }

   private:
    uint8_t cat_{0};
    size_t sel_{0};
    bool armed_{false};
    bool has_flag_{false};
    const char* msg_{"WHEEL=SCROLL | L/R=TAB | OPEN=RUN"};
};

class TxVaultView : public ui::View {
   public:
    explicit TxVaultView(ui::NavigationView& nav);
    ~TxVaultView() = default;
    TxVaultView(const TxVaultView&) = delete;
    TxVaultView& operator=(const TxVaultView&) = delete;

    void focus() override;
    bool on_encoder(const ui::EncoderEvent delta) override;
    bool on_key(const ui::KeyEvent key) override;
    std::string title() const override { return "ALL 147 RF"; }

   private:
    size_t cat_count() const;
    const VaultTool* selected_tool() const;
    void launch_selected();
    void toggle_arm();
    void refresh();

    ui::NavigationView& nav_;
    uint8_t cat_{0};
    size_t sel_{0};
    const char* status_msg_{"WHEEL=SCROLL | L/R=TAB | OPEN=RUN"};

    TxVaultCanvas canvas{{0, 0, 240, 260}};

    ui::Button btn_cat{{2, 262, 54, 40}, "RTX"};
    ui::Button btn_prev{{58, 262, 34, 40}, "UP"};
    ui::Button btn_next{{94, 262, 34, 40}, "DN"};
    ui::Button btn_open{{130, 262, 54, 40}, "OPEN"};
    ui::Button btn_arm{{186, 262, 52, 40}, "ARM?"};
};

}  // namespace ui::external_app::tx_vault

#endif
