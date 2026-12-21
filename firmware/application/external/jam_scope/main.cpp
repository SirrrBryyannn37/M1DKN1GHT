/*
 * ARMED-GHOST-v9 JamScope - Visual Multi-Band RF Sweeper & Lab Noise Generator
 */

#include "ui.hpp"
#include "ui_jam_scope.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::jam_scope {
void initialize_app(ui::NavigationView& nav) {
    nav.push<JamScopeView>();
}
}  // namespace ui::external_app::jam_scope

extern "C" {

__attribute__((section(".external_app.app_jam_scope.application_information"), used))
application_information_t _application_information_jam_scope = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::jam_scope::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "JamScope",
    /*.bitmap_data = */ {
        0x00, 0x00, 0x7F, 0xFE, 0x80, 0x01, 0x91, 0x11,
        0xAA, 0xAA, 0xC4, 0x44, 0xAA, 0xAA, 0x91, 0x11,
        0x80, 0x01, 0xBF, 0xFD, 0xB5, 0x5D, 0xBF, 0xFD,
        0x80, 0x01, 0x80, 0x01, 0x7F, 0xFE, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color::red().v,
    /*.menu_location = */ app_location_t::TX,
    /*.desired_menu_position = */ 4,

    /*.m4_app_tag = portapack::spi_flash::image_tag_jammer */ {'P', 'J', 'A', 'M'},
    /*.m4_app_offset = */ 0x00000000,
};
}
