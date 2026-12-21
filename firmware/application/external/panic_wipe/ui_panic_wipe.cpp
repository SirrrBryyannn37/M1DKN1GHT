/*
 * ARMED-GHOST-v9 PanicWipe - OPSEC Clean-Room Forensics Auditor & Sanitizer
 */
#include "ui_panic_wipe.hpp"

#include "file.hpp"
#include "portapack_persistent_memory.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_5x8.hpp"

using namespace portapack;

namespace ui::external_app::panic_wipe {

void AuditGaugeCanvas::set_audit(const std::array<CatAudit, NUM_CATS>* cats, bool armed, uint32_t wiped) {
    cats_ = cats;
    armed_ = armed;
    wiped_ = wiped;
    set_dirty();
}

void AuditGaugeCanvas::paint(ui::Painter& painter) {
    const auto r = screen_rect();
    const ui::Color bg(6, 9, 16);
    painter.fill_rectangle(r, bg);
    painter.draw_rectangle(r, armed_ ? ui::Color(255, 58, 48) : ui::Color(28, 136, 255));

    painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(r.top() + 5)},
                        ui::font::fixed_5x8,
                        armed_ ? ui::Color(255, 72, 62) : ui::Color(92, 212, 255),
                        bg,
                        armed_ ? "ARMED! TAP AGAIN TO SANITIZE SD" : "M1DKN1GHT SD FORENSICS AUDIT");

    if (!cats_) return;

    uint32_t max_kb = 16;
    for (const auto& c : *cats_) if (c.kb > max_kb) max_kb = c.kb;

    for (size_t i = 0; i < NUM_CATS; ++i) {
        const auto& c = (*cats_)[i];
        int16_t ry = static_cast<int16_t>(r.top() + 18 + static_cast<int16_t>(i) * 24);
        std::string info = std::string(c.name) + "  " + to_string_dec_uint(c.files) + "f / " + to_string_dec_uint(c.kb) + "KB";
        painter.draw_string({static_cast<ui::Coord>(r.left() + 6), ry}, ui::font::fixed_5x8,
                            c.files > 0 ? ui::Color(236, 244, 255) : ui::Color(108, 146, 204), bg, info);

        int16_t bx = static_cast<int16_t>(r.left() + 6);
        int16_t by = static_cast<int16_t>(ry + 10);
        painter.fill_rectangle({bx, by, 228, 8}, ui::Color(10, 22, 46));
        int16_t fw = static_cast<int16_t>((static_cast<uint64_t>(c.kb) * 226ULL) / max_kb);
        if (c.files > 0 && fw < 4) fw = 4;
        if (fw > 226) fw = 226;

        ui::Color col = armed_ ? ui::Color(255, 58, 48)
                      : (i == 0 ? ui::Color(92, 212, 255)
                       : i == 1 ? ui::Color(28, 136, 255)
                       : i == 2 ? ui::Color(56, 172, 255)
                                : ui::Color(0, 224, 128));
        if (fw > 0) painter.fill_rectangle({static_cast<ui::Coord>(bx + 1), static_cast<ui::Coord>(by + 1), fw, 6}, col);
    }

    if (wiped_ > 0) {
        painter.draw_string({static_cast<ui::Coord>(r.left() + 6), static_cast<ui::Coord>(r.bottom() - 10)},
                            ui::font::fixed_5x8, ui::Color(0, 224, 128), bg,
                            "LAST RUN SANITIZED: " + to_string_dec_uint(wiped_) + " FILES");
    }
}

