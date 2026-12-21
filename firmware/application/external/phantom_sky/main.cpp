/*
 * ARMED-GHOST-v9 PhantomSky - Interactive 2D ADS-B Flight Trajectory Simulator (Lab Only)
 */

#include "ui.hpp"
#include "ui_phantom_sky.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::phantom_sky {
void initialize_app(ui::NavigationView& nav) {
    nav.push<PhantomSkyView>();
}
}  // namespace ui::external_app::phantom_sky

extern "C" {

__attribute__((section(".external_app.app_phantom_sky.application_information"), used))
application_information_t _application_information_phantom_sky = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::phantom_sky::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "PhantomSky",
    /*.bitmap_data = */ {
        0x01, 0x80, 0x01, 0x80, 0x03, 0xC0, 0x03, 0xC0,
        0x07, 0xE0, 0x1F, 0xF8, 0x7F, 0xFE, 0xFF, 0xFF,
        0xC3, 0xC3, 0x03, 0xC0, 0x03, 0xC0, 0x07, 0xE0,
        0x1F, 0xF8, 0x1B, 0xD8, 0x00, 0x00, 0x00, 0x00
    },
    /*.icon_color = */ ui::Color(92, 212, 255).v,
    /*.menu_location = */ app_location_t::TX,
    /*.desired_menu_position = */ 5,

    /*.m4_app_tag = portapack::spi_flash::image_tag_adsb_tx */ {'P', 'A', 'D', 'T'},
    /*.m4_app_offset = */ 0x00000000,
};
}
