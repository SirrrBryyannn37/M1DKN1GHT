/*
 * ARMED-GHOST-v9 WardriveHud - Live BLE/2.4G Emitter Fingerprinting & WiGLE CSV HUD
 */
#include "ui.hpp"
#include "ui_wardrive_hud.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::wardrive_hud {
void initialize_app(ui::NavigationView& nav) {
    nav.push<WardriveHudView>();
}
}  // namespace ui::external_app::wardrive_hud

extern "C" {

__attribute__((section(".external_app.app_wardrive_hud.application_information"), used))
application_information_t _application_information_wardrive_hud = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::wardrive_hud::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "Wardrive",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x0F, 0xF0, 0x30, 0x0C, 0x43, 0xC2,
        0x8C, 0x31, 0x93, 0xC9, 0xA4, 0x25, 0xA9, 0x95,
        0xA9, 0x95, 0xA4, 0x25, 0x93, 0xC9, 0x8C, 0x31,
        0x43, 0xC2, 0x30, 0x0C, 0x0F, 0xF0, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(136, 72, 255).v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 10,

    /*.m4_app_tag = portapack::spi_flash::image_tag_btle_rx */ {'P', 'B', 'T', 'R'},
    /*.m4_app_offset = */ 0x00000000,
};
}
