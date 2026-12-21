/*
 * ARMED-GHOST-v9 PanicWipe - OPSEC Clean-Room Forensics Auditor & Sanitizer Header
 */
#ifndef __UI_PANIC_WIPE_HPP__
#define __UI_PANIC_WIPE_HPP__

#include "ui.hpp"
#include "ui_widget.hpp"
#include "ui_navigation.hpp"
#include "file_path.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace ui::external_app::panic_wipe {

static constexpr size_t NUM_CATS = 4;

struct CatAudit {
    const char* name;
    uint32_t files;
    uint32_t kb;
};

class AuditGaugeCanvas : public ui::Widget {
   public:
    using Widget::Widget;
    void set_audit(const std::array<CatAudit, NUM_CATS>* cats, bool armed, uint32_t wiped);
    void paint(ui::Painter& painter) override;

   private:
    const std::array<CatAudit, NUM_CATS>* cats_{nullptr};
    bool armed_{false};
    uint32_t wiped_{0};
};

class PanicWipeView : public ui::View {
   public:
    explicit PanicWipeView(ui::NavigationView& nav);
    ~PanicWipeView() = default;

    void focus() override;
    std::string title() const override { return "OPSEC Sanitizer"; }

   private:
    void scan_all();
    void scan_dir(const std::filesystem::path& dir, uint32_t& files, uint32_t& kb, uint8_t depth = 0);
    uint32_t purge_dir(const std::filesystem::path& dir, uint8_t depth = 0);
    void execute_wipe();

    ui::NavigationView& nav_;
    std::array<CatAudit, NUM_CATS> cats_{};
    bool armed_{false};
    uint32_t last_wiped_{0};

    // Visual Forensics Artifact Gauge Canvas (y=2..123 -> 240 x 122)
    AuditGaugeCanvas canvas{{0, 2, 240, 122}};

    // Selective Checkboxes (y=128..208)
    ui::Checkbox chk_logs{{6, 128}, 24, "Wipe /LOGS (CSV/TXT)", true};
    ui::Checkbox chk_caps{{6, 148}, 24, "Wipe /CAPTURES (IQ)", true};
    ui::Checkbox chk_media{{6, 168}, 24, "Wipe /BMP /SSTV /SHOTS", true};
    ui::Checkbox chk_sub{{6, 188}, 24, "Wipe /SUBGHZ /OOKFILES", false};
    ui::Checkbox chk_pmem{{6, 208}, 24, "RESET PMEM (CAL/PPM)", false};

    // Safety notice (y=232..247)
    ui::Text txt_status{{2, 232, 236, 16}, "SAFE: /APPS & /FIRMWARE KEPT"};

    // Bottom 2-Stage Action Deck (y=252..294)
    ui::Button btn_scan{{2, 252, 70, 40}, "RESCAN"};
    ui::Button btn_arm{{76, 252, 162, 40}, "ARM SANITIZER"};
};

}  // namespace ui::external_app::panic_wipe

#endif
