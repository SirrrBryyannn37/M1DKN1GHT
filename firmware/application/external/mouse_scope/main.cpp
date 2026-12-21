/*
 * ARMED-GHOST-v9 MouseScope - Live 2.4 GHz NRF24 Wireless HID & Drone Heatmap
 */

#include "ui.hpp"
#include "ui_mouse_scope.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::mouse_scope {
void initialize_app(ui::NavigationView& nav) {
    nav.push<MouseScopeView>();
}
}  // namespace ui::external_app::mouse_scope

extern "C" {

__attribute__((section(".external_app.app_mouse_scope.application_information"), used))
application_information_t _application_information_mouse_scope = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::mouse_scope::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "MouseScope",
    /*.bitmap_data = */ {
        0x03, 0xC0, 0x0C, 0x30, 0x11, 0x88, 0x21, 0x84,
        0x21, 0x84, 0x21, 0x84, 0x3F, 0xFC, 0x20, 0x04,
        0x20, 0x04, 0x20, 0x04, 0x20, 0x04, 0x20, 0x04,
        0x10, 0x08, 0x0C, 0x30, 0x03, 0xC0, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color::cyan().v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 7,

    /*.m4_app_tag = portapack::spi_flash::image_tag_nrf_rx */ {'P', 'N', 'R', 'R'},
    /*.m4_app_offset = */ 0x00000000,
};
}