PanicWipeView::PanicWipeView(ui::NavigationView& nav)
    : nav_{nav} {
    cats_[0] = {"LOGS     ", 0, 0};
    cats_[1] = {"CAPTURES ", 0, 0};
    cats_[2] = {"BMP/MEDIA", 0, 0};
    cats_[3] = {"SUB/OOK  ", 0, 0};

    add_children({
        &canvas,
        &chk_logs,
        &chk_caps,
        &chk_media,
        &chk_sub,
        &chk_pmem,
        &txt_status,
        &btn_scan,
        &btn_arm,
    });

    txt_status.set_style(ui::Theme::getInstance()->fg_cyan);

    auto disarm_on_change = [this](ui::Checkbox&, bool) {
        if (armed_) {
            armed_ = false;
            btn_arm.set_text("ARM SANITIZER");
            txt_status.set("DISARMED - TARGETS CHANGED");
            txt_status.set_style(ui::Theme::getInstance()->fg_cyan);
            canvas.set_audit(&cats_, armed_, last_wiped_);
        }
    };
    chk_logs.on_select = disarm_on_change;
    chk_caps.on_select = disarm_on_change;
    chk_media.on_select = disarm_on_change;
    chk_sub.on_select = disarm_on_change;
    chk_pmem.on_select = disarm_on_change;

    btn_scan.on_select = [this](ui::Button&) {
        armed_ = false;
        btn_arm.set_text("ARM SANITIZER");
        scan_all();
    };

    btn_arm.on_select = [this](ui::Button&) {
        if (!armed_) {
            armed_ = true;
            btn_arm.set_text("CONFIRM WIPE!");
            txt_status.set("ARMED: TAP CONFIRM TO ERASE!");
            txt_status.set_style(ui::Theme::getInstance()->fg_red);
            canvas.set_audit(&cats_, armed_, last_wiped_);
        } else {
            execute_wipe();
        }
    };

    scan_all();
}

void PanicWipeView::focus() {
    btn_scan.focus();
}

void PanicWipeView::scan_dir(const std::filesystem::path& dir, uint32_t& files, uint32_t& kb, uint8_t depth) {
    if (depth > 2) return;
    for (const auto& entry : std::filesystem::directory_iterator(dir, u"*")) {
        auto full = dir / entry.path();
        if (std::filesystem::is_directory(entry.status())) {
            scan_dir(full, files, kb, static_cast<uint8_t>(depth + 1));
        } else if (std::filesystem::is_regular_file(entry.status())) {
            files++;
            kb += static_cast<uint32_t>((entry.size() + 1023) / 1024);
        }
    }
}

uint32_t PanicWipeView::purge_dir(const std::filesystem::path& dir, uint8_t depth) {
    if (depth > 2) return 0;
    uint32_t count = 0;
    for (const auto& entry : std::filesystem::directory_iterator(dir, u"*")) {
        auto full = dir / entry.path();
        if (std::filesystem::is_directory(entry.status())) {
            count += purge_dir(full, static_cast<uint8_t>(depth + 1));
        } else if (std::filesystem::is_regular_file(entry.status())) {
            if (delete_file(full).code() == FR_OK) count++;
        }
    }
    return count;
}

void PanicWipeView::scan_all() {
    for (auto& c : cats_) { c.files = 0; c.kb = 0; }
    scan_dir(logs_dir, cats_[0].files, cats_[0].kb);
    scan_dir(captures_dir, cats_[1].files, cats_[1].kb);
    scan_dir(u"/BMP", cats_[2].files, cats_[2].kb);
    scan_dir(sstv_dir, cats_[2].files, cats_[2].kb);
    scan_dir(screenshots_dir, cats_[2].files, cats_[2].kb);
    scan_dir(subghz_dir, cats_[3].files, cats_[3].kb);
    scan_dir(ook_editor_dir, cats_[3].files, cats_[3].kb);

    uint32_t tot_f = cats_[0].files + cats_[1].files + cats_[2].files + cats_[3].files;
    txt_status.set("FOUND " + to_string_dec_uint(tot_f) + " ARTIFACTS ON SD");
    txt_status.set_style(ui::Theme::getInstance()->fg_cyan);
    canvas.set_audit(&cats_, armed_, last_wiped_);
}

void PanicWipeView::execute_wipe() {
    uint32_t count = 0;
    if (chk_logs.value()) count += purge_dir(logs_dir);
    if (chk_caps.value()) count += purge_dir(captures_dir);
    if (chk_media.value()) {
        count += purge_dir(u"/BMP");
        count += purge_dir(sstv_dir);
        count += purge_dir(screenshots_dir);
    }
    if (chk_sub.value()) {
        count += purge_dir(subghz_dir);
        count += purge_dir(ook_editor_dir);
    }
    if (chk_pmem.value()) {
        persistent_memory::cache::defaults();
        persistent_memory::cache::persist();
    }
    armed_ = false;
    last_wiped_ = count;
    btn_arm.set_text("ARM SANITIZER");
    scan_all();
    txt_status.set("CLEANED " + to_string_dec_uint(count) + " (/APPS OK)");
    txt_status.set_style(ui::Theme::getInstance()->fg_green);
}

}  // namespace ui::external_app::panic_wipe
