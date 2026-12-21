/*
 * ARMED-GHOST-v7 BugSweep External App (Dedicated TSCM RF Bug / Hidden-Cam / Tracker Detector)
 */
#include "ui.hpp"
#include "ui_bug_sweep.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::bug_sweep {
void initialize_app(ui::NavigationView& nav) {
    nav.push<BugSweepView>();
}
}  // namespace ui::external_app::bug_sweep

extern "C" {
__attribute__((section(".external_app.app_bug_sweep.application_information"), used))
application_information_t _application_information_bug_sweep = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::bug_sweep::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "BugSweep",
    /*.bitmap_data = */ {
        0x20, 0x04, 0x10, 0x08, 0x0F, 0xF0, 0x07, 0xE0,
        0x1F, 0xF8, 0x7F, 0xFE, 0x1F, 0xF8, 0x3F, 0xFC,
        0xFF, 0xFF, 0x3F, 0xFC, 0x1F, 0xF8, 0x7F, 0xFE,
        0x1F, 0xF8, 0x0F, 0xF0, 0x10, 0x08, 0x20, 0x04
    },
    /*.icon_color = */ ui::Color::red().v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 5,

    /*.m4_app_tag = portapack::spi_flash::image_tag_capture */ {'P', 'C', 'A', 'P'},
    /*.m4_app_offset = */ 0x00000000,
};
}
