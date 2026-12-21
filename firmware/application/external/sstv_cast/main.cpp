/*
 * ARMED-GHOST-v9 SstvCast - Full-Color SSTV Image & Test-Card Transmitter
 */

#include "ui.hpp"
#include "ui_sstv_cast.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::sstv_cast {
void initialize_app(ui::NavigationView& nav) {
    nav.push<SstvCastView>();
}
}  // namespace ui::external_app::sstv_cast

extern "C" {

__attribute__((section(".external_app.app_sstv_cast.application_information"), used))
application_information_t _application_information_sstv_cast = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::sstv_cast::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "SSTV TX",
    /*.bitmap_data = */ {
        0x00, 0x00, 0xFF, 0xFF, 0x80, 0x01, 0x99, 0x99,
        0x99, 0x99, 0x99, 0x99, 0x99, 0x99, 0x99, 0x99,
        0x99, 0x99, 0x80, 0x01, 0xBF, 0xFD, 0xA0, 0x05,
        0xBF, 0xFD, 0x80, 0x01, 0xFF, 0xFF, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(92, 212, 255).v,
    /*.menu_location = */ app_location_t::TX,
    /*.desired_menu_position = */ 6,

    /*.m4_app_tag = portapack::spi_flash::image_tag_sstv_tx */ {'P', 'S', 'T', 'X'},
    /*.m4_app_offset = */ 0x00000000,
};
}
