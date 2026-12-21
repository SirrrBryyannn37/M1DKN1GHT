/*
 * ARMED-GHOST-v7 GeoTune External App (MENJIVAR NETBREAKER RF)
 * State -> County -> Town on-device RF auto-tuner (0 core flash ROM)
 */

#include "ui.hpp"
#include "ui_geo_profile.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::geo_profile {
void initialize_app(ui::NavigationView& nav) {
    nav.push<GeoProfileView>();
}
}  // namespace ui::external_app::geo_profile

extern "C" {

__attribute__((section(".external_app.app_geo_profile.application_information"), used))
application_information_t _application_information_geo_profile = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::geo_profile::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "GeoTune",
    /*.bitmap_data = */ {
        0x07, 0xE0, 0x18, 0x18, 0x21, 0x84, 0x43, 0xC2,
        0x46, 0x62, 0x8C, 0x31, 0x88, 0x11, 0xFF, 0xFF,
        0xFF, 0xFF, 0x88, 0x11, 0x8C, 0x31, 0x46, 0x62,
        0x43, 0xC2, 0x21, 0x84, 0x18, 0x18, 0x07, 0xE0
    },
    /*.icon_color = */ ui::Color(255, 208, 0).v,
    /*.menu_location = */ app_location_t::UTILITIES,
    /*.desired_menu_position = */ 0,

    /*.m4_app_tag = portapack::spi_flash::image_tag_none */ {0, 0, 0, 0},
    /*.m4_app_offset = */ 0x00000000,
};
}
