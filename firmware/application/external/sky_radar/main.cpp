/*
 * ARMED-GHOST-v8 SkyRadar — Live 2D Tactical ADS-B Aviation Radar Scope & World Map
 */

#include "ui.hpp"
#include "ui_sky_radar.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::sky_radar {
void initialize_app(ui::NavigationView& nav) {
    nav.push<SkyRadarView>();
}
}  // namespace ui::external_app::sky_radar

extern "C" {

__attribute__((section(".external_app.app_sky_radar.application_information"), used))
application_information_t _application_information_sky_radar = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::sky_radar::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "SkyRadar",
    /*.bitmap_data = */ {
        0x07, 0xE0, 0x18, 0x18, 0x20, 0x04, 0x41, 0x82,
        0x41, 0x82, 0x83, 0xC1, 0x87, 0xE1, 0x9F, 0xF9,
        0x81, 0x81, 0x81, 0x81, 0x83, 0xC1, 0x47, 0xE2,
        0x40, 0x02, 0x20, 0x04, 0x18, 0x18, 0x07, 0xE0
    },
    /*.icon_color = */ ui::Color::green().v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 2,

    /*.m4_app_tag = portapack::spi_flash::image_tag_adsb_rx */ {'P', 'A', 'D', 'R'},
    /*.m4_app_offset = */ 0x00000000,
};
}
