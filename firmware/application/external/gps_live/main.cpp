/*
 * GH0STD34D GPS Live - Live Moving Own-GPS Map, Breadcrumb Trail & RF APRS Target Tracker
 */

#include "ui.hpp"
#include "ui_gps_live.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::gps_live {
void initialize_app(ui::NavigationView& nav) {
    nav.push<GpsLiveView>();
}
}  // namespace ui::external_app::gps_live

extern "C" {

__attribute__((section(".external_app.app_gps_live.application_information"), used))
application_information_t _application_information_gps_live = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::gps_live::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "GPS Live",
    /*.bitmap_data = */ {
        0x01, 0x80, 0x01, 0x80, 0x07, 0xE0, 0x19, 0x98,
        0x31, 0x8C, 0x61, 0x86, 0x63, 0xC6, 0xFF, 0xFF,
        0xFF, 0xFF, 0x63, 0xC6, 0x61, 0x86, 0x31, 0x8C,
        0x19, 0x98, 0x07, 0xE0, 0x01, 0x80, 0x01, 0x80
    },
    /*.icon_color = */ ui::Color(0, 224, 128).v,
    /*.menu_location = */ app_location_t::RX,
    /*.desired_menu_position = */ 3,

    /*.m4_app_tag = portapack::spi_flash::image_tag_aprs_rx */ {'P', 'A', 'P', 'R'},
    /*.m4_app_offset = */ 0x00000000,
};
}
