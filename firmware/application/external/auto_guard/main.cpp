/*
 * HORNET-1 Auto Guard - Parking-Lot RollJam / Keyfob-Jammer Alarm & 315/433 MHz Monitor
 */
#include "ui.hpp"
#include "ui_auto_guard.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::auto_guard {
void initialize_app(ui::NavigationView& nav) {
    nav.push<AutoGuardView>();
}
}  // namespace ui::external_app::auto_guard

extern "C" {

__attribute__((section(".external_app.app_auto_guard.application_information"), used))
application_information_t _application_information_auto_guard = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::auto_guard::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "AutoGuard",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x03, 0xC0, 0x0F, 0xF0, 0x18, 0x18,
        0x3F, 0xFC, 0x7F, 0xFE, 0x6D, 0xB6, 0x7F, 0xFE,
        0x7F, 0xFE, 0x3C, 0x3C, 0x18, 0x18, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(255, 160, 0).v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 3,

    /*.m4_app_tag = portapack::spi_flash::image_tag_capture */ {'P', 'C', 'A', 'P'},
    /*.m4_app_offset = */ 0x00000000,
};
}
